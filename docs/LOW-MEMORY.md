# Low-memory browsing

0.7.5dev provides a networking-only helper and offline guidance. It does not shrink the browser engine or change the kernel automatically. Start with 640 KB or more for testing; there is no new 512 KB online-browsing qualification.

## Networking without FTP/Telnet

From the local shell with networking stopped:

```sh
webnet
# Or explicitly select the PPC's Ethernet device:
webnet ne0
```

`webnet` reads the existing `/etc/net.cfg`, then replaces its shell with `ktcp -b`. It preserves the configured link, MTU and addresses. With no static IP, ktcp uses DHCP. For SLIP/CSLIP it uses the configured baud and serial device; these may be supplied as the second and third arguments, as with `net start`. It does not start FTP/Telnet, stop existing services, invoke custom network hooks, or change configuration files. An existing ktcp instance causes ktcp to reject startup. Set up the network before launching the browser. If custom hooks are required, use the normal ELKS networking workflow instead.

For browsing, keep the existing machine-specific display, keyboard and mouse settings, and use `exec elksweb` or `exec webnx` from the local console to avoid a waiting shell. WebNX still needs a compatible configured Nano-X server. This helper does not install or supervise one, and does not change other clients in an existing desktop.

## Opt-in PPC configuration

The measured platform was an Amstrad PPC 512 with PicoMEM 2 providing 640 KB conventional RAM, ATI EGA Wonder 800, MCE2HDMI and real-mode ELKS 0.9.2. Colour WebNX used the existing EGA-capable Nano-X server with `MODE=EGA`. FTP/Telnet were stopped during browsing; `ktcp` remained active.

The tested profile was:

```text
task=12 buf=8 cache=4 file=48 inode=64 heap=32000
```

These are settings to merge into an existing `/bootopts`, **not a replacement boot file**. Back up the original first. Preserve the required leading `##`, all hardware/network options, and the maximum 1023-byte file size. Replace existing settings to avoid duplicates. Reboot to apply, and retain a local recovery path. No installer applies this profile.

Compared with the prior `buf=16` configuration and default kernel limits, the profile freed about 22 KiB in the measured setup. Fewer task/file/inode slots and smaller disk caches can affect other applications and performance. The profile is not qualified for HP 200LX, PC-98 or general multiuser use.

## Physical evidence preceding 0.7.5dev

These measurements used **0.7-based binaries**, not the 0.7.5dev candidate. Candidate checks are recorded separately in its packaged `VALIDATION.json`.

| Check | Previous settings | Tuned settings |
|---|---:|---:|
| Free memory before/after benchmark | 349 KiB | 371 KiB |
| Free memory with FrogFind loaded | 66 KiB | 88 KiB |
| FrogFind, main entry to loaded (one run) | 130.28 s | 126.36 s |
| 600×180 colour GIF | Reduced image, 31,888-byte allocation | Full image, 54,000-byte buffer |

The FrogFind captures were pixel-identical. The tuned larger-image capture matched the previous full-resolution EMS experiment, but used ordinary RAM without the helper. Its 176.55-second timing is not a like-for-like speed comparison with the reduced-image baseline. Single samples do not establish a speed improvement. Both benchmark runs returned to their starting free-memory levels.

A separate check of the unchanged installed 0.7 WebNX rendered online FrogFind with 92 KiB free. The timed capture harness then closed it, and memory returned to the starting level. This was not an interactive keyboard/mouse stress test. Original boot settings and all eight preserved configuration/binary hashes were restored and verified after testing.

## UMB and EMS status

Two PicoMEM PSRAM regions passed restore-after-test memory probes, but the subsequent UMB-enabled boot failed the system-health check: PID 1 became a zombie. The kernel recorded a 15,680-byte allocation for a 16,384-byte aligned disk-buffer request. An extracted-function host reproducer matches the 704-byte shortfall in `seg_free_get()`: `size00` can belong to the last scanned block while `incr` belongs to the selected block. Splitting with `size0 + incr` fixes that reproducer. A patched kernel has not been validated on hardware; the cause of the init failure remains to be confirmed by that test.

**UMB remains disabled.** No addresses are supplied as an installable profile. PicoMEM ROM, shared RAM, EMS and video/option-ROM regions must not be treated as free memory. The separate EMS helper experiment is not included in 0.7.5dev. `hma=kernel` does not provide usable XMS/HMA on this 8086-class PPC.
