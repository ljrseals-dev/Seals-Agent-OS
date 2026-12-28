# Project Canary — Hardest

Agentic OS control plane that binds the existing Seals Agent Desktop primitives
(bubblewrap sandboxing, SHA-256 action ledger, Ed25519 slot staging, leak-probe
canary) into enforceable invariants.

**Intended repository:** `github.com/ljrseals-dev/Project-Canary-Hardest`

## Non-negotiable invariants

1. **No agent receives a PID** until the canary confirms the sandbox blocks the known leak vectors.
2. **No slot becomes bootable** until a full TUF metadata chain (root → timestamp → snapshot → targets) verifies, and a rollback to a lower version is rejected.
3. **Every agent has a dedicated PID and a PTY master** owned by the supervisor; abrupt supervisor death must not orphan subprocesses.
4. **The ledger is append-only hash-chained**; a Merkle root of each epoch must be publishable to an external anchor (Rekor-compatible or RFC 3161 TSA).
5. **Model output never reaches a shell directly**: it passes through a work-order / policy check before the daemon executes it inside bubblewrap.

## Control-plane modules (new)

| File | Role |
|------|------|
| `tuf_gate.py` | TUF metadata verification for slot images (rollback protection) |
| `agentd.py` | Agent daemon: PID, PTY, lifecycle, admission gate |
| `ledger_anchor.py` | Hash-chained ledger + Merkle root publication |
| `canary_gate.py` | Admission gate wrapping existing `canary.py` |
| `policy.py` | Declarative agent manifest enforcement |
| `control_plane.py` | Glue that wires the above into one API |
| `policies/default.json` | Example agent policy |

These modules do **not** replace `agentos.py`, `canary.py`, `slotwriter/`, or the northstar/qemu pieces. They wrap them.

## Quick start (Linux, Python 3.11+)

```bash
# Dependencies
sudo apt install bubblewrap          # or equivalent
pip install cryptography             # Ed25519 / signature verification
# optional: python-tuf for full TUF Updater later

# Admission test (must pass before any agent PID is handed out)
python3 canary.py
```

### Spawn an agent (admission-gated)

```python
from pathlib import Path
from control_plane import ProjectCanaryControlPlane
# Construct plane with canary script + ledger path + trusted root key.
# Review the exact command and policy before setting approved=True.
pid = plane.request_agent(
    Path("policies/default.json"),
    ["python3", "-c", "print(42)"],
    approved=True,
)
```

The control-plane approval flag is an explicit caller assertion, not a cryptographic,
command-bound approval token. The current desktop approval flow remains intact; this
hardening applies to the separate control-plane API.

### Verify a slot before boot

```python
ok, reason = plane.request_update(Path("slot.img"), Path("tuf-metadata/"))
# False on any signature failure, expiry, or rollback
```

### Anchor the ledger

```python
payload = plane.anchor_now()
# POST payload["merkle_root"] to Rekor or an RFC 3161 TSA
```

## Existing primitives (unchanged)

- **Canary** – `python3 canary.py` (positive + negative leak probe)
- **Slotwriter** – `slotwriter/` Ed25519 stage / boot / healthy / fail
- **Agent OS loop** – `agentos.py` + `tui.py` + local GGUF model
- **Northstar** – boot-state / EFI storage experiments
- **mymodular** – C-subset compiler path (`myc:`)

## Suggested integration sequence

1. Keep using `canary.py` and `slotwriter/` as-is.
2. Route every agent spawn through `AgentDaemon.spawn` (via `control_plane.request_agent`).
3. Add a `slotwriter` `verify` subcommand that calls `TufGate.verify_slot` before marking a slot bootable.
4. Schedule `anchor_now()` (cron / systemd timer) and publish the Merkle root externally.
5. Gradually move approval logic into declarative `policies/*.json` manifests.

## Limits (still true)

- Bubblewrap is weaker isolation than a VM; the canary does not test kernel escapes.
- This is a minimal TUF-like verifier, not a complete TUF implementation: all roles currently use the same pinned Ed25519 key, and root rotation, delegated role thresholds, and metadata hash/length links are not implemented. Production use should delegate to `python-tuf` Updater.
- Approval is a Boolean API assertion, not a one-time signed approval bound to command/code/policy hashes.
- Rollback state is persisted using atomic replacement, but fsync durability, corruption recovery, and concurrent-writer locking are not yet implemented.
- External anchoring is a publish step only; inclusion proofs for individual events remain local.

## License

See `LICENSE` (same terms as the parent Seals / Project Canary material).
