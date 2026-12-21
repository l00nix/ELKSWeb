# ELKSWeb and WebNX 0.7.5dev4

This fourth 0.7.5dev build includes [Astrobleem's window-mode contribution](https://github.com/l00nix/ELKSWeb/pull/23). WebNX on `main` starts windowed. Earlier builds use `webnx -window`, which remains accepted by existing launchers. Ctrl+W switches between windowed and fullscreen mode. Alt+Enter is optional when the keyboard driver supports it. Shift+Tab still selects the previous link and Ctrl+F still goes forward. A Nano-X window manager such as NXDSKTOP supplies the title bar and close button.

This build retains the `webnet` helper and offline low-memory guide. Earlier PPC test builds passed EGA and CGA window startup and GIF rendering. The HP 200LX and PC-98 checks for this candidate are pending.

## Changes

- WebNX creates its client window without mapping it, configures its graphics context, and maps it at the first browser paint. The browser requests no automatic Nano-X client-background erase and coalesces exposures during first-page loading into the final page paint. The visible window still supports transfer cancellation and closing.

- WebNX waits for the window manager to realize the initial frame, then paints the first document with decoded GIFs. EGA 640 x 350, 16-colour Nano-X uses packed colour bitmaps for complex GIF rows, retaining the line path for simple rows.
- Native ELKSWeb also defers the initial placeholder paint and keeps its direct packed-pixel rendering.
- The monochrome scrollbar follows the actual viewport width in windowed mode. The 640-pixel fullscreen geometry is preserved.

- `webnet` starts only ktcp using the existing ELKS network configuration. It supports configured Ethernet or SLIP/CSLIP, and propagates startup errors without launching FTP/Telnet. It does not replace `/bin/net` or invoke its custom hooks.
- `/lib/web/memory.htm` explains network-only startup, `exec`, the opt-in PPC kernel profile and its tradeoffs. The full [memory report](LOW-MEMORY.md) is installed as `/lib/web/memory.txt`.
- Kernel configuration is manual and optional. No boot file, network configuration, kernel or Nano-X server is replaced. If UMB is already configured, it remains a kernel setting. See [the upstream allocator fix](https://github.com/ghaerr/elks/pull/2877) before enabling UMB.

## Candidate installation

Keep the working 0.7 installation and its configuration backed up if you want to compare the two builds.

For a manual normal-path installation, the package owns `/bin/elksweb`, `/bin/webnx`, `/bin/webnet` and the shared `/lib/web` pages plus compatibility copies. This is still one combined package. Existing split-package migration rules in `NANOX-EXPERIMENT.md` apply. Native binaries can also be run from a separate directory for comparison; the built-in default pages still use `/lib/web`, so pass a candidate page path or HTTP URL explicitly when testing privately.

The 8088retro nightly catalogue carries this candidate; general remains at 0.7. Set `REPO=http://ept.8088retro.com` in `/etc/ept.cfg`, then run:

```sh
ept update
ept install -n elksweb
elksweb --version
webnx --version
webnet --version
```

All three report 0.7.5dev4. The combined package upgrades the normal installation paths, so keep a separate copy of 0.7 if you want side-by-side testing. The upstream EPT nightly recipe tracks main; availability depends on its next build. This build contains no new EMS/XMS storage, UMB support, protected-mode qualification or 512 KB online-browsing claim.

## Preserved behavior

The window change applies to WebNX. The candidate retains the 0.7 first-load GIF repaint, split GIF workspace, DNS/image-loading fixes, HP cooked keys, PPC/HP serial mouse and Nano-X row rendering. The corrupting experimental PPC scroll-copy path remains excluded. Issues outside this candidate, including the live page-cache report, remain separate.

## Validation

The combined candidate passed 411 host browser tests, 26 platform tests, the Nano-X event, text and image suites, and both 8086 ISA audits. QEMU runs in real-mode CGA and EGA and protected-mode HWVGA verified the windowed first page with a GIF, the Ctrl+W toggle in both directions and clean exit with NXDSKTOP still running. The host tests also verify that the GC is configured before the first map, `NOBACKGROUND` is set, and early exposure damage is coalesced. On the physical CGA PPC, a separate dev4 test confirmed the mapped 480 x 150 window has `NOBACKGROUND`, rendered the local FrogFind GIF, clamped a 220 x 140 resize to 240 x 140 and closed normally with NXDSKTOP running. With networking active and FTP/Telnet stopped for memory, 120 KiB of main memory was free while loaded. Both daemons and the login configuration were restored afterward. Visual startup flicker on other hardware remains a tester-verification item.

The physical PPC 512 with PicoMEM 2 showed improved WebNX startup and GIF loading in both ATI EGA and built-in CGA, with the CGA scrollbar confirmed after the fix. The native CGA comparison used the same instrumented binary with the first-page optimization disabled or enabled. Two runs per mode measured launch through complete page rendering. Welcome averaged 32.45 s before and 31.47 s after, FrogFind 13.69 s before and 12.81 s after. All eight runs showed every GIF and exited successfully with networking, FTP and Telnet active. These are measurements of the preceding test builds; HP 200LX and PC-98 hardware verification remains pending for this packaged candidate.
