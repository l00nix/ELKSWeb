# ELKSWeb and WebNX 0.7.5dev9

[Install or migrate](../README.md#separate-nightly-packages) using the 8088retro nightly catalogue. Stable users can continue with the combined package. The separate packages are built together from the same engine revision. Each has a single logo on its start page and its own Ctrl-G help, memory guide and manual.

| Package | Executable | Files | File bytes |
| --- | --- | ---: | ---: |
| Previous combined dev8 | web and webnx | 11 | 230,770 |
| elksweb | web | 9 | 120,682 |
| webnx | webnx | 6 | 113,928 |

File sizes exclude filesystem overhead. Installing both uses 234,610 bytes. Common help text is maintained once and its links are resolved at build time. The two packages have no overlapping paths. They can be removed independently. Desktop users still need a compatible Nano-X server. Neither install changes device settings or starts any services.

## Testing on the PPC

1. Close the browsers and preserve any custom files. Check the active mirror and both dev9 entries with `ept list -n`. The earlier combined nightly loses its bundled WebNX when it updates.
2. For the pair, run `ept install -n elksweb webnx`. Check `web --version`, `webnx --version`, `man web` and `man webnx`.
3. From the graphics console, launch `web -video cga` with your usual mouse and inversion settings. Look for the ELKSWeb logo. Use Ctrl-G, then Ctrl-B to return. Try a local file, an HTTP page with a GIF and Escape.
4. In a working Nano-X session run `webnx`. Check the WebNX logo, Ctrl-G, Ctrl-B and Ctrl-W twice. Close the window and check the desktop still responds.
5. Check existing launch scripts for the old command name or an explicit shared welcome filename. Running the new command without a URL selects the correct local page.

A clean install and an upgrade from stable or dev8 were tested in ELKS/QEMU with EPT 2.6. Checks included checksums, both manuals, independent removals, default CGA pages, keyboard help and WebNX fullscreen. Both native builds passed their 8086 instruction audits. Physical performance, display and input tests for this split remain open. Loading one logo reduces work, but no startup speedup has been measured.

## Packaging both clients

Use a prepared ELKS toolchain with medium-model support and the matching Microwindows client source. Set `ELKSWEB_ELKS` and `MWDIR` as described in [the build notes](BUILDING.md). Start with fresh output directories.

```sh
sh toolchain/build-external.sh
sh toolchain/stage-web-data.sh build/direct-root web
sh toolchain/stage-web-data.sh build/nx-root webnx
mkdir -p build/direct-root/bin build/nx-root/bin
cp build/elksweb build/direct-root/bin/web
cp build/nanox/webnx build/nx-root/bin/webnx
```

Publish the first root as `elksweb` and the second as `webnx` with a common version. The no-selector staging mode produces both sets for image builders. For stable promotion, coordinate the split with upstream EPT and ELKS image layouts. Old stable and new nightly packages both cover /bin/webnx, so the upstream recipes need explicit ownership rules during the transition.
