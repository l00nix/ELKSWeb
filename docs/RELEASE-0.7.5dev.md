# ELKSWeb and WebNX 0.7.5dev2

This second 0.7.5dev build includes [Astrobleem's window-mode contribution](https://github.com/l00nix/ELKSWeb/pull/23). Start with `webnx -window` under a Nano-X window manager such as NXDSKTOP. Ctrl+W switches between windowed and fullscreen mode. Alt+Enter is optional when the keyboard driver supports it. Shift+Tab still selects the previous link and Ctrl+F still goes forward. The window manager supplies its decorations and close button.

This build retains the `webnet` helper and offline low-memory guide. PPC and HP physical checks for the window-mode candidate are pending.

## Changes

- `webnet` starts only ktcp using the existing ELKS network configuration. It supports configured Ethernet or SLIP/CSLIP, and propagates startup errors without launching FTP/Telnet. It does not replace `/bin/net` or invoke its custom hooks.
- `/lib/web/memory.htm` explains network-only startup, `exec`, the opt-in PPC kernel profile and its tradeoffs. The full [memory report](LOW-MEMORY.md) is installed as `/lib/web/memory.txt`.
- Kernel configuration is manual and optional. No boot file, network configuration, kernel or Nano-X server is replaced. UMB stays disabled; the allocator issue and independent EMS prototype require separate work.

## Candidate installation

Keep the working 0.7 installation and its configuration backed up. The runtime archive contains `bin/` and `lib/` trees, hashes, notices and `VALIDATION.json`; extract it into a separate staging directory first. There is no automatic install script. Use the exact candidate's accompanying validation record to distinguish host/emulator tests from hardware tests.

For a manual normal-path installation, the package owns `/bin/elksweb`, `/bin/webnx`, `/bin/webnet` and the shared `/lib/web` pages plus compatibility copies. This is still one combined package. Existing split-package migration rules in `NANOX-EXPERIMENT.md` apply. Native binaries can also be run from a separate directory for comparison; the built-in default pages still use `/lib/web`, so pass a candidate page path or HTTP URL explicitly when testing privately.

The 8088retro nightly catalogue carries this candidate; general remains at 0.7. Set `REPO=http://ept.8088retro.com` in `/etc/ept.cfg`, then run:

```sh
ept update
ept install -n elksweb
elksweb --version
webnx --version
webnet --version
```

All three report 0.7.5dev2. The combined package upgrades the normal installation paths, so keep a separate copy of 0.7 if you want side-by-side testing. Upstream EPT availability depends on its recipe PR being merged and built. This build contains no new EMS/XMS storage, UMB support, protected-mode qualification or 512 KB online-browsing claim.

## Preserved behavior

The browser source matches the 0.7 baseline apart from version identity. This retains its first-load GIF repaint, split GIF workspace, DNS/image-loading fixes, keyboard help/shortcuts, HP cooked keys, PPC/HP serial mouse and Nano-X event/row-rendering fixes. The corrupting experimental PPC scroll-copy path remains excluded. Issues outside this candidate, including the live page-cache report, remain separate.
