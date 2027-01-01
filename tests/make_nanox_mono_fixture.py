#!/usr/bin/env python3
"""Generate local dense/transparent and original-logo WebNX paint fixtures."""
import argparse
from shutil import copyfile
from pathlib import Path
from PIL import Image

PALETTE = [
    (0,0,0),(0,0,170),(0,170,0),(0,170,170),
    (170,0,0),(170,0,170),(170,85,0),(170,170,170),
    (85,85,85),(85,85,255),(85,255,85),(85,255,255),
    (255,85,85),(255,85,255),(255,255,85),(255,255,255),
]

def image(path, size, pixel, **options):
    result = Image.new("P", size)
    result.putpalette([c for rgb in PALETTE for c in rgb] + [0]*720)
    result.putdata([pixel(x,y) for y in range(size[1]) for x in range(size[0])])
    result.save(path, optimize=False, **options)

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    parser.add_argument("--source", type=Path, required=True, help="ELKSWeb checkout")
    args = parser.parse_args()
    out = args.directory
    out.mkdir(parents=True, exist_ok=True)
    image(out/"dense.gif", (320,80), lambda x,y: ((x*7)^(y*3))&15)
    image(out/"mask.gif", (176,32),
          lambda x,y: 0 if (x+12*(y//8))%60<12 else 2+x//16+y//8,
          transparency=0)
    (out/"bench.htm").write_bytes(
        b'<html><head><title>Packed image benchmark</title></head><body>'
        b'<h2>Dense color</h2><img src="dense.gif" width="320" height="80">'
        b'<p>Masked color</p><img src="mask.gif" width="176" height="32">'
        b'<p>End of matched test.</p></body></html>')


    logo = out / "logo"
    logo.mkdir(exist_ok=True)
    copyfile(args.source/"share/elksweb.gif", logo/"dense.gif")
    copyfile(args.source/"share/nanox/webnx.gif", logo/"mask.gif")
    (logo/"bench.htm").write_bytes(
        b'<html><head><title>WebNX local logo benchmark</title></head><body>'
        b'<h2>ELKSWeb</h2><img src="dense.gif" width="320" height="107">'
        b'<p>WebNX</p><img src="mask.gif" width="303" height="101">'
        b'<p>End of matched test.</p></body></html>\n')

if __name__ == "__main__":
    main()
