// SPDX-License-Identifier: GPL-2.0-or-later
// Optional host asset build with pngjs 7 and omggif 1. The GIFs ship
// ready to use, so building or running ELKSWeb needs neither package.
const fs = require('fs');
const path = require('path');
const {PNG} = require('pngjs');
const {GifWriter} = require('omggif');
const root = path.resolve(__dirname, '..');
const png = PNG.sync.read(fs.readFileSync(
    path.join(root, 'artwork/elksweb-wordmark-yellow-globe.png')));
const width = 160, height = 54;
const pixels = Buffer.alloc(width * height);

// Integrate source alpha over each output pixel before snapping to RGBI.
// Classify the original inks separately so gold never maps to pink.
for (let y = 0; y < height; ++y) {
    const y0 = Math.round(y * png.height / height);
    const y1 = Math.round((y + 1) * png.height / height);
    for (let x = 0; x < width; ++x) {
        const x0 = Math.round(x * png.width / width);
        const x1 = Math.round((x + 1) * png.width / width);
        let blue = 0, gold = 0;
        for (let row = y0; row < y1; ++row) {
            for (let col = x0; col < x1; ++col) {
                const i = 4 * (row * png.width + col);
                if (png.data[i + 2] > png.data[i]) blue += png.data[i + 3];
                else gold += png.data[i + 3];
            }
        }
        const coverage = (blue + gold) / (255 * (x1 - x0) * (y1 - y0));
        if (coverage < 0.60) continue;
        pixels[y * width + x] = blue > gold ? 1 : 2;
    }
}
// A single transparent wordmark for every console adapter.
const bytes = Buffer.alloc(16384);
const writer = new GifWriter(bytes, width, height,
    {palette: [0xffffff, 0x0000aa, 0, 0xaa5500]});
writer.addFrame(0, 0, width, height, pixels, {transparent: 0});
fs.writeFileSync(path.join(root, 'share', 'elksweb.gif'),
                 bytes.subarray(0, writer.end()));
