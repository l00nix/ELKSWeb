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
function save(name, palette, indices) {
    const bytes = Buffer.alloc(16384);
    const writer = new GifWriter(bytes, width, height, {palette});
    writer.addFrame(0, 0, width, height, indices);
    fs.writeFileSync(path.join(root, 'share', name), bytes.subarray(0, writer.end()));
}

save('elksweb.gif', [0xffffff, 0], pixels.map(p => p ? 1 : 0));

// Give the yellow a one-pixel ochre keyline for contrast on white. The
// edge index is distinct from yellow so the outline never spreads.
const nearby = [-width - 1, -width, -width + 1, -1, 1, width - 1, width, width + 1];
for (let y = 1; y < height - 1; ++y) {
    for (let x = 1; x < width - 1; ++x) {
        const i = y * width + x;
        if (!pixels[i] && nearby.some(offset => pixels[i + offset] === 2))
            pixels[i] = 3;
    }
}
save('elkswebc.gif', [0xffffff, 0x0000aa, 0xffff55, 0xaa5500], pixels);
