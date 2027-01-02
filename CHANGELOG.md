# Changelog

## 0.7.5dev18 — development candidate

- Use one 160×54 transparent blue-and-black console logo. Read ordinary HTML image sources and dimensions on every page. Drop the custom source and EGA height attributes and the palette change tied to a filename.
- Speed up transparent colour GIFs in both browsers by prefilling solid transparent backgrounds on full frames, decoding repeated colours in pairs and copying aligned masks and pixel rows at natural width. Skip fully transparent rows and empty aligned groups on planar displays.

## 0.7.5dev17 — development candidate

- Use the colour logo by default on the hosted ELKSWeb welcome and colour demo pages. Monochrome and blue/yellow CGA select the two-colour GIF before downloading. Existing local pages can still specify a colour alternative.

## 0.7.5dev16 — development candidate

- Stage only one executable and one manual per browser. Keep console and Nano-X installations independent.
- Prefer personal local pages. Otherwise fetch the welcome page and display-specific artwork from elksweb.8088retro.com.
- Provide an interactive offline guide on Ctrl-G, on default connection failure or at `about:home`.
- Treat local paths entered in the address bar as files even while viewing an online page.

## 0.7.5dev15 — development candidate

- Start `web` using `MODE` or hardware detection. Keep `-video` for per-launch overrides.
- Allocate less memory for short link lists and image addresses. Report skipped images when a page exceeds the cache limit.
- Allow each browser to use a personal `home.htm`. Ship shorter welcome pages and generate independent offline help from one source. Keep the colour demo and chart in the source tree.

## 0.7.5dev8 — development candidate

- Integrate [PR #16](https://github.com/l00nix/ELKSWeb/pull/16): batch identical opaque GIF rows into clipped spans. Use bounded colour bitmap drawing across Nano-X display modes when it reduces requests.

## 0.7.5dev7 — development candidate

- Issue #28: use web, webnx, /lib/web and man web; remove redundant installed paths.

## 0.7.5dev6 — development candidate

- Use the ELKS network-only startup command, net start -d, and remove the redundant webnet helper.

- Integrate Astrobleem’s PR #26 to reduce fullscreen-exit flicker by retaining the outgoing Nano-X window until the replacement has painted.

## 0.7.5dev5 — development candidate

- Apply [astrobleem's PR #13](https://github.com/l00nix/ELKSWeb/pull/13) to draw image placeholder borders with clipped spans instead of individual pixels. Preserve exact border and label pixels in both renderers.
- Six physical PPC CGA redraws of a two-placeholder page dropped from 61.10 s to 6.95 s in WebNX and 2.78 s to 2.18 s in ELKSWeb, with exact matching visible pixels.
- Retain dev4's startup mapping, GIF performance, CGA scrollbar and HP/PPC fixes.

## 0.7.5dev4 — development candidate

- Delay the initial WebNX window map until the first browser paint and request `GR_WM_PROPS_NOBACKGROUND` to prevent automatic client-background erases.
- Coalesce exposure damage during startup while retaining transfer-time cancellation, the full repaint path for subsequent events, the Ctrl+W toggle, and the previously verified CGA/EGA GIF and scrollbar fixes.

## 0.7.5dev3 — development candidate

- Wait for the Nano-X window frame before drawing the first page, and defer first-page painting until GIF decoding completes in both browsers.
- Accelerate complex EGA colour GIF rows with Nano-X bitmap drawing and correct monochrome scrollbars at window widths below 640 pixels.
- PPC EGA/CGA test builds confirmed GIF rendering and window startup. Native CGA launch-to-page measurements improved by 3.0% for the welcome page and 6.4% for FrogFind.
- Retain the existing HP/PPC input and graphics fixes, shared assets, windowed default, fullscreen toggle and networking-only helper. Stable 0.7 stays in general.

## 0.7.5dev — development candidate (2026-11-29)

- Add `webnet`, a small networking-only launcher using `/etc/net.cfg`, without starting FTP/Telnet or invoking network hooks. Preserve configured Ethernet, SLIP/CSLIP, MTU and address arguments; propagate ktcp failures.
- Add a shared offline low-memory guide and documented opt-in PPC kernel profile. Record 0.7-based physical measurements separately from candidate validation.
- Keep the 0.7 browser engine and HP/PPC fixes unchanged apart from version identity. Update shared page labels, including the previously stale colour-demo title.
- Keep UMB disabled: the PPC trial exposed an aligned-allocation defect requiring separate ELKS kernel work. No EMS/XMS backend, kernel or Nano-X server is bundled. Stable 0.7 remains available.

## 0.6 — release (2026-11-25)

- Fix first-load GIF placeholders after mouse navigation: preserve the new page image repaint instead of clipping it to a stale focus region. Covers both ELKSWeb and WebNX without an extra full-page redraw.
- Confirm the fix on the physical PPC: FrogFind now shows its frog on the first mouse-click load, without F2 or F5 (tested as 0.6.4test1). Ask for PC-98 verification following Takahiro Yamada’s PR #5 report.
- Add regressions for text links, image links and form submission in both compile paths at three display heights; all 366 core tests pass.
- Retain astrobleem’s graphics, Nano-X, form and download contributions, ghaerr’s shared-package guidance, and existing HP/PPC input, display and GIF fixes. Publish the combined release in general and nightly; 0.5 remains available on GitHub for comparison, and issues #7/#8 stay open.

## 0.6.4dev — download repaint and save flushing

- Apply [astrobleem’s two follow-up patches](https://github.com/l00nix/ELKSWeb/issues/7#issuecomment-7156977194) independently: repaint only download controls during filename editing, and call `sync()` after successful close before reporting “File saved”.
- Preserve form submission, save error/cancellation handling, shared assets, GIF and HP/PPC fixes. General 0.5 is unchanged.
- Extend direct/Nano-X repaint tests across long filenames, colour/inversion, caret and focus changes; verify flush ordering and save-failure paths.
- Record the reporter’s physical 0.6.3dev form fix confirmation. Keep #7 open for verification of this candidate; the reported FrogFind page-cache failure is separate.

## 0.6.3dev — form-field repaint fix

- Apply [astrobleem’s issue #7 fix](https://github.com/l00nix/ELKSWeb/issues/7):
  typing, deleting and moving the caret repaint the focused field band rather
  than the full page in both WebNX and the direct browser.
- Preserve the full-redraw fallback for viewport changes, form submission,
  HP/PPC input and display fixes, GIF handling and the combined package.
- Add framebuffer-write and full-repaint-equivalence regression checks for
  both compile paths. Issue #7 stays open pending tester verification.

## 0.6.2dev — one package, one welcome page

- Follow ghaerr’s PR #5 suggestion: one `elksweb` nightly contains both
  executables and all pages/images. Both clients report 0.6.2dev.
- Both clients open `/lib/web/welcome.htm`, displaying ELKSWeb and WebNX
  logos, shared controls and direct-console/Nano-X differences.
- Preserve prior page paths as compatibility copies from the same sources.
  Document and test one-time removal of old split packages before migration.
- Retain HP/PPC, graphics, GIF and performance fixes; no new EMS/kernel or
  low-memory claims. Stable 0.5 and open Nano-X reports are unchanged.

## 0.6dev2-nx2 — WebNX branding nightly

- Integrate astrobleem’s PR #6: WebNX window, document and console labels,
  a 1,519-byte transparent logo, and a Nano-X colour demo.
- Adapt its assets to shared `/lib/web/` ownership by `webdata`: `welcnx.htm`,
  `colornx.htm` and `webnx.gif`. Direct pages and executable identity stay intact.
- Keep standard GrOpen/GrClose lifecycle and existing HP/PPC fixes.
  This branding update does not resolve the open PC-98 or memory issues.

## 0.6dev2 / 0.6dev2-nx1 — shared-assets nightly

- Follow ghaerr's PR #5 guidance: both clients use `/lib/web/`, with `welcnx.htm`
  for Nano-X and shared GIF files. EPT `webdata` owns these files; executables
  are separately owned by `elksweb` and `webnx`. Install webdata explicitly.
- Keep `elksweb` named as before and preserve manually installed legacy default
  pages as fallback. Missing defaults print an installation hint before graphics.
- Document ordinary Nano-X GrOpen/GrClose operation. Manual server starts are
  diagnostic only; session shutdown and console restoration belong to Nano-X.
- Record astrobleem's emulator-only `clear` overlay workaround and tyama501's
  physical PC-98 reports without claiming the overlay/exit issue is fixed.
- No new EMS/kernel support or changes to HP/PPC input fixes.


## 0.6dev1 — development candidate (2026-11-22)

- Integrate [@astrobleem’s PR #3](https://github.com/l00nix/ELKSWeb/pull/3): VGA 640x480 16-colour rendering, plane-aware cursor restoration and faster VGA/CGA/EGA viewport scrolling. Preserve monochrome VGA with `-video vga-mono`.
- Integrate the independent [colour GIF workspace fix](https://github.com/astrobleem/ELKSWeb/commit/663cea00ca788007dd9de3ababcea35d9a46611c): split the colour LZW workspace into smaller allocations and allocate the column map only when needed. Monochrome retains its 16 KB workspace.
- Preserve the 0.5 startup/GIF improvements, HP cooked keys, PPC/HP serial mouse, local-console handling, inversion and image-memory diagnostics.
- Update both welcome pages and provide a separate candidate package for comparison with 0.5. No EMS, Nano-X, kernel change or new 512 KB support claim. See [candidate notes](docs/RELEASE-0.6dev1.md).

## 0.5 — release (2026-11-18)

- Promote the 0.5dev2 code, including all dev1 colour features and dev2 startup/GIF performance improvements, to the general release.
- Credit [@astrobleem](https://github.com/astrobleem) for Tandy/PCjr 16-colour rendering, colour GIFs, HTML colours, themes, keyboard handling and colour demo assets. Add his test photographs with permission.
- Preserve the HP/PPC console, cooked-key, serial-mouse, inversion and image-memory diagnostics, including [@ghaerr’s feedback](https://github.com/ghaerr/elks/discussions/2185).
- Update both welcome pages, release packages and EPT general-catalogue installation. No kernel changes, EMS/XMS storage or new 512 KB online-browsing claim.

## 0.5dev2 — performance development prerelease (2026-11-17)

- Speed monochrome glyphs and natural-width GIF drawing with clipped packed-byte rows, preserving masking, inversion and CGA banking.
- Stage monochrome GIF output one row at a time before copying to far memory; preserve transparency, interlacing, aspect correction and colour decoding.
- Accelerate monochrome clears and solid fills with 8086 string instructions. PPC first-frame latency fell from 6.21 to 4.97 seconds in three alternating runs per build.
- Earlier controlled PPC tests of the GIF/text changes reduced complete welcome loading by 22.9% and a FrogFind snapshot with its GIF by 14.5%. These are separate frozen-content measurements, not final-package live Internet timings.
- Retain [@astrobleem’s colour contribution](https://github.com/l00nix/ELKSWeb/issues/2), [@ghaerr’s console and usability feedback](https://github.com/ghaerr/elks/discussions/2185), and the existing HP cooked keys, PPC mouse, inversion and console-restoration fixes.
- Add byte-level framebuffer checks and keep the FrogFind mirror with its GIF in the performance workload set. No EMS/XMS storage or new 512 KB online-browsing support is introduced.

## 0.5dev1 — development prerelease (2026-11-17)

- Integrate [@astrobleem’s Tandy/PCjr contribution](https://github.com/l00nix/ELKSWeb/issues/2), preserving its original commits and attribution: native 16-colour rendering, colour GIFs, bounded image storage/retries, basic HTML colours, narrow layout and keyboard support.
- Retain 0.4 local `/dev/tty1` selection/input, HP cooked keys and inline image memory diagnostics.
- Adopt the medium memory model; matching kernel video reservations are required for colour modes. HP/PPC hardware and memory qualification remain open.
- Correct disassembly at medium-model relocation symbols and validate both executable text sections.
- Package monochrome and colour welcome assets, corresponding source, checksums and validation scope. EMS/XMS image storage and broader adaptive-memory management are not included.


## 0.4 — experimental beta (2026-11-17)

- Open `/dev/tty1` directly for the graphics keyboard and startup display
  selector, following [@ghaerr's console guidance](https://github.com/ghaerr/elks/discussions/2185#discussioncomment-19257446).
  Remove the `/dev/tty` and borrowed-stdin fallback. Preserve the HP cooked-key
  option and restore console settings on exit, cancellation and startup failure.
- Show inline image allocation failures in the status bar, including GIF
  workspace failures. Reuse the existing image error buffer and clear it when
  loading a new page. This improves diagnosis of [issue #1](https://github.com/l00nix/ELKSWeb/issues/1);
  it does not reduce GIF memory requirements or establish 512 KB online support.
- Freeze the 0.35dev candidate as 0.4, retaining HP cooked keys, serial-mouse
  support, inversion and the monochrome CGA/EGA/VGA renderer. The owner reported
  the candidate working on the HP 200LX after separate system-image repairs;
  PPC candidate photographs show the welcome page and GIF. These observations
  are not a full hardware retest of the newly versioned binary.
- Refresh executable, welcome page, downloads and installation documentation.
  See [0.4 release notes](docs/RELEASE-0.4.md) for scope and remaining limits.

## 0.3 — experimental beta (2026-10-25)

- Keep the requested URL visible while fetching a new page. Successful redirects
  show the final URL; failed loads restore the current page's address.
- Read the startup display choice as a complete line so ELKS handles Backspace.
  Erasing the choice and pressing Enter selects the default CGA mode.
- When `/dev/tty` is unavailable, try a read/write terminal on standard input,
  verify that it supports graphics, and restore shared terminal settings on exit.
  This guarded fallback does not establish a fix for the intermittent upstream
  console problem; that investigation remains open.

These changes follow [@ghaerr's feedback](https://github.com/ghaerr/elks/discussions/2185#discussioncomment-19170548).
Thanks also to @l00nix for the PPC 512 and HP 200LX DS hardware checklist,
including serial-mouse checks on both devices.

The welcome page identifies 0.3, describes the new behavior, and labels the
updated `http://68knews.8088retro.com/` link **68k news mirror**. FrogFind and
HTTPedia remain available. The standalone executable remains `elksweb`; runtime
and corresponding-source packages remain separate. Both build workflows and
the 8086/8088 target are preserved.

User checks of 0.3-dev1 recorded 16 passes on the PPC and 17 on the HP, with
address editing still partly open on both and the HP-only cooked-key test N/A
on the PPC. These are candidate hardware observations, not controlled speed
measurements or a separate retest of the newly versioned 0.3 executable.
See [0.3 release notes](docs/RELEASE-0.3.md) for release validation and remaining
limits, including the unresolved 86Box cold-boot exit anomaly.


## 0.2 — experimental beta (2026-10-24)

ELKSWeb remains a native graphical HTTP browser for IBM PC compatibles running
ELKS, including the HP 200LX. The executable is named `elksweb`.

### Navigation and drawing

- Add `http://` to address-field input without `://` or a leading `/`, while
  preserving explicit schemes and local paths. Suggested by
  [@ghaerr](https://github.com/ghaerr/elks/discussions/2185#discussioncomment-19129624).
- Reduce startup, address-editing and keyboard-focus redraws. Tab/Shift-Tab repaint
  affected focus bands; clicking a link no longer repaints the old page before
  starting navigation. Based on
  [@ghaerr's blinking report](https://github.com/ghaerr/elks/discussions/2185#discussioncomment-19083542),
  [@sammothxc's 8088 report](https://github.com/ghaerr/elks/discussions/2185#discussioncomment-19089146),
  and Alex (@l00nix)'s PPC 512 click testing.
- Repaint image areas when declared dimensions already fix the layout; retain
  reflow when image dimensions require it. Skip redundant GIF background
  initialization for a full-canvas first frame, preserving initialization for
  partial frames. @sammothxc's image-placeholder and slow-GIF feedback guided this
  work. These changes benefit qualifying GIFs on any page, not just the welcome
  logo; no hardware speed multiplier is claimed.

### Fonts and mouse

- Replace the previous fonts with public-domain X.Org fixed fonts: 6x10 small,
  6x13 body and 7x14 large, with dedicated bold body/large faces. Adjust controls
  and clipping for the taller text. @ghaerr suggested X11 6x13; @sammothxc also
  reported CGA legibility problems, and Alex selected and checked the PPC font.
- Honor ELKS `MOUSE_TYPE`/`MOUSE_PORT` conventions with browser-specific overrides.
  Use ttyS0 for serial mice on hardware and ttyS1 with the QEMU environment flag.
  Keep PS/2 support and keyboard-only operation. Suggested by @ghaerr.
- Improve Microsoft serial packet handling, use a larger pointer and slower
  subpixel motion, and coalesce bounded motion input while preserving button
  transitions. Alex's PPC tests used Microsoft Serial Mouse 2.0A and E6QMOUSE X31
  mice through a 9-pin/25-pin mouse adapter. Hardware coverage remains limited.

### Installation and help

- Install welcome HTML, logo, provenance and consolidated notices under
  `/lib/elksweb`; retain `/root/welcome.htm` as a compatibility fallback.
  Requested by [@ghaerr in PR #2837](https://github.com/ghaerr/elks/pull/2837#issuecomment-6297863588).
- Refresh the welcome page with 0.2 identification, hostname entry, networking
  instructions and FrogFind, 68k.news and HTTPedia links. Explain `net start`
  following [@djohanse's report](https://github.com/ghaerr/elks/discussions/2185#discussioncomment-19086934).
- Retain the lightweight external builder alongside the separately audited
  developer build. Publish the standalone `elksweb` executable and separate
  runtime/corresponding-source archives with checksums.

### Validation and remaining work

The release checks cover host regressions, GIF differential decoding, the native
8086 instruction and memory audit, agreement between both builders, and QEMU
CGA/EGA/VGA normal/inverted welcome and GIF rendering with console restoration.
See [release notes](docs/RELEASE-0.2.md) for the distinction between automated,
emulator and hardware evidence. Detailed development logs remain local.

Large-page parsing, some click/load latency and broader hardware coverage remain
work in progress. The earlier 86Box cold-boot exit anomaly is still unresolved.
HTTP only; no TLS, CSS or JavaScript. GIFs display their first frame; JPEG/PNG
pixels are not decoded. HTTPedia availability depends on external DNS/site
service and was not established in the latest development checks.

## 0.1 — experimental beta

See [the historical 0.1 release notes](docs/RELEASE-0.1.md). Its hardware and
emulator evidence belongs to that executable and is not a 0.2 certification.
