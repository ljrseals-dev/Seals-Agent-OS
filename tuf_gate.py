# tuf_gate.py
from __future__ import annotations
import hashlib, json, time
from dataclasses import dataclass, field
from pathlib import Path
from typing import Optional

from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PublicKey
from cryptography.exceptions import InvalidSignature

# Minimal TUF-like metadata. For production, delegate to python-tuf's
# Updater, but this module makes the verification chain explicit and testable.

@dataclass
class TufMetadata:
    role: str                  # "root" | "timestamp" | "snapshot" | "targets"
    version: int
    expires: str               # ISO-8601
    signatures: dict[str, str] # keyid -> hex signature
    signed_bytes: bytes        # canonical bytes that were signed
    payload: dict = field(default_factory=dict)

class TufGate:
    def __init__(self, trusted_root_pubkey: Ed25519PublicKey):
        self.trusted_root_pubkey = trusted_root_pubkey
        self.trusted_versions: dict[str, int] = {}

    def _verify_sig(self, meta: TufMetadata, key: Ed25519PublicKey) -> bool:
        try:
            key.verify(bytes.fromhex(meta.signatures["primary"]), meta.signed_bytes)
            return True
        except (InvalidSignature, KeyError):
            return False

    def verify_slot(self, image_path: Path, metadata_dir: Path) -> tuple[bool, str]:
        """
        Full chain: root -> timestamp -> snapshot -> targets -> image hash.
        Rejects rollback: any role version lower than trusted is fatal.
        """
        # 1. root
        root = self._load(metadata_dir / "root.json")
        if not self._verify_sig(root, self.trusted_root_pubkey):
            return False, "root signature invalid"
        if root.version < self.trusted_versions.get("root", 0):
            return False, f"root rollback: {root.version} < trusted"
        self.trusted_versions["root"] = root.version

        # 2. timestamp
        ts = self._load(metadata_dir / "timestamp.json")
        if ts.expires < time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()):
            return False, "timestamp expired"
        if ts.version < self.trusted_versions.get("timestamp", 0):
            return False, f"timestamp rollback: {ts.version}"
        self.trusted_versions["timestamp"] = ts.version

        # 3. snapshot
        snap = self._load(metadata_dir / "snapshot.json")
        if snap.version < self.trusted_versions.get("snapshot", 0):
            return False, f"snapshot rollback: {snap.version}"
        if snap.payload.get("timestamp_version") != ts.version:
            return False, "snapshot not bound to current timestamp"
        self.trusted_versions["snapshot"] = snap.version

        # 4. targets
        targets = self._load(metadata_dir / "targets.json")
        if targets.version < self.trusted_versions.get("targets", 0):
            return False, f"targets rollback: {targets.version}"
        self.trusted_versions["targets"] = targets.version

        # 5. image digest
        expected = targets.payload.get("image_sha256")
        actual = hashlib.sha256(image_path.read_bytes()).hexdigest()
        if actual != expected:
            return False, f"image hash mismatch: {actual} != {expected}"

        return True, f"verified targets v{targets.version}, image sha256 {actual[:12]}..."

    @staticmethod
    def _load(path: Path) -> TufMetadata:
        raw = json.loads(path.read_text())
        return TufMetadata(
            role=raw["role"],
            version=raw["version"],
            expires=raw["expires"],
            signatures=raw["signatures"],
            signed_bytes=bytes.fromhex(raw["signed_hex"]),
            payload=raw.get("payload", {}),
        )

# Slotwriter integration:
#   gate = TufGate(load_trusted_root_pubkey())
#   ok, reason = gate.verify_slot(slot_image, metadata_dir)
#   if not ok: raise UpdateRejected(reason)
