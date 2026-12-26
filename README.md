# Seals Agent OS (prototype)
A small x86 text-mode kernel with six agent "icons". Run: `make run` (needs gcc and QEMU). Logic test: `make test`.

Not included: local model inference, disk storage (state is lost on reboot), real isolation,
actual A/B images (Northstar screen is a simulation).

## Clean-room note
Written from the author's paper descriptions and public x86/Multiboot conventions.
No Microsoft source, binaries, icons or resources are used. The WIN31.7z upload was only
listed (file names); its file contents were not read. Keep it away from this repository and from contributors.
This note records provenance; it is not a legal clean-room certification.

SHA-256 is ported from zero-qemu and the update states from NORTHSTAR (both MIT; see LICENSE-THIRD-PARTY).
