# policy.py
from __future__ import annotations
import json
from pathlib import Path
from dataclasses import dataclass

@dataclass
class AgentPolicy:
    name: str
    allowed_tools: list[str]
    fs_ro: list[str]
    fs_rw: list[str]
    network: bool
    requires_approval: bool
    max_lifetime_sec: int

    @classmethod
    def load(cls, path: Path) -> "AgentPolicy":
        return cls(**json.loads(path.read_text()))

    def validate_command(self, command: list[str]) -> tuple[bool, str]:
        tool = Path(command[0]).name
        if tool not in self.allowed_tools:
            return False, f"tool {tool!r} not in allowed_tools"
        return True, "ok"
