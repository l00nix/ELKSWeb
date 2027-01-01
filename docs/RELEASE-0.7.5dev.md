# ELKSWeb and WebNX 0.7.5dev8

This eighth 0.7.5dev build includes [Astrobleem's window-mode contribution](https://github.com/l00nix/ELKSWeb/pull/23). WebNX on `main` starts windowed. Earlier builds use `webnx -window`, which remains accepted by existing launchers. Ctrl+W switches between windowed and fullscreen mode. Alt+Enter is optional when the keyboard driver supports it. Shift+Tab still selects the previous link and Ctrl+F still goes forward. A Nano-X window manager such as NXDSKTOP supplies the title bar and close button.

This build includes the offline low-memory guide. Earlier PPC test builds passed EGA and CGA window startup and GIF rendering. Takahiro confirmed dev7 windowed mode and fullscreen on physical PC-98 hardware. Dev8 HP 200LX and PC-98 checks are pending.

## Changes

- Issue #28: direct command is `web`; both clients use `/lib/web/welcome.htm` and one `man web` page. Removed duplicated page paths and startup fallbacks. Artwork credits remain in the source repository.

- [Astrobleem’s PR #26](https://github.com/l00nix/ELKSWeb/pull/26) defers mapping and retires the outgoing window after the replacement paint during Ctrl+W transitions. Astrobleem verified the change on a physical CompuADD 386 running protected-mode ELKS.

- [Astrobleem's PR #13](https://github.com/l00nix/ELKSWeb/pull/13) renders placeholder borders as up to four clipped filled spans, reducing Nano-X requests for an entirely visible 152 x 51 placeholder from 406 per-pixel operations to four. Label drawing and image decoding are unchanged. The shared path benefits both clients.

- WebNX creates its client window without mapping it, configures its graphics context, and maps it at the first browser paint. The browser requests no automatic Nano-X client-background erase and coalesces exposures during first-page loading into the final page paint. The visible window still supports transfer cancellation and closing.

- WebNX waits for the window manager to realize the initial frame, then paints the first document with decoded GIFs. Nano-X uses packed colour bitmaps for complex GIF rows in all colour modes, retaining the span path for simple rows. Identical opaque source rows are batched into clipped spans (PR #16).
- Native ELKSWeb also defers the initial placeholder paint and keeps its direct packed-pixel rendering.
- The monochrome scrollbar follows the actual viewport width in windowed mode. The 640-pixel fullscreen geometry is preserved.

- Use ELKS `net start -d` to start networking without FTP and Telnet. The earlier browser-specific helper has been removed.
- `/lib/web/memory.htm` explains network-only startup, `exec`, the opt-in PPC kernel profile and its tradeoffs. The full [memory report](LOW-MEMORY.md) remains in the source tree; on ELKS use `man web`.
- Kernel configuration is manual and optional. No boot file, network configuration, kernel or Nano-X server is replaced. If UMB is already configured, it remains a kernel setting. See [the upstream allocator fix](https://github.com/ghaerr/elks/pull/2877) before enabling UMB.

## Candidate installation

Keep the working 0.7 installation and its configuration backed up if you want to compare the two builds.

For a manual normal-path installation, the package owns `/bin/web`, `/bin/webnx` and one set of shared `/lib/web` pages and `/lib/man1/web.1`. This is still one combined package. Use the current EPT upgrade command to replace old package-owned paths. Native binaries can also be run from a separate directory for comparison; the built-in default pages still use `/lib/web`, so pass a candidate page path or HTTP URL explicitly when testing privately.

The 8088retro nightly catalogue carries this candidate; general remains at 0.7. Set `REPO=http://ept.8088retro.com` in `/etc/ept.cfg`, then run:

```sh
ept update
ept install -n elksweb
web --version
webnx --version
```

Both report 0.7.5dev8. The combined package upgrades the normal installation paths, so keep a separate copy of 0.7 if you want side-by-side testing. The upstream EPT nightly recipe tracks main; availability depends on its next build. This build contains no new EMS/XMS storage, UMB support, protected-mode qualification or 512 KB online-browsing claim.

## Preserved behavior

The window change applies to WebNX. The candidate retains the 0.7 first-load GIF repaint, split GIF workspace, DNS/image-loading fixes, HP cooked keys, PPC/HP serial mouse and Nano-X row rendering. The corrupting experimental PPC scroll-copy path remains excluded. Issues outside this candidate, including the live page-cache report, remain separate.

## Validation

Dev8 passed 403 host browser tests, 26 platform tests, the Nano-X event, text and image suites, both 8086 ISA audits, and an EPT upgrade from dev6 with all 11 files verified. The mixed GIF/placeholder page matched dev7 pixel-for-pixel in the browser area over windowed/fullscreen transitions in CGA, EGA and protected-mode HWVGA QEMU. In the driver request tests, 639 alternating colour pixels (including a transparent pixel) used four bitmap requests, and six clipped identical rows used two filled rectangles. WebNX grew by 496 bytes (104,664 bytes total); the direct executable remains 101,608 bytes. The package occupies 232 KiB in 1 KiB file blocks. The new colour-rendering speed on physical PC-98 remains to be measured. On the physical PPC512 in CGA, WebNX rendered both welcome GIFs with 134 KiB of main memory free, and the direct browser loaded the online FrogFind page and GIF. Both exited cleanly, Nano-X and NXDSKTOP survived the WebNX close, and FTP/Telnet and the login configuration were restored. The automatic resize clamp was not observed during this run.

Dev7 passed 402 host browser tests, 26 platform tests, both 8086 ISA audits and an EPT upgrade from dev6. The new package has 11 files and occupies 231 KiB of 1 KiB file blocks versus 259 KiB for the previous upstream nightly.

Dev6 passed 412 host browser tests, 26 platform tests, the Nano-X event, text and image suites, and both 8086 ISA audits. The CGA, EGA and protected-mode HWVGA QEMU runs preserved the FrogFind GIF and placeholder through both Ctrl+W transitions and returned to the desktop. The settled browser image matched before and after both transitions. Native CGA also rendered and scrolled the mixed page and returned to the shell.

The physical PPC 512 in CGA mode displayed the FrogFind GIF and placeholder in a 480 x 150 window, clamped a 220 x 140 resize to 240 x 140 and closed normally while Nano-X and NXDSKTOP remained running. With networking active and FTP/Telnet stopped, 55 KiB of main memory remained free while loaded; the test restored both daemons and the original login configuration. The PPC Nano-X build lacks keyboard injection, so physical Ctrl+W transition and visual flicker testing remain pending.

Dev5 passed 412 host browser tests, 26 platform tests, the Nano-X event, text and image suites, and both 8086 ISA audits. CGA and EGA QEMU checks displayed a real GIF beside an image placeholder, preserved the window/fullscreen toggle and returned to the desktop. Native CGA QEMU rendered and scrolled the same mixed page and returned to the shell.

### CompuADD colour GIF redraw benchmark

Physical CompuADD 316s 386 (16 MHz), using the same existing ELKS boot configuration and HWVGA Nano-X server for both browser builds. The offline benchmark draws four synthetic GIF fixtures three times per version and reports median times in milliseconds. Drawing includes a synchronous Nano-X server fence; decoding is measured separately. No network requests are involved.

| Fixture | Dev5 draw (ms) | Dev8 draw (ms) | Speedup | Dev5 / dev8 decode (ms) |
| --- | ---: | ---: | ---: | ---: |
| Flat | 1200 | 100 | 12.0× | 1020 / 1020 |
| Bands | 450 | 150 | 3.0× | 1040 / 1040 |
| Checkerboard | 82440 | 1810 | 45.5× | 1010 / 1010 |
| Noisy | 78260 | 9590 | 8.2× | 1400 / 1400 |

The physical run completed and returned to the shell. The unchanged decode times isolate the improvement to rendering, including server completion. The equivalent emulated comparison also checked the rendered fixtures for exact pixel equality. These figures are for local GIF redraws, not page downloads, whole-browser performance, or other hardware; the physical Tandy comparison is still pending.

### PPC placeholder benchmark

Physical Amstrad PPC 512 with PicoMEM 2, CGA 640 x 200, with the existing 640 KiB plus 64 KiB UMB profile. Networking stayed active while FTP and Telnet were stopped for the test. The same instrumented binary per renderer alternated the original and new border code on a local page with two 152 x 51 placeholders. Each timing is the mean of two runs per path; first-page timing begins after platform initialization and ends after completed painting, and the second timing covers six cached page redraws. Nano-X timings include a synchronous server round trip at each measurement boundary.

| Renderer | Operation | Original | Clipped spans | Reduction |
| --- | --- | ---: | ---: | ---: |
| WebNX | First page | 14.10 s | 5.07 s | 64.1% |
| WebNX | Six redraws | 61.10 s | 6.95 s | 88.6% |
| ELKSWeb | First page | 1.97 s | 1.89 s | 4.1% |
| ELKSWeb | Six redraws | 2.78 s | 2.18 s | 21.6% |

All eight runs completed with two placeholders and no decoded images. The visible WebNX client/desktop area above the taskbar clock and the full native CGA display matched pixel for pixel. The original login configuration and network daemons were restored. These timings target placeholder-heavy pages; GIF decode and network transfer times are not isolated by this benchmark. HP and PC-98 hardware retests remain welcome.

### Previous candidate checks

The preceding dev4 candidate passed 411 host browser tests, 26 platform tests, the Nano-X event, text and image suites, and both 8086 ISA audits. QEMU runs in real-mode CGA and EGA and protected-mode HWVGA verified the windowed first page with a GIF, the Ctrl+W toggle in both directions and clean exit with NXDSKTOP still running. The host tests also verify that the GC is configured before the first map, `NOBACKGROUND` is set, and early exposure damage is coalesced. On the physical CGA PPC, a separate dev4 test confirmed the mapped 480 x 150 window has `NOBACKGROUND`, rendered the local FrogFind GIF, clamped a 220 x 140 resize to 240 x 140 and closed normally with NXDSKTOP running. With networking active and FTP/Telnet stopped for memory, 120 KiB of main memory was free while loaded. Both daemons and the login configuration were restored afterward. Visual startup flicker on other hardware remains a tester-verification item.

The physical PPC 512 with PicoMEM 2 showed improved WebNX startup and GIF loading in both ATI EGA and built-in CGA, with the CGA scrollbar confirmed after the fix. The native CGA comparison used the same instrumented binary with the first-page optimization disabled or enabled. Two runs per mode measured launch through complete page rendering. Welcome averaged 32.45 s before and 31.47 s after, FrogFind 13.69 s before and 12.81 s after. All eight runs showed every GIF and exited successfully with networking, FTP and Telnet active. These are measurements of the preceding test builds; HP 200LX and PC-98 hardware verification remains pending for this packaged candidate.
