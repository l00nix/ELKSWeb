#!/usr/bin/env python3
"""Generate benchmark-only sources with a synchronous paint timing barrier."""
import argparse
from pathlib import Path

def replace_once(source, before, after):
    if source.count(before) != 1:
        raise SystemExit("Review changed paint routine before measuring")
    return source.replace(before, after)

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path, help="ELKSWeb checkout")
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    main = (args.source/"src/main.c").read_text()
    main = replace_once(main, "static void draw(void) {", """#include <sys/time.h>
extern void ew_bench_sync(void);
static unsigned long bench_ms(void) {
  struct timeval v;
  gettimeofday(&v,0);
  return (unsigned long)v.tv_sec*1000UL+v.tv_usec/1000;
}
static void draw(void) {
  unsigned long bench_start=bench_ms();
  unsigned bench_images=0;""")
    call = "        ew_image_draw(r, x, y, paint_top, paint_bottom, ew_color ? f : inverse);"
    main = replace_once(main, call, "        if(r->style!=255)++bench_images;\n"+call)
    end = "  if (mouse_active)\n    ew_cursor_show(mouse_x, mouse_y);\n}\nint ew_net_progress"
    main = replace_once(main, end, """  if (mouse_active)
    ew_cursor_show(mouse_x, mouse_y);
  if(bench_images) {
    ew_bench_sync();
    fprintf(stderr,"@@PAINT %lu images %u\\n",bench_ms()-bench_start,bench_images);
    fflush(stderr);
  }
}
int ew_net_progress""")
    nx = (args.source/"platform/elks_nanox.c").read_text()
    last = nx.rfind("#endif")
    if last < 0 or nx[last+6:].strip():
        raise SystemExit("Review changed Nano-X backend before measuring")
    nx = nx[:last] + "void ew_bench_sync(void) {GR_SCREEN_INFO i;GrGetScreenInfo(&i);}\n" + nx[last:]
    args.output.mkdir(parents=True, exist_ok=True)
    (args.output/"main.c").write_text(main)
    (args.output/"elks_nanox.c").write_text(nx)

if __name__ == "__main__":
    main()
