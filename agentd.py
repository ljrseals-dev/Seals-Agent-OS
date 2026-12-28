# agentd.py
from __future__ import annotations
import errno, os, pty, signal, socket, struct, subprocess, sys, threading, time
from dataclasses import dataclass, field
from pathlib import Path
from typing import Optional

from canary_gate import CanaryGate

@dataclass
class AgentRecord:
    pid: int
    pty_master_fd: int
    policy_path: Path
    started_at: float = field(default_factory=time.time)
    alive: bool = True

class AgentDaemon:
    """
    Minimal agent process model:
      - admission gate before PID assignment
      - dedicated PTY per agent (master owned by daemon)
      - lifecycle: admit -> spawn -> attach -> wait -> reap
      - no subprocess orphanage: children are reaped in a finally block
    """
    def __init__(self, gate: CanaryGate, bwrap_bin: str = "bwrap"):
        self.gate = gate
        self.bwrap_bin = bwrap_bin
        self.agents: dict[int, AgentRecord] = {}
        self._lock = threading.Lock()

    def spawn(self, policy_path: Path, command: list[str]) -> AgentRecord:
        ok, reason = self.gate.admit()
        if not ok:
            raise PermissionError(f"admission denied: {reason}")

        master, slave = pty.openpty()
        bwrap_cmd = [
            self.bwrap_bin,
            "--unshare-all", "--die-with-parent", "--clearenv",
            "--ro-bind", "/usr", "/usr",
            "--ro-bind", "/lib", "/lib",
            "--ro-bind", "/lib64", "/lib64",
            "--proc", "/proc", "--dev", "/dev",
            "--tmpfs", "/tmp",
            "--chdir", "/tmp",
            *command,
        ]
        proc = subprocess.Popen(
            bwrap_cmd,
            stdin=slave, stdout=slave, stderr=slave,
            close_fds=True,
            start_new_session=True,  # own session -> own controlling terminal
        )
        os.close(slave)

        rec = AgentRecord(pid=proc.pid, pty_master_fd=master, policy_path=policy_path)
        with self._lock:
            self.agents[proc.pid] = rec
        threading.Thread(target=self._reap, args=(proc, rec), daemon=True).start()
        return rec

    def _reap(self, proc: subprocess.Popen, rec: AgentRecord):
        try:
            proc.wait()
        finally:
            rec.alive = False
            with self._lock:
                self.agents.pop(rec.pid, None)
            try:
                os.close(rec.pty_master_fd)
            except OSError:
                pass

    def attach(self, pid: int, client_sock: socket.socket):
        rec = self.agents.get(pid)
        if not rec:
            raise KeyError(f"no such agent: {pid}")
        def pump(src_fd: int, dst: socket.socket):
            while True:
                try:
                    data = os.read(src_fd, 4096)
                except OSError:
                    break
                if not data:
                    break
                dst.sendall(data)
        t = threading.Thread(target=pump, args=(rec.pty_master_fd, client_sock), daemon=True)
        t.start()
        client_sock.settimeout(None)
        try:
            while True:
                data = client_sock.recv(4096)
                if not data:
                    break
                os.write(rec.pty_master_fd, data)
        except OSError:
            pass
        finally:
            client_sock.close()

    def kill(self, pid: int):
        rec = self.agents.get(pid)
        if rec and rec.alive:
            os.kill(rec.pid, signal.SIGTERM)
