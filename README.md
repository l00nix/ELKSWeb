> ⚠️ I’m developing this project with AI assistance out of personal interest. It may not fully align with the ELKS maintainer team’s architectural or development guidelines. Please use it at your own discretion. ⚠️

<p align="center">

  <img src="artwork/elksweb-wordmark-yellow-globe.png" alt="ELKSWeb logo" width="640">
</p>

# ELKSWeb and WebNX

ELKSWeb comes in two versions for [ELKS](https://github.com/ghaerr/elks) on 8086-class machines. **ELKSWeb (`web`)** draws directly on the graphics console. **WebNX (`webnx`)** runs in a window or full screen under Nano-X. Both use the same browser engine, written in C and built with the native ELKS IA16 toolchain. The [ELKS browser discussion](https://github.com/ghaerr/elks/discussions/2185) and [MicroWeb](https://github.com/jhhoward/MicroWeb) inspired the project.

## Installing the browsers

For normal use, run `ept install elksweb`. Stable EPT package 0.7.2 includes both browsers, which report version 0.7. Run `elksweb` on the console or `webnx` with a compatible Nano-X server.

## Separate nightly packages

The [8088retro testing catalogue](http://ept.8088retro.com/nightly/index) splits the browsers starting with **0.7.5dev9**. Each has its own executable, welcome page with one logo, offline help and manual. The direct browser needs no Nano-X software. WebNX needs a compatible Nano-X server, but it runs without the console browser.

We maintain both browsers in this repository. They share the browser engine, receive common fixes together and use the same version number. We build and publish both packages in parallel. Display-specific changes stay with the affected browser.

To test, set `REPO=http://ept.8088retro.com` in `/etc/ept.cfg` and run `ept list -n`. Look for **0.7.5dev12** beside both `elksweb` and `webnx`. Choose one package or install both with `ept install -n elksweb webnx`.

| Browser | Install for testing | Run | Manual | Welcome page |
| --- | --- | --- | --- | --- |
| Direct graphics | `ept install -n elksweb` | `web` | `man web` | `/lib/web/welcome.htm` |
| Nano-X | `ept install -n webnx` | `webnx` | `man webnx` | `/lib/webnx/welcome.htm` |

**Upgrading from a combined package?** Back up any customized files and close both browsers. The direct package no longer includes WebNX. Updating the old nightly alone removes its bundled `webnx`. To keep both, explicitly install `elksweb` first and `webnx` second in the same command shown above. For WebNX alone, remove the old combined `elksweb` package first. Avoid mixing an older combined package with the split packages because they own some of the same paths. To return to stable from the pair, run `ept remove webnx` followed by `ept install elksweb`.

Installing just `elksweb` in dev12 saves about 113 KiB of file data compared with the combined dev8 package. The two dev12 packages together contain 230,308 bytes, close to dev8’s 230,770 bytes. Press Ctrl-G for offline help. [Split source and test notes](https://github.com/l00nix/ELKSWeb/blob/codex/split-browser-packages/docs/SPLIT.md) · [Memory measurements](docs/LOW-MEMORY.md).

## Automatic welcome logo in 0.7.5dev12

Run `web -video auto` to detect the adapter and open the welcome page. To try colour EGA explicitly, run `web -video ega`. The direct browser supports **16 colours at 640×350** on a colour EGA adapter with at least 128 KiB of video RAM. Choose **Colour demo** on the welcome page to check all 16 colours.

Starting in dev11, `web` loads just one logo based on the active video mode.

| Video mode | Welcome logo |
| --- | --- |
| EGA, VGA, Tandy or PCjr colour | Blue and gold |
| CGA, `ega-mono` or `vga-mono` | Black and white |

Dev10 already supported colour EGA, but its welcome page always used the monochrome logo. Dev11 introduced the colour logo on the welcome page and scaled it down at runtime. **Dev12 stores the colour GIF at its displayed size of 160×54**. The file shrank from 7,316 to 946 bytes and its decoded pixels use 4,320 instead of 15,352 bytes. The displayed logo matched dev11 pixel for pixel on EGA and VGA.

WebNX uses its own logo and the display mode provided by the Nano-X server. We tested both dev12 browsers on a physical Amstrad PPC using CGA.

## Page loading speed

### Direct browser welcome page, dev10 to dev12

With the smaller GIF, `web` finished drawing the colour welcome page **about 15 seconds sooner than dev11** and **about five seconds sooner than dev10** on EGA and VGA. CGA still loads the same monochrome GIF.

| Display | dev10 | dev11 | dev12 | Time saved vs dev10 | Time saved vs dev11 |
| --- | ---: | ---: | ---: | ---: | ---: |
| CGA | 21.4 s | 21.4 s | 21.3 s | Within 1 s | Within 1 s |
| EGA | 32.1 s | 41.6 s | **26.8 s** | 5.3 s (16.5%) | 14.8 s (35.6%) |
| VGA | 33.1 s | 42.6 s | **27.7 s** | 5.4 s (16.4%) | 14.9 s (34.9%) |

We averaged two fresh boots per build and display in [MartyPC](https://github.com/dbalsom/martypc) emulating an IBM XT 5160 with ELKS 0.9.2. We timed each build’s local welcome page from the completed address in the toolbar to the first frame matching the finished page. We sampled about once a second, with networking disabled and boot time excluded. In dev12 the first body line was readable after 4.8 seconds on CGA, 7.7 on EGA and 8.6 on VGA.

These results cover the direct browser’s welcome page only. The GIF decoder and WebNX artwork stayed the same in dev12.

### Both browsers across the package split, dev8 to dev10

On the same local page with two GIFs, dev10 cut loading time by **33% for `web`** and **25% for `webnx`** compared with dev8. The first split build (dev9) retained dev8’s GIF optimisations. Both browsers now decode solid areas and scale half-width images faster. On the first page, `web` displays text while images load. WebNX waits for the images to limit redraws.

| Browser and page | dev8 | dev9 | dev10 | Time saved vs dev8 | Time saved vs dev9 |
| --- | ---: | ---: | ---: | ---: | ---: |
| `web` · Same two GIFs | 42.9 s | 42.9 s | 28.9 s | 33% | 33% |
| `webnx` · Same two GIFs | 84.4 s | 84.4 s | 63.2 s | 25% | 25% |
| `web` · Welcome page | 73.4 s | 37.2 s | 21.6 s | 71% | 42% |
| `webnx` · Welcome page | 140.0 s | 64.5 s | 52.0 s | 63% | 19% |

The two-GIF test used identical HTML and images across all three builds. Each browser produced the same final pixels in every version. The welcome page also benefited from the split. Each browser now loads one logo and a shorter page.

We averaged two runs per test in MartyPC emulating an IBM XT 5160 with 640 KiB RAM, CGA and ELKS 0.9.2. We timed local pages from the address bar appearing in `web` or the window title appearing in `webnx` until the visible page finished drawing. Screenshots were sampled about every 1–2 seconds. Compare versions within each row because the browsers have different starting points and window sizes.

## Earlier combined builds

**0.7.5dev8** [PR #16](https://github.com/l00nix/ELKSWeb/pull/16) batches identical opaque GIF rows, and complex colour rows use bounded bitmap drawing on all Nano-X colour displays. [Issue #28](https://github.com/l00nix/ELKSWeb/issues/28) reduces the runtime package to one shared asset set. In dev8, `man web` covered both clients. [PR #26](https://github.com/l00nix/ELKSWeb/pull/26) retains the outgoing WebNX window until its replacement has painted to prevent a desktop flash on fullscreen exit.  Astrobleem's [placeholder border optimization](https://github.com/l00nix/ELKSWeb/pull/13) replaces individual pixel operations with up to four clipped spans. The WebNX startup, GIF and monochrome scrollbar improvements remain. [Candidate notes](docs/RELEASE-0.7.5dev.md) · [Memory measurements](docs/LOW-MEMORY.md).

### Shared welcome page in 0.6.2dev

The [0.6.2dev shared-page update](https://github.com/l00nix/ELKSWeb/tree/dev/0.6-nanox) combines `elksweb` and `webnx` in one EPT package. Both open `/lib/web/welcome.htm`, showing both logos, common controls and the direct-console/Nano-X launch options, following [ghaerr's suggestion](https://github.com/l00nix/ELKSWeb/pull/5#issuecomment-7112604032). Thanks to [astrobleem](https://github.com/astrobleem) for the colour support, Nano-X contribution and WebNX artwork. Release 0.7 is available in the general catalogue.

**Physical Amstrad PPC 512 with PicoMEM 2:** the shared welcome page and both GIF logos, captured from the CGA framebuffer with inverted colours. The 640×200 pixels are enlarged for readability. This checks welcome-page rendering in the current configuration, not stock 512 KB or Nano-X operation.

![ELKSWeb 0.6.2dev shared welcome page on the physical PPC 512 in inverted CGA](docs/screenshots/0.6.2dev/ppc-shared-welcome.png)

**ELKS virtual machine:** the same welcome page in 640×480 VGA colour on a QEMU 486 with 8 MB RAM. This is the direct `elksweb` renderer.

![ELKSWeb 0.6.2dev shared welcome page in VGA colour in QEMU](docs/screenshots/0.6.2dev/vga-shared-welcome.png)

**Shared colour demo:** both logos, coloured text and the 16-colour palette in the same VGA virtual machine.

![ELKSWeb 0.6.2dev shared colour demo in VGA in QEMU](docs/screenshots/0.6.2dev/vga-colour-demo.png)

Available through the [8088retro EPT catalogues](http://ept.8088retro.com/). Set `REPO=http://ept.8088retro.com` in `/etc/ept.cfg` and use `ept install elksweb` (or add `-n` for nightly); `/local` is no longer required. Fresh installs need no package removals; users of the old split packages should follow the [migration guide](https://github.com/l00nix/ELKSWeb/blob/dev/0.6-nanox/docs/NANOX-EXPERIMENT.md#install-and-migrate) first. [Capture details](docs/screenshots/0.6.2dev/captures.json). For a later successful physical PC-9801RX report, see [WebNX hardware testing](#nec-pc-9801rx--webnx). Broader Nano-X startup and intermittent logo checks remain ongoing.

## Live browsing on retro hardware

### Amstrad PPC 512

The FrogFind mirror and its frog GIF displayed on the Amstrad PPC 512's original LCD during ELKSWeb testing with PicoMEM 2. Photograph by l00nix.

![FrogFind mirror and frog GIF displayed by ELKSWeb on the Amstrad PPC 512 LCD](docs/screenshots/ppc512/frogfind-lcd-photo.jpg)

HTTPedia displayed on the PPC 512 during 0.3-dev1 hardware testing. Photograph by l00nix.

![HTTPedia displayed by ELKSWeb on the Amstrad PPC 512 LCD](docs/screenshots/ppc512/httpedia-lcd-photo.jpg)

### Amstrad PPC 512 — ATI EGA Wonder 800 / WebNX

Physical PPC testing with **PicoMEM 2 expanding conventional RAM to 640 KB**, an external **ATI EGA Wonder 800** and an **MCE2HDMI** adapter. WebNX uses a separate Nano-X server built for **640×350, 16-colour EGA**, on ELKS 0.9.2 in real mode. Online FrogFind with its colour GIF and HTTPedia with images worked in this 0.7-based test setup. The direct browser used monochrome EGA in that build.

**Memory settings used:** `buf=16` in `/bootopts` reduced disk buffers from 64 KB to 16 KB, freeing 48 KB after reboot at the cost of less disk caching. FTP and Telnet were stopped for browsing, with `ktcp` retained; `exec` avoided keeping an extra launcher shell resident. These are tested settings for this machine, not a stock 512 KB qualification. No EMS/XMS browser storage or new ELKS kernel patch was used.

Photographs by l00nix: FrogFind, HTTPedia and the local colour demo, with the ATI card visible.

<img src="docs/screenshots/ppc512/ega/frogfind-photo.jpg" alt="WebNX displaying FrogFind and its colour frog GIF on the PPC with an external ATI EGA Wonder 800" width="800">

<img src="docs/screenshots/ppc512/ega/httpedia-photo.jpg" alt="WebNX displaying HTTPedia with its image on the PPC through the ATI EGA Wonder 800" width="800">

<img src="docs/screenshots/ppc512/ega/colour-demo-photo.jpg" alt="PPC and ATI EGA Wonder 800 displaying the WebNX colour demo and sixteen-colour chart" width="800">

**Remote colour capture from the physical PPC:** this earlier local-page capture stopped networking to free memory. Later 0.7-based tests captured online FrogFind with `ktcp` running, FTP/Telnet stopped and no extra launcher shell. The tested kernel profile provided further headroom; see the [memory report](docs/LOW-MEMORY.md). The working EGA build remains available for comparison. The demo page's older 0.6 title is static content, not the executable version.

![640×350 remote sixteen-colour capture from the physical PPC and ATI EGA Wonder 800](docs/screenshots/ppc512/ega/remote-colour-capture.png)

[Hardware test report](https://github.com/l00nix/ELKSWeb/pull/5#issuecomment-7255326738) · [Image provenance](docs/screenshots/ppc512/ega/provenance.json).

### HP 200LX

ELKSWeb 0.2 on a physical HP 200LX, showing the welcome page and the FrogFind mirror with its GIF. Photographs by l00nix.

![ELKSWeb 0.2 welcome page on a physical HP 200LX](docs/screenshots/hp200lx/0.2/welcome-photo.png)

![ELKSWeb 0.2 displaying FrogFind and its frog GIF on a physical HP 200LX](docs/screenshots/hp200lx/0.2/frogfind-photo.png)

<a id="nec-pc-9801rx--webnx-064dev"></a>

### NEC PC-9801RX — WebNX

[Takahiro Yamada (@tyama501) reported successful physical PC-9801RX testing](https://github.com/l00nix/ELKSWeb/pull/5#issuecomment-7167416434) after installing 0.6.4dev through EPT: launching WebNX from `nxterm` after `nxstart`, opening the FrogFind and EPT mirrors, clicking welcome-page links with the mouse, and closing the browser. His configuration had **XMS enabled, with `httpd` and `ftpd` not running**. These are the reported test conditions, not a general minimum-memory requirement or a claim that the browser stores images in XMS.

[Takahiro subsequently confirmed that WebNX 0.6.1dev displays the frog on the first load without reloading](https://github.com/l00nix/ELKSWeb/pull/5#issuecomment-7223112379), and thanked us for the Ctrl-key controls. His updated FrogFind photograph is below; the welcome and EPT photographs are from the earlier 0.6.4dev test. Photographs by Takahiro Yamada, reproduced with his permission. Download-fix verification in [#7](https://github.com/l00nix/ELKSWeb/issues/7) and the separate page-cache report in [#8](https://github.com/l00nix/ELKSWeb/issues/8) remain pending.

<img src="docs/screenshots/pc9801rx/0.6.4dev/welcome-photo.jpg" alt="Takahiro Yamada's PC-9801RX displaying the shared ELKSWeb and WebNX 0.6.4dev welcome page with both logos" width="800">

<img src="docs/screenshots/pc9801rx/0.6.1dev/frogfind-photo.jpg" alt="Takahiro Yamada’s PC-9801RX displaying the FrogFind mirror and frog GIF in WebNX 0.6.1dev" width="800">

<img src="docs/screenshots/pc9801rx/0.6.4dev/ept-photo.jpg" alt="WebNX displaying the 8088retro EPT mirror on PC-9801RX" width="800">

## Design

The C++, networking, graphics-dependency and memory concerns raised in [the ELKS graphical-browser discussion (#2185)](https://github.com/ghaerr/elks/discussions/2185) guide the implementation:

- **C and the native ELKS toolchain:** IA16 GCC and ELKS libc; no C++ runtime or OpenWatcom requirement.
- **ELKS networking:** native sockets and the ELKS `ktcp` service; no DOS packet driver or mTCP dependency. Direct access is HTTP only.
- **Direct graphics:** `web` draws directly to CGA, EGA, VGA or Tandy/PCjr video memory and uses ELKS console interfaces. Microwindows/Nano-X is not required.
- **Bounded memory:** segmented storage, explicit document limits and a small disk-backed source cache. These choices reduce conventional-memory pressure but currently incur substantial CPU and disk costs.

## Tested configuration and requirements

- An ELKS system with graphics-capable console interfaces and a working native network stack.
- 8088-compatible processor target. Earlier candidates were exercised in 86Box with an Intel 8088 at 4.77 MHz and 640 KB RAM. The owner confirms the exact 0.1 executable runs on the standard HP 200LX and DS HP 200LX, with smoother scrolling reported on the standard HP. Installation identities were verified separately from those owner graphics reports. Exact-0.1 86Box welcome, scrolling and a normal-shell exit passed; an earlier cold-boot exit anomaly remains unresolved. See the release notes.
- CGA 640×200 monochrome, colour EGA 640×350 with at least 128 KiB of video RAM, or VGA 640×480. Since dev10, `web` defaults to 16 colours when you select EGA or VGA. Both adapters also support monochrome. [WebNX can use a colour EGA Nano-X server](#amstrad-ppc-512--ati-ega-wonder-800--webnx). Mode selection and console restoration are exercised in QEMU and Windows 86Box; 0.1-specific results are recorded in the release notes. [CGA capture](docs/screenshots/frogfind-build004-cga-86box.png) · [EGA capture](docs/screenshots/frogfind-build004-ega-86box.png) · [VGA capture](docs/screenshots/frogfind-build004-vga-86box.png).
- Tandy 1000 or expanded PCjr built-in video at 320×200 in 16 colours, on an ELKS kernel that reserves the video memory at boot: the Tandy branch with `tandyvideo=1` in `/bootopts`, or the matched PCjr kernel and bootloader. ELKSWeb asks the kernel (`MEM_GETTANDY`/`MEM_GETPCJR` on `/dev/kmem`) and offers the mode only when the reservation is confirmed. The kernel must also have medium-model executables enabled (`CONFIG_EXEC_MMODEL`, on in the stock configurations).
- A writable `/tmp` for page caching.
- Keyboard navigation and serial-mouse input; 0.3-dev1 mouse movement and clicking passed user checks on the PPC 512 and HP 200LX DS. PS/2 coverage remains limited.

640 KB is the tested configuration, not a proven minimum. General ELKS compatibility is the priority.

### HP 200LX keyboard compatibility

On the [tested HP-specific ELKS setup](https://github.com/l00nix/elks-on-hp200lx), set this flag in the same shell before launching the browser:

```sh
export ELKSWEB_COOKED_KEYS=1
elksweb
```

`ELKSWEB_COOKED_KEYS=1` keeps ELKS-translated keyboard input (characters and escape sequences) instead of enabling the browser's default raw scan-code input. It is a compatibility setting for that HP setup, not a general requirement for IBM PCs or the PPC 512. Leave it unset for normal operation; use `unset ELKSWEB_COOKED_KEYS` to restore the default for subsequent launches.

Serial-mouse setup uses the same settings as the PPC 512, with the HP's cooked-key setting retained. The standard HP Connectivity Pack cable also needs a null-modem adapter for a mouse. See [HP 200LX mouse setup](docs/INSTALL.md#hp-200lx-serial-mouse) for wiring, port ownership and the complete launch command.

## Current features

HTTP and local HTML/text files, relative links, redirects, anchors, scrolling, forms, tables, lists, GIF images (monochrome or 16 colours on VGA, Tandy/PCjr and, from dev10, direct EGA) and binary downloads. On colour displays, `<body bgcolor text link>` and `<font color>` are honoured with the nearest of the 16 fixed colours. PNG/JPEG dimensions are recognized for layout, but their pixels are not decoded. JPEG decoding is outside the current scope and is likely to remain outside future releases, similar to MicroWeb. Features have differing levels of test coverage; see [tests](tests/README.md).

## Colour support in 0.5

Thanks to **[@astrobleem (Chad Doebelin)](https://github.com/astrobleem)** for contributing native **Tandy/PCjr 320×200, 16-colour support**, colour GIF decoding, HTML text/background/link colours, light and dark themes, narrower layout and keyboard handling. He also contributed `color.htm`, the colour logo and the colour chart. His original commits are preserved in the project history; see [issue #2](https://github.com/l00nix/ELKSWeb/issues/2).

The photos below show his **0.5dev2** test of the colour welcome page and palette on a Tandy CM-5 monitor. Photographs by astrobleem, reproduced with [his permission](https://github.com/l00nix/ELKSWeb/issues/2#issuecomment-6982680891).

<img src="docs/screenshots/colour/astrobleem-colour-welcome.png" alt="Astrobleem’s photograph of ELKSWeb 0.5dev2 showing the colour welcome page on a Tandy CM-5 monitor" width="800">

<img src="docs/screenshots/colour/astrobleem-colour-demo.png" alt="Astrobleem’s photograph of ELKSWeb 0.5dev2 showing all sixteen colours and keyboard help" width="400">

Tandy/PCjr colour mode needs the matching [Tandy kernel](https://github.com/astrobleem/elks/blob/tandy-video-v0.9.2/Documentation/tandy-video.txt) with `tandyvideo=1`, or the matched [PCjr kernel and bootloader](https://github.com/astrobleem/elks/blob/pcjr-video-v0.9.2/Documentation/pcjr-video.txt). The browser package does not install these system components. In 0.5, direct CGA and EGA output was monochrome. The later [PPC EGA WebNX test](#amstrad-ppc-512--ati-ega-wonder-800--webnx) shows colour through Nano-X. VGA colour uses standard mode 12h video memory and needs no Tandy/PCjr reservation. The contribution has host and emulator checks, including an 8088 instruction audit and 86Box runtime evidence. Exact-candidate validation is recorded in the packaged VALIDATION.json; physical VGA and HP/PPC candidate qualification remain open.

0.5 also retains the dev2 speed improvements: controlled PPC measurements reduced first-frame startup from **6.21 to 4.97 seconds**, and earlier GIF/text changes reduced complete welcome loading from **60.44 to 46.59 seconds**. These use instrumented candidates and fixed content, rather than final-release live Internet timings; see [methods and results](docs/PERFORMANCE-0.5.md).

## Limitations

- HTTP only; no native TLS, CSS or JavaScript. `HTTP_PROXY` is supported, but HTTPS conversion requires an external service and is not provided here.
- Graphics adapter detection is conservative: unsupported or unrecognized modes are rejected. EGA image aspect correction is approximate, and displayed images retain a 200-row limit in every mode.
- Large or complex pages can exceed fixed layout limits. HTML source is capped at 120 KB; layout at 24 KB of text, 1,024 runs and 256 links.
- Some accented characters are transliterated rather than rendered faithfully.
- Form fields retain at most 79 UTF-8 bytes; textarea editing is single-line. HTML `maxlength` and `size` semantics are not fully implemented. Form support does not imply modern HTML standards compliance.
- No claim of complete MicroWeb parity or physical 8088 certification. Further beta testing and feature enhancements are ongoing.

## Future enhancements

- **Faster page loading and rendering**, with measured reductions in CPU, disk and memory use.
- **Broader compatibility testing**, including additional ELKS systems, physical 8088 machines and display adapters, and investigation of the remaining 86Box cold-boot exit anomaly.
- **HTML and input improvements**, including form controls, accented text and clearer handling of document limits.

These are directions, not promised features or dates. JPEG decoding remains outside the planned scope; ELKSWeb displays GIF pixels and uses JPEG/PNG dimensions for placeholders.

## Keyboard shortcuts

| Key | Action |
| --- | --- |
| F6 / Ctrl-L | Edit address |
| Tab / Shift-Tab | Select link or control |
| Enter | Activate selection |
| Arrows / Page Up / Page Down | Scroll |
| Home / End | Start / end of document |
| Backspace | Back |
| F5 | Reload |
| F2 | Invert monochrome output; dark theme on the colour display |
| F3 | Show/hide browser bars |
| Escape | Exit; cancel a network load when input is polled |

WebNX starts in a resizable window. The Nano-X window manager provides the title bar and close button. Ctrl+W toggles fullscreen, and Alt+Enter also works when the keyboard driver delivers it. Shift+Tab selects the previous link or control. The direct ELKSWeb browser also accepts Ctrl+W for that. Ctrl+B and Ctrl+F still go Back and Forward.

These navigation shortcuts apply to normal page browsing. In an address or text field, Left/Right, Home/End and Backspace edit the field; select/radio controls use arrows to change choices. Escape first dismisses address editing, an open select list or a download prompt.

## Command-line options

The **0.7.5dev12 nightlies** accept the following options.

```text
web [-video auto|cga|ega|ega-mono|vga|vga-mono|tandy|pcjr] [-invert] [-noimages] [URL or file]
webnx [-video nanox|pc98] [-invert] [-noimages] [URL or file]
```

Without `-video`, `web` lists the modes detected on the console. Choose `1` for CGA, `2` for EGA colour, `3` for VGA colour, `5` for VGA monochrome or `6` for EGA monochrome. Press Enter to confirm or Q then Enter to quit. Enter alone selects CGA unless the kernel has reserved Tandy or PCjr video memory.

`web -video auto` skips the menu and checks for VGA, EGA, Tandy/PCjr and CGA in that order. It selects the first supported mode. You can also request a mode explicitly. The browser rejects unsupported modes before switching to graphics.

When the kernel confirms a Tandy or PCjr video reservation the selector also lists `4`, the 320×200 16-colour mode, and Enter alone selects it. `-video tandy` and `-video pcjr` are the same mode. The console welcome page links to `/lib/web/color.htm` for colour demonstrations. Colour images are stored at four bits per pixel, reduced while decoding to fit 616 pixels on EGA or VGA or 304 pixels on Tandy/PCjr, with a 200-row storage limit. Decoded pixel buffers are capped at 80 KB per page; transparency masks, compressed input and decoder working memory are additional. Images are retried at lower resolutions when memory is short, but can still become placeholders if all attempts fail.

Keyboard notes for these machines: the PCjr kernel reads keys through the BIOS, so ELKSWeb uses translated keys there automatically. On a Tandy the original 90-key keyboard's arrow and Home scan codes are accepted as well as the XT ones; set `ELKSWEB_KEYBOARD=xt` to disable that, or `ELKSWEB_KEYBOARD=tandy` to force it.

This colour mode is experimental. The supplied implementation was exercised in 86Box Tandy 1000 HX and DOSBox-X PCjr emulation. Astrobleem subsequently reported a working 0.5dev2 test and supplied the photos above; this is not a complete qualification of every Tandy/PCjr configuration. The additional Tandy 90-key mappings have not been verified against hardware or a reference. PMR mouse support is not implemented; reported mouse checks used an emulated Microsoft serial mouse. PCjr memory pressure can reduce image quality or leave placeholders. Emulator results do not certify the Tandy EX or a particular physical network adapter configuration.

`--version` prints the version without entering graphics. `-noimages` disables image loading. It does not establish a performance target. EMS and XMS options are not implemented.

## How to install a release

Download the [0.7 runtime package](https://github.com/l00nix/ELKSWeb/releases/tag/v0.7) on a modern computer, verify its checksum, and transfer it to an existing ELKS installation. Copy the archive’s `bin/` and `lib/` contents to `/bin/` and `/lib/`, preserving executable permissions. Both browsers use `/lib/web/welcome.htm`. The direct executable in 0.7 is named `elksweb`. Keep the included notices and corresponding-source archive available.

```sh
chmod 755 /bin/elksweb
elksweb --version
elksweb
```

The version reports **0.7**. Choose a detected display mode to open the local welcome page. Configure native ELKS networking and run `net start` before using HTTP. Enter a hostname such as `68knews.8088retro.com` in the address field or an explicit URL.

See the [0.7 installation notes](docs/RELEASE-0.7.md#install) and [migration guide](docs/NANOX-EXPERIMENT.md#install-and-migrate) for file paths and upgrades; [INSTALL.md](docs/INSTALL.md) retains checksum and mouse guidance. The runtime is a standalone application package, not an ELKS disk image. [BUILDING.md](docs/BUILDING.md) describes both source-build workflows.

### Optional Nano-X browser

The 0.7 package includes both **ELKSWeb 0.7** and **WebNX 0.7**.
Choose the direct `elksweb` executable or `webnx`, which uses a compatible
Nano-X server for the hardware, including PC-98 or IBM-compatible servers.
Both open `/lib/web/welcome.htm`, with common instructions and both logos.

For a fresh install with `REPO=http://ept.8088retro.com` in `/etc/ept.cfg` (no `/local` suffix):

```sh
ept install elksweb
webnx
```

**When returning to the combined stable package**, remove any separate `webnx`, `webdata` or `elksnx` packages first. See the [migration guide](docs/NANOX-EXPERIMENT.md#install-and-migrate).
The Nano-X client uses `GrOpen` and `GrClose`; its library can start an installed
server, and the server controls shutdown and console restoration. The server
is not included. [PC-9801RX startup, browsing and closing passed a reported
0.6.4dev hardware test](#nec-pc-9801rx--webnx-064dev) under the conditions above;
broader console testing continues. Takahiro confirmed the first-load image fix in 0.6.1dev.

## Low-memory systems

For network-only startup, use `net start -d` in ELKS. Open the low-memory guide from either welcome page. See the [opt-in profile and measurements](docs/LOW-MEMORY.md); these are system configuration improvements, not a smaller browser engine.

On memory-constrained systems, ELKSWeb may fail to start or display GIF images. Available memory depends on the ELKS configuration and running services; a GIF can fail even when its compressed file is small.

From the machine's local graphics console, prefix your normal launch command with `exec` to replace the waiting shell and free its memory. For a standard installation:

```sh
exec web
```

Keep any display options and mouse or keyboard environment settings you normally use. If you have a custom launcher, use `exec /root/startweb` instead. After exiting from a normal login session, log in again.

This workaround allowed ELKSWeb 0.3 to render the welcome page and its GIF, then return cleanly to login, in an offline reduced-memory Amstrad PPC 512 hardware test. Subsequent 512 KB tests with `ktcp` alone could not start either 0.3 or 0.35dev. Use 640 KB or more as the practical starting point for testing; free memory still depends on the kernel and running services. `-noimages` can also disable image loading, but does not guarantee that the browser will fit. See [issue #1](https://github.com/l00nix/ELKSWeb/issues/1) for measurements and planned improvements.

## Test sites and related projects

- [68k news mirror](http://68knews.8088retro.com/) — linked from the welcome page; historical screenshots also used the original 68k.news site; [ActionRetro/68k-news source](https://github.com/ActionRetro/68k-news).
- [FrogFind](http://frogfind.com/) — current live QA uses the supplied [HTTP mirror](http://frogfind.8088retro.com/). The original hostname failed in the historical Windows run. Repeatable file and HTTP examples are under [tests/fixtures/frogfind](tests/fixtures/frogfind/README.txt); these are labelled fixed fixtures, not live search. [Source](https://github.com/ActionRetro/FrogFind).
- [HTTPedia](http://httpedia.com/) — additional testing target; external availability may vary.
- [MicroWeb](https://github.com/jhhoward/MicroWeb) — inspiration and independent comparison reference.
- [ELKS](https://github.com/ghaerr/elks) — operating system, toolchain and networking.

These projects are credited for their respective work; no endorsement or affiliation is implied.

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md) and the [beta testing checklist](docs/BETA-TESTING.md). See the [0.7 release notes](docs/RELEASE-0.7.md) and [development integration record](docs/DEVELOPMENT-0.5.md). Historical checks remain in STATUS; broader compatibility and performance feedback are welcome. Testers and feedback are welcome.

## License and attribution

Original browser code is GPL-2.0-or-later; see [COPYING](COPYING). Independently sourced font data retains its [X.Org public-domain notice](font/COPYING) and [provenance](font/provenance.json). No MicroWeb source, font, image assets or executable is embedded in ELKSWeb. The separately attributed FrogFind test fixture retains its GPL-3.0 license and provenance under [tests/fixtures/frogfind](tests/fixtures/frogfind/README.txt). Website content visible in screenshots belongs to its respective providers. Astrobleem’s photographs are reproduced with permission; see [photo provenance](docs/screenshots/colour/README.md).

## Installed manuals

For split nightlies, use `man web` or `man webnx`. On smaller images, read the matching file in `/lib/man1` with `more`. Stable 0.7 uses `elksweb` and `man elksweb`. The in-browser HTML help is still available with Ctrl-G.
