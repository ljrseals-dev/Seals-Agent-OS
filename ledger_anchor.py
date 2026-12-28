# ledger_anchor.py
from __future__ import annotations
import hashlib, json, time
from dataclasses import dataclass
from pathlib import Path
from typing import Optional

@dataclass
class LedgerEvent:
    index: int
    prev_hash: str
    event_hash: str
    timestamp: float
    payload: dict

class Ledger:
    def __init__(self, path: Path):
        self.path = path
        self.events: list[LedgerEvent] = []
        if path.exists():
            self._load()

    def append(self, payload: dict) -> LedgerEvent:
        prev = self.events[-1].event_hash if self.events else "0" * 64
        idx = len(self.events)
        ts = time.time()
        raw = json.dumps(payload, sort_keys=True).encode()
        event_hash = hashlib.sha256(
            f"{idx}:{prev}:{ts}:{raw.decode()}".encode()
        ).hexdigest()
        ev = LedgerEvent(index=idx, prev_hash=prev, event_hash=event_hash,
                         timestamp=ts, payload=payload)
        self.events.append(ev)
        with self.path.open("a") as f:
            f.write(json.dumps(ev.__dict__) + "\n")
        return ev

    def _load(self):
        for line in self.path.read_text().splitlines():
            d = json.loads(line)
            self.events.append(LedgerEvent(**d))

    def merkle_root(self, since_index: int = 0) -> str:
        leaves = [e.event_hash for e in self.events[since_index:]]
        if not leaves:
            return "0" * 64
        while len(leaves) > 1:
            nxt = []
            for i in range(0, len(leaves), 2):
                pair = leaves[i] + (leaves[i+1] if i+1 < len(leaves) else leaves[i])
                nxt.append(hashlib.sha256(pair.encode()).hexdigest())
            leaves = nxt
        return leaves[0]

    def anchor_payload(self, since_index: int = 0) -> dict:
        """
        Publication payload for an external anchor (Rekor-compatible or RFC 3161).
        Only the Merkle root leaves the host; individual events stay local.
        """
        return {
            "merkle_root": self.merkle_root(since_index),
            "event_count": len(self.events) - since_index,
            "from_index": since_index,
            "timestamp": time.time(),
        }
