"""Regression tests for the control-plane hardening patch."""
import hashlib
import json
import pathlib
import tempfile
from types import SimpleNamespace

from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey

from control_plane import ProjectCanaryControlPlane
from tuf_gate import TufGate


def _write_role(directory, key, role, version, payload, expires="2099-01-01T00:00:00Z", sign=True):
    body = json.dumps({
        "role": role,
        "version": version,
        "expires": expires,
        "payload": payload,
    }, sort_keys=True).encode("utf-8")
    signatures = {"primary": key.sign(body).hex()} if sign else {}
    (directory / f"{role}.json").write_text(json.dumps({
        "signed_hex": body.hex(),
        "signatures": signatures,
    }), encoding="utf-8")


def _write_chain(directory, key, image, version=2, targets_sign=True, expires="2099-01-01T00:00:00Z"):
    _write_role(directory, key, "root", 1, {})
    _write_role(directory, key, "timestamp", version, {})
    _write_role(directory, key, "snapshot", version, {
        "timestamp_version": version,
        "targets_version": version,
    })
    _write_role(directory, key, "targets", version, {
        "image_sha256": hashlib.sha256(image.read_bytes()).hexdigest(),
    }, expires=expires, sign=targets_sign)


def test_tuf_signed_metadata_and_rollback():
    with tempfile.TemporaryDirectory() as temp:
        directory = pathlib.Path(temp)
        image = directory / "slot.img"
        image.write_bytes(b"baseline-image")
        key = Ed25519PrivateKey.generate()
        state = directory / "versions.json"

        _write_chain(directory, key, image, targets_sign=False)
        assert not TufGate(key.public_key(), state).verify_slot(image, directory)[0]

        _write_chain(directory, key, image, expires="2000-01-01T00:00:00Z")
        assert not TufGate(key.public_key(), state).verify_slot(image, directory)[0]

        _write_chain(directory, key, image, version=2)
        ok, reason = TufGate(key.public_key(), state).verify_slot(image, directory)
        assert ok, reason

        _write_chain(directory, key, image, version=1)
        ok, reason = TufGate(key.public_key(), state).verify_slot(image, directory)
        assert not ok and "rollback" in reason, reason


def test_control_plane_requires_explicit_approval():
    with tempfile.TemporaryDirectory() as temp:
        directory = pathlib.Path(temp)
        key = Ed25519PrivateKey.generate()
        plane = ProjectCanaryControlPlane(
            directory / "canary.py",
            directory / "ledger.jsonl",
            key.public_key(),
        )
        policy = pathlib.Path(__file__).resolve().parents[1] / "policies" / "default.json"

        try:
            plane.request_agent(policy, ["python3", "-c", "print(1)"])
        except PermissionError as exc:
            assert "approval" in str(exc)
        else:
            raise AssertionError("agent spawn was not blocked without approval")

        # Exercise the approved control-plane path without launching a process.
        plane.daemon.spawn = lambda policy_path, command: SimpleNamespace(pid=12345)
        assert plane.request_agent(
            policy, ["python3", "-c", "print(1)"], approved=True
        ) == 12345


if __name__ == "__main__":
    test_tuf_signed_metadata_and_rollback()
    test_control_plane_requires_explicit_approval()
    print("All security tests passed.")
