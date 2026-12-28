# control_plane.py -- glue, not a replacement for your existing agentos.py
from pathlib import Path
from canary_gate import CanaryGate
from agentd import AgentDaemon
from ledger_anchor import Ledger
from policy import AgentPolicy
from tuf_gate import TufGate

class ProjectCanaryControlPlane:
    def __init__(self, canary_script: Path, ledger_path: Path, trusted_root_pubkey):
        self.gate = CanaryGate(canary_script)
        self.daemon = AgentDaemon(self.gate)
        self.ledger = Ledger(ledger_path)
        self.tuf = TufGate(
            trusted_root_pubkey,
            Path(ledger_path).with_suffix(".versions"),
        )

    def request_update(self, image: Path, metadata_dir: Path) -> bool:
        ok, reason = self.tuf.verify_slot(image, metadata_dir)
        self.ledger.append({"kind": "update_attempt", "image": str(image),
                            "ok": ok, "reason": reason})
        return ok

    def request_agent(
        self, policy_path: Path, command: list[str], approved: bool = False
    ) -> int:
        policy = AgentPolicy.load(policy_path)
        ok, reason = policy.validate_command(command)
        if not ok:
            self.ledger.append({"kind": "policy_denied", "reason": reason,
                                "command": command})
            raise PermissionError(reason)

        if policy.requires_approval and not approved:
            self.ledger.append({
                "kind": "policy_denied",
                "reason": "approval required",
                "command": command,
            })
            raise PermissionError("approval required")

        rec = self.daemon.spawn(policy_path, command)
        self.ledger.append({"kind": "agent_spawned", "pid": rec.pid,
                            "policy": policy.name})
        return rec.pid

    def anchor_now(self) -> dict:
        payload = self.ledger.anchor_payload()
        # In production: POST payload to Rekor or timestamp via RFC 3161.
        self.ledger.append({"kind": "anchor_requested", **payload})
        return payload
