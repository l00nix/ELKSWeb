> For the split nightly packages, see [installation and migration](../README.md#separate-nightly-packages).
>
> For **release 0.7**, use the [release installation instructions](RELEASE-0.7.md#install)
> and [combined-package migration guide](NANOX-EXPERIMENT.md#install-and-migrate).
> Install with `ept install elksweb`. Both browsers and shared `/lib/web/` assets
> are included. The sections below describe historical comparison packages.

# 0.6dev1 comparison installation

0.6dev1 is a separate development candidate. Keep the complete 0.5 installation,
including its executable, pages and launch scripts. On a modern host, extract
the candidate runtime package and copy its `bin` and `lib` directories beneath
`/root/web06` on ELKS. Do not overwrite `/bin/elksweb` or `/lib/elksweb` for this test.
Run from the machine's local graphics console:

```sh
/root/web06/bin/elksweb --version
/root/web06/bin/elksweb -video cga -invert /root/web06/lib/elksweb/welcome.htm
```

On the HP retain `export ELKSWEB_COOKED_KEYS=1` where required. Retain your
working serial-mouse environment settings on either device. VGA testers can use
`-video vga` with `/root/web06/lib/elksweb/color.htm`, or `-video vga-mono` for
comparison. The package does not change networking, serial login or the kernel.
See [candidate notes](RELEASE-0.6dev1.md). The instructions below describe the
existing general-release installation; EPT general remains 0.5.

# Install ELKSWeb 0.5 from a release

No compiler is required. These instructions install the browser on an existing compatible ELKS system; they do not replace its operating system or format a disk. ELKSWeb is a native ELKS executable, not a DOS, Windows, macOS or modern Linux application.

You need a graphics-capable ELKS console, a writable `/tmp`, and CGA, supported EGA or VGA hardware. HTTP browsing also needs working ELKS networking/`ktcp`; the local welcome page works offline. CGA/EGA/VGA remain monochrome. Tandy/PCjr colour mode additionally requires the matching kernel video-memory reservation support. The kernel must enable `CONFIG_EXEC_MMODEL`. See [release requirements and test limits](RELEASE-0.5.md). Keep a copy of your previous installation when upgrading.

## 1. Download on a modern computer

Open [ELKSWeb releases](https://github.com/l00nix/ELKSWeb/releases), select 0.5 and expand **Assets**. GitHub requires HTTPS, so use a modern computer to download, then transfer the files to ELKS. The [0.5 release](https://github.com/l00nix/ELKSWeb/releases/tag/v0.5) and its downloads are public.

| Download | Use |
| --- | --- |
| `ELKSWeb-0.5-runtime.tar.gz` and matching `.sha256` | Recommended first installation: compiled binary, welcome HTML, GIF logo and notices |
| `elksweb` and matching `.sha256` | Standalone compiled binary, useful for an existing installation |
| `ELKSWeb-0.5-source.tar.gz` | Corresponding source, for rebuilding or redistribution; not needed to run the browser |

GitHub's automatically generated **Source code** archives are not the compiled runtime package. Keep the supplied notices; offer the corresponding source alongside redistributed executable copies.

## 2. Verify and extract on the modern computer

Download both the chosen file and its matching `.sha256` into the same directory. In that directory, on Linux:

```sh
sha256sum -c ELKSWeb-0.5-runtime.tar.gz.sha256
tar -xzf ELKSWeb-0.5-runtime.tar.gz
```

On macOS, use `shasum -a 256 -c ELKSWeb-0.5-runtime.tar.gz.sha256` for the checksum, then the same `tar` command. Continue only if verification reports success.

On Windows PowerShell:

```powershell
Get-FileHash .\ELKSWeb-0.5-runtime.tar.gz -Algorithm SHA256
Get-Content .\ELKSWeb-0.5-runtime.tar.gz.sha256
tar -xzf .\ELKSWeb-0.5-runtime.tar.gz
```

Compare the displayed hashes; letter case does not matter. If your Windows installation has no `tar`, use an archive utility that handles `.tar.gz` files. For the standalone binary, substitute `elksweb` and `elksweb.sha256` in the checksum commands; no extraction is needed.

The runtime archive extracts into `ELKSWeb-0.5-runtime/`. You can also verify its individual files on the host by entering that directory and running `sha256sum -c SHA256SUMS` (Linux) or `shasum -a 256 -c SHA256SUMS` (macOS). ELKS itself does not need these host verification tools.

## 3. Transfer to the ELKS filesystem

Use your existing binary-safe serial/file-transfer method, configured network transfer or mounted ELKS disk. Preserve the binary and GIF bytes exactly; do not paste them into a terminal or use a text-mode transfer. Copy the extracted files according to this table:

| File inside `ELKSWeb-0.5-runtime/` | Destination on ELKS |
| --- | --- |
| `bin/elksweb` | `/root/elksweb` |
| `lib/elksweb/welcome.htm` | `/lib/elksweb/welcome.htm` |
| `lib/elksweb/elksweb.gif` | `/lib/elksweb/elksweb.gif` |
| `lib/elksweb/logo-src.txt` | `/lib/elksweb/logo-src.txt` |
| `lib/elksweb/color.htm` | `/lib/elksweb/color.htm` |
| `lib/elksweb/elkswebc.gif` | `/lib/elksweb/elkswebc.gif` |
| `lib/elksweb/chart.gif` | `/lib/elksweb/chart.gif` |

Create `/lib/elksweb` on ELKS and also copy `lib/elksweb/license.txt` there.
It consolidates browser, font and linked ELKS/libc notices. Retain the complete
downloaded package and corresponding-source archive for redistribution.

For a standalone-binary upgrade, transfer the downloaded `elksweb` to `/root/elksweb`; existing welcome files can remain in place. The browser falls back to `/root/welcome.htm` if the new default is absent; use the runtime package for the updated help. A binary-only first installation will not include the default welcome page: use the runtime package for that page, or launch with an explicit local file or HTTP URL.

## 4. Install and start on ELKS

Exit any running ELKSWeb instance. If upgrading, first save the old executable with `cp /bin/elksweb /bin/ew-old`. Then, as root, install the staged file:

```sh
cp /root/elksweb /bin/elksweb
chmod 755 /bin/elksweb
elksweb --version
```

Check that the version reports **0.5**, then run from the machine's graphics console:

```sh
elksweb
```

Choose one of the detected display modes and press Enter. The welcome page at `/lib/elksweb/welcome.htm` should open, with its GIF logo and keyboard help. Only supported modes are offered; a CGA-only machine showing just CGA is expected. Press Escape to exit.

On the tested HP-specific ELKS setups, including the HP 200LX DS with ELKS 4.0, enable translated keyboard input in the same shell before launch:

```sh
export ELKSWEB_COOKED_KEYS=1
elksweb -video cga
```

## Mouse configuration

A Microsoft serial mouse defaults to `/dev/ttyS0` on hardware. Make sure no serial
login service or SLIP session owns that port. For an explicit selection:

```sh
export ELKSWEB_MOUSE=ms
export ELKSWEB_MOUSE_PORT=/dev/ttyS0
elksweb -video cga -invert
```

`MOUSE_TYPE` and `MOUSE_PORT` are also honored; nonempty browser-specific values
take precedence. Use `ELKSWEB_MOUSE=none` for keyboard-only operation. PS/2 uses
`ELKSWEB_MOUSE=ps2` and defaults to `/dev/psaux`. No mouse setting is HP-specific.

### HP 200LX serial mouse

Mouse movement and clicking passed user hardware checks on the HP 200LX DS with
the 0.3-dev1 candidate. The mouse settings are the same as on the PPC 512; keep
the HP keyboard compatibility setting enabled as well.

The standard HP Connectivity Pack cable already has null-modem wiring. For a
serial mouse, add a null-modem adapter to cancel that crossover:

**HP 200LX → HP connectivity cable → null-modem adapter → serial mouse**

A dedicated straight-through HP mouse cable/adapter does not need the extra
null-modem adapter. A connector gender changer alone does not change the wiring.
See the [HP Palmtop Paper's cable explanation](https://www.palmtoppaper.com/PTPHTML/45/45c0000c.htm).

Exit any serial shell from the connected computer and stop any serial login or
SLIP service using `/dev/ttyS0` before disconnecting the computer and attaching
the mouse. Then run these commands from the HP keyboard:

```sh
export ELKSWEB_COOKED_KEYS=1
export ELKSWEB_MOUSE=ms
export ELKSWEB_MOUSE_PORT=/dev/ttyS0
elksweb -video cga
```

Use a Microsoft-protocol serial mouse. Add `-invert` if preferred, or press F2
while browsing. The local `web_mouse` helper used during testing is not included
in the release; the commands above work with the standard runtime installation.

## 5. Try a page

After configuring the ELKS native network stack, run `net start`, then try:

```sh
elksweb http://68k.news/
elksweb http://frogfind.8088retro.com/
```

Use F6 or Ctrl-L to edit the address, Tab and Enter to follow links, Page Up/Page Down to scroll, and Backspace to go back. A local file can be opened with `elksweb /root/example.htm`. Neither offline website fixtures nor the project's `webfrog`/`webnews` launchers are required.

## If something does not work

- **Permission denied:** check that `/bin/elksweb` has executable permissions (`chmod 755 /bin/elksweb`).
- **Cannot execute:** confirm this is a compatible ELKS installation, the binary transfer was byte-preserving, and you downloaded the executable rather than a GitHub HTML page or source archive.
- **Welcome page or logo missing:** check `/lib/elksweb/welcome.htm` and `/lib/elksweb/elksweb.gif`. Those files are in the runtime package, not in the standalone binary.
- **Local pages work but websites do not:** check ELKS networking, DNS and `ktcp`; use an `http://` URL. Native HTTPS is not supported.
- From 0.7.5dev10, `web -video auto` selects a detected adapter. Use `-video ega` for 16 colours or `-video ega-mono` for monochrome. Open `/lib/web/color.htm` to check the palette.
- **Only CGA appears:** the selector only lists detected supported modes. EGA requires a supported colour adapter and at least 128 KB video RAM.
- **Exit does not return normally:** an unresolved cold-boot 86Box exit anomaly is recorded in [8088 validation](8088-VALIDATION.md). The subsequent normal-shell repeat passed, but the original cause is not established. Include your ELKS build, emulator/machine, display mode and startup steps when reporting it.

Page loading can be slow on early hardware. See [release notes](RELEASE-0.5.md) for fixed document limits, unsupported features and the full validation scope.

## Install through EPT

With EPT configured to use `http://ept.8088retro.com`, ELKSWeb 0.5 is in the
general catalogue:

```sh
ept install elksweb
```

The nightly `-n` flag is no longer needed. This installs the executable, both
welcome pages, GIFs and notices; it does not change the kernel or startup scripts.
Keep the HP cooked-key and serial-mouse settings from your working setup.
