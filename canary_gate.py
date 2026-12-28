# canary_gate.py
from __future__ import annotations
import subprocess, sys
from pathlib import Path

class CanaryGate:
    """
    Wraps the existing canary.py. Admission is denied unless:
      1. the probe detects the leak unsandboxed (positive control), AND
      2. bubblewrap blocks the same probe (negative control).
    """
    def __init__(self, canary_script: Path):
        self.canary_script = canary_script
        self._last_result: tuple[bool, str] | None = None

    def admit(self) -> tuple[bool, str]:
        proc = subprocess.run(
            [sys.executable, str(self.canary_script)],
            capture_output=True, text=True, timeout=120,
        )
        out = (proc.stdout + proc.stderr).strip()
        if proc.returncode != 0:
            self._last_result = (False, f"canary failed: {out[-300:]}")
        else:
            self._last_result = (True, "canary admitted")
        return self._last_result

    @property
    def last_result(self):
        return self._last_result
