# tuf_gate.py
from __future__ import annotations
import hashlib
import json
import time
from dataclasses import dataclass, field
from pathlib import Path
from typing import Optional

from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PublicKey
from cryptography.exceptions import InvalidSignature

# Minimal TUF-like metadata. Production deployments should use python-tuf.
# This verifier deliberately uses one pinned key for all roles; it is not
# equivalent to TUF delegated-role, threshold, or root-rotation semantics.

@dataclass
class TufMetadata:
    role: str
    version: int
    expires: str
    signatures: dict[str, str]
    signed_bytes: bytes
    payload: dict = field(default_factory=dict)


class TufGate:
    """Verify signed metadata bytes and persist accepted role versions."""

    def __init__(
        self,
        trusted_root_pubkey: Ed25519PublicKey,
        state_path: Optional[Path] = None,
    ):
        self.trusted_root_pubkey = trusted_root_pubkey
        self.state_path = Path(state_path) if state_path else None
        self.trusted_versions: dict[str, int] = {}
        if self.state_path and self.state_path.exists():
            state = json.loads(self.state_path.read_text(encoding="utf-8"))
            if not isinstance(state, dict) or any(
                role not in {"root", "timestamp", "snapshot", "targets"}
                or not isinstance(version, int) or version < 0
                for role, version in state.items()
            ):
                raise ValueError("invalid persisted TUF version state")
            self.trusted_versions = state

    def verify_slot(self, image_path: Path, metadata_dir: Path) -> tuple[bool, str]:
        now = time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime())
        roles: dict[str, TufMetadata] = {}
        try:
            for name in ("root", "timestamp", "snapshot", "targets"):
                meta = self._load(metadata_dir / f"{name}.json", self.trusted_root_pubkey)
                if meta.role != name:
                    return False, f"{name}: wrong role"
                if meta.expires < now:
                    return False, f"{name} expired"
                if meta.version < self.trusted_versions.get(name, 0):
                    return False, f"{name} rollback: {meta.version}"
                roles[name] = meta

            if roles["snapshot"].payload.get("timestamp_version") != roles["timestamp"].version:
                return False, "snapshot not bound to current timestamp"
            if roles["snapshot"].payload.get("targets_version") != roles["targets"].version:
                return False, "targets not bound to current snapshot"

            expected = roles["targets"].payload.get("image_sha256")
            if not isinstance(expected, str) or len(expected) != 64:
                return False, "targets metadata missing valid image_sha256"
            actual = hashlib.sha256(image_path.read_bytes()).hexdigest()
            if actual != expected:
                return False, "image hash mismatch"
        except (
            OSError, ValueError, KeyError, TypeError, AttributeError, InvalidSignature
        ) as exc:
            return False, f"metadata rejected: {type(exc).__name__}"

        # Update rollback state only after the complete chain and image pass.
        new_versions = {name: meta.version for name, meta in roles.items()}
        if self.state_path:
            try:
                self.state_path.parent.mkdir(parents=True, exist_ok=True)
                tmp = self.state_path.with_suffix(self.state_path.suffix + ".tmp")
                tmp.write_text(json.dumps(new_versions, sort_keys=True), encoding="utf-8")
                tmp.replace(self.state_path)
            except OSError as exc:
                return False, f"version state persistence failed: {type(exc).__name__}"
        self.trusted_versions = new_versions
        return True, f"verified targets v{roles['targets'].version}, image sha256 {actual[:12]}"

    @staticmethod
    def _load(path: Path, key: Ed25519PublicKey) -> TufMetadata:
        raw = json.loads(path.read_text(encoding="utf-8"))
        signed = bytes.fromhex(raw["signed_hex"])
        signature = bytes.fromhex(raw["signatures"]["primary"])
        key.verify(signature, signed)
        # Trust role/version/expiry/payload only after signature verification.
        body = json.loads(signed)
        return TufMetadata(
            role=body["role"],
            version=int(body["version"]),
            expires=str(body["expires"]),
            signatures=raw["signatures"],
            signed_bytes=signed,
            payload=body.get("payload", {}),
        )

# Slotwriter integration:
#   gate = TufGate(load_trusted_root_pubkey())
#   ok, reason = gate.verify_slot(slot_image, metadata_dir)
#   if not ok: raise UpdateRejected(reason)
