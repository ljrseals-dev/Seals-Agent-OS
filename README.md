# Seals Agent Desktop (Linux)
Needs: Linux, Python 3, bubblewrap, Chromium, and llama.cpp's llama-server with a GGUF model.
Install: `./install.sh` (adds login autostart). Run: `MODEL=model.gguf ./start.sh`; llama-server must be on PATH.
Flow: local model -> syntax check -> your approval -> bubblewrap (no network) -> SHA-256 ledger.
Limits: tested with a fake model only; the sandbox run has not been tested; the ledger is not anchored
externally; bubblewrap is weaker isolation than a virtual machine. Northstar is status only; it does not apply updates.
