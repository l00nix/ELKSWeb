# ELKSWeb and WebNX 0.7.5dev

This development candidate adds `webnet` and a shared offline low-memory guide. The browser engine, shared assets and HP/PPC input/display fixes remain based on 0.7. Both browser binaries report `0.7.5dev`; the colour-demo title is also updated from its stale 0.6 label.

## Changes

- `webnet` starts only ktcp using the existing ELKS network configuration. It supports configured Ethernet or SLIP/CSLIP, and propagates startup errors without launching FTP/Telnet. It does not replace `/bin/net` or invoke its custom hooks.
- `/lib/web/memory.htm` explains network-only startup, `exec`, the opt-in PPC kernel profile and its tradeoffs. The full [memory report](LOW-MEMORY.md) is installed as `/lib/web/memory.txt`.
- Kernel configuration is manual and optional. No boot file, network configuration, kernel or Nano-X server is replaced. UMB stays disabled; the allocator issue and independent EMS prototype require separate work.

## Candidate installation

Keep the working 0.7 installation and its configuration backed up. The runtime archive contains `bin/` and `lib/` trees, hashes, notices and `VALIDATION.json`; extract it into a separate staging directory first. There is no automatic install script. Use the exact candidate's accompanying validation record to distinguish host/emulator tests from hardware tests.

For a manual normal-path installation, the package owns `/bin/elksweb`, `/bin/webnx`, `/bin/webnet` and the shared `/lib/web` pages plus compatibility copies. This is still one combined package. Existing split-package migration rules in `NANOX-EXPERIMENT.md` apply. Native binaries can also be run from a separate directory for comparison; the built-in default pages still use `/lib/web`, so pass a candidate page path or HTTP URL explicitly when testing privately.

The local candidate does not imply a published EPT update. The general catalogue and published 0.7 release stay unchanged until publication is explicitly completed. This build contains no new EMS/XMS storage, UMB support, protected-mode qualification or 512 KB online-browsing claim.

## Preserved behavior

The browser source matches the 0.7 baseline apart from version identity. This retains its first-load GIF repaint, split GIF workspace, DNS/image-loading fixes, keyboard help/shortcuts, HP cooked keys, PPC/HP serial mouse and Nano-X event/row-rendering fixes. The corrupting experimental PPC scroll-copy path remains excluded. Issues outside this candidate, including the live page-cache report, remain separate.
