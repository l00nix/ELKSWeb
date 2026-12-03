/* ELKS protected-mode hardware VGA handoff. SPDX-License-Identifier: GPL-2.0-or-later */
#include "elks_hwvga.h"
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <linuxmt/mem.h>
#include <arch/segment.h>

int ew_video_kernel_mode(void)
{
    unsigned ds, flags;
    int fd = open("/dev/kmem", O_RDONLY);
    if (fd >= 0) {
        int rc = ioctl(fd, MEM_GETDS, &ds);
        close(fd);
        if (rc >= 0) return ds == SEL_KDATA ? EW_KERNEL_PROTECTED : EW_KERNEL_REAL;
    }

    /* Same FLAGS test as ELKS VGA, but don't issue SMSW: the linked XT
     * executable must remain strictly 8086-compatible. BIOS is safe only
     * when bits 12-15 stick high (8086/8088 or 80186/80188). */
    __asm__ volatile (
        "pushf\n\tpushf\n\tpop %%ax\n\tand $0x0fff, %%ax\n\t"
        "push %%ax\n\tpopf\n\tpushf\n\tpop %0\n\tpopf"
        : "=r" (flags) : : "ax", "cc");
    return (flags & 0xf000) == 0xf000 ? EW_KERNEL_REAL : EW_KERNEL_UNKNOWN;
}

#if defined(EW_ELKS_HWVGA) && defined(SEL_ROMFONT)
/* Use the same register tables and font loader as stock paint. The public
 * restore helper can issue SMSW/INT 10h; keep it private and unused here. */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wold-style-declaration"
#define vga_hwterm static __attribute__((unused)) vga_hwterm
#include "vga-hwinit.c"
#undef vga_hwterm
#pragma GCC diagnostic pop

static unsigned char __far *pm_font;

int ew_hwvga_probe(void)
{
    unsigned char __far *bda = _MK_FP(SEL_BIOSDATA, 0);
    unsigned long font = *(unsigned long __far *)_MK_FP(SEL_BIOSDATA, 0xf0);
    unsigned char index;
    int present;

    /* A mode-3, 80x25, 16-row-glyph color console is exactly the state
     * the stock text-mode table below can restore. The PM kernel puts
     * the boot ROM font selector in the BIOS data area before entry. */
    if ((font >> 16) != SEL_ROMFONT || (unsigned)font > 0xf000 ||
        bda[0x49] != 3 || bda[0x4a] != 80 || bda[0x4b] != 0 ||
        bda[0x84] != 24 || bda[0x85] != 16 || bda[0x86] != 0)
        return 0;

    /* A VGA DAC echoes its write index; this does not write color data. */
    index = inb(DACREG);
    outb(0x5a, DACREG);
    present = inb(DACREG) == 0x5a;
    outb(index, DACREG);
    if (present) pm_font = (unsigned char __far *)font;
    return present;
}

void ew_hwvga_init(void) { vga_hwinit(); }

void ew_hwvga_restore(void)
{
    vga_load_font(pm_font, rom_char_height);
    writeregs(mode_text);
    vga_restore_palette();
    fmemset(_MK_FP(SEL_VIDEO, 0), 0, 80*25*2);
}
#else
/* Builds against old ELKS trees still support the real-mode BIOS backend. */
int ew_hwvga_probe(void) { return 0; }
void ew_hwvga_init(void) {}
void ew_hwvga_restore(void) {}
#endif
