"""Exercise the real standalone GIF decoder, including palette and disposal scope."""
import ctypes as C
from pathlib import Path
import struct
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
GLOBAL = bytes((170, 0, 0, 0, 0, 170, 0, 170, 0, 0, 0, 0))
LOCAL = bytes((0, 170, 0, 170, 0, 0, 170, 170, 0, 0, 0, 0))
LOOP = b"\x21\xff\x0bNETSCAPE2.0\x03\x01"


class Gif(C.Structure):
    _fields_ = [("width", C.c_uint), ("height", C.c_uint), ("stride", C.c_uint),
                ("pixels", C.POINTER(C.c_ubyte)), ("opacity", C.POINTER(C.c_ubyte)),
                ("depth", C.c_ubyte)]

    def sample(self, x, y):
        p = self.pixels[self.stride * y + (x >> 1)]
        opaque = self.opacity[((self.width + 7) >> 3) * y + (x >> 3)] & (128 >> (x & 7))
        return ((p >> 4) if x % 2 == 0 else (p & 15)) if opaque else None

    def raster(self):
        return tuple(self.sample(x, y) for y in range(self.height) for x in range(self.width))


class Rect(C.Structure):
    _fields_ = [(name, C.c_uint) for name in ("x", "y", "w", "h")]

    def coords(self):
        return self.x, self.y, self.w, self.h


def header(w, h, palette=GLOBAL, background=0):
    return b"GIF89a" + struct.pack("<HHBBB", w, h, 0x81, background, 0) + palette


def frame(x, y, w, h, pixels, *, disposal=1, delay=0, transparent=None, local=None,
          interlace=False):
    assert len(pixels) == w * h
    control = b"\x21\xf9\x04" + struct.pack("<BHB", disposal * 4 + (transparent is not None),
                                            delay, transparent or 0) + b"\0"
    flags = (0x81 if local else 0) | (0x40 if interlace else 0)
    descriptor = b"," + struct.pack("<HHHHB", x, y, w, h, flags) + (local or b"")
    if interlace:
        pixels = [pixels[j * w + i] for start, step in [(0, 8), (4, 8), (2, 4), (1, 2)]
                  for j in range(start, h, step) for i in range(w)]
    # Clearing before each literal keeps all codes three bits long.
    codes = [code for pix in pixels for code in (4, pix)] + [5]
    packed = sum(code << (i * 3) for i, code in enumerate(codes))
    payload = packed.to_bytes((len(codes) * 3 + 7) // 8, "little")
    subblocks = [payload[i:i + 255] for i in range(0, len(payload), 255)]
    return control + descriptor + b"\x02" + b"".join(bytes([len(b)]) + b for b in subblocks) + b"\0"


class AnimationTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temp = tempfile.TemporaryDirectory()
        lib = Path(cls.temp.name) / "gifanim.so"
        subprocess.run(["cc", "-std=c99", "-Wall", "-Wextra", "-Werror", "-shared", "-fPIC",
                        "-DEW_TEST_GIF_ANIMATION", str(ROOT / "image/gif.c"), "-o", str(lib)], check=True)
        cls.lib = C.CDLL(str(lib))
        cls.lib.ew_gif_anim_open.argtypes = [C.c_void_p, C.c_uint, C.POINTER(Gif), C.POINTER(C.c_uint)]
        cls.lib.ew_gif_anim_open.restype = C.c_void_p
        cls.lib.ew_gif_anim_step.argtypes = [C.c_void_p, C.POINTER(Gif), C.POINTER(Rect),
                                           C.POINTER(C.c_uint)]
        cls.lib.ew_gif_anim_close.argtypes = [C.c_void_p]
        cls.lib.ew_gif_free.argtypes = [C.POINTER(Gif)]

    @classmethod
    def tearDownClass(cls):
        cls.temp.cleanup()

    def open(self, data, plays=True):
        self.data = C.create_string_buffer(data)
        self.gif = Gif()
        self.delay = C.c_uint()
        self.anim = self.lib.ew_gif_anim_open(self.data, len(data), C.byref(self.gif), C.byref(self.delay))
        self.assertEqual(bool(self.anim), plays)
        if plays:
            self.addCleanup(self.lib.ew_gif_free, C.byref(self.gif))
            self.addCleanup(self.lib.ew_gif_anim_close, self.anim)
        else:
            self.assertFalse(self.gif.pixels)
            self.assertFalse(self.gif.opacity)

    def step(self, expected=1):
        dirty = Rect()
        self.assertEqual(self.lib.ew_gif_anim_step(self.anim, C.byref(self.gif),
                         C.byref(dirty), C.byref(self.delay)), expected)
        return dirty.coords()

    def test_frogfind_tiny_patch_and_infinite_loop(self):
        self.open((ROOT / "tests/fixtures/frogfind/frog.gif").read_bytes())
        self.assertEqual((self.gif.width, self.gif.height, self.gif.depth), (174, 80, 4))
        first = self.gif.raster()
        self.assertEqual(self.delay.value, 4800)
        self.assertEqual(self.step(), (118, 13, 12, 6))
        changed = [divmod(i, 174) for i, colors in enumerate(zip(first, self.gif.raster()))
                   if colors[0] != colors[1]]
        self.assertTrue(changed)
        self.assertTrue(all(118 <= x < 130 and 13 <= y < 19 for y, x in changed))
        self.assertEqual(self.delay.value, 160)
        for _ in range(3):
            self.assertEqual(self.step(), (118, 13, 12, 6))
            self.assertEqual(self.gif.raster(), first)
            self.assertEqual(self.step(), (118, 13, 12, 6))

    def test_local_then_global_disjoint_disposal3_and_disposal2(self):
        # The first image's global red is distinct from the overlay's local
        # green at index zero, and global blue != local red at index one.
        data = header(12, 4) + frame(0, 0, 12, 4, [0] * 48)
        data += frame(1, 1, 3, 1, [0, 1, 0], transparent=1, local=LOCAL, disposal=3)
        data += frame(8, 1, 2, 1, [1, 2], disposal=2)
        data += frame(3, 2, 2, 1, [1, 2])
        self.open(data + b";")
        self.assertEqual(self.gif.sample(1, 1), 4)
        self.assertEqual(self.step(), (1, 1, 3, 1))
        self.assertEqual([self.gif.sample(i, 1) for i in range(1, 4)], [2, 4, 2])
        self.assertEqual(self.step(), (1, 1, 9, 1))
        self.assertEqual([self.gif.sample(i, 1) for i in (1, 2, 3, 8, 9)], [4, 4, 4, 1, 2])
        self.assertEqual(self.step(), (3, 1, 7, 2))
        self.assertEqual([self.gif.sample(i, 1) for i in (8, 9)], [4, 4])
        self.step(0)
        self.step(0)

    def test_finite_repeat_reset_and_alpha_disposal(self):
        data = header(7, 3) + LOOP + b"\x01\x00\0"
        data += frame(0, 0, 2, 1, [0, 3], transparent=3)
        data += frame(2, 0, 3, 1, [2, 3, 2], transparent=3, disposal=2)
        data += frame(5, 2, 2, 1, [1, 1], delay=65535)
        self.open(data+b";")
        for cycle in range(2):
            self.assertEqual([self.gif.sample(x, 0) for x in range(7)],
                             [4, None, None, None, None, None, None])
            self.step()
            self.assertEqual([self.gif.sample(x, 0) for x in range(2, 5)], [2, None, 2])
            self.assertEqual(self.step(), (2, 0, 5, 3))
            self.assertTrue(all(self.gif.sample(x, 0) is None for x in range(2, 5)))
            self.assertEqual(self.delay.value, 60000)
            self.step(1 if cycle == 0 else 0)

    def test_interlaced_odd_patch_and_restore_to_transparency(self):
        data = header(10, 8) + frame(0, 0, 1, 1, [3], transparent=3)
        data += frame(3, 1, 3, 7, [j % 3 for j in range(7) for _ in range(3)],
                      disposal=3, interlace=True)
        data += frame(0, 0, 1, 1, [2])
        self.open(data+b";")
        self.assertTrue(all(p is None for p in self.gif.raster()))
        self.step()
        self.assertEqual([self.gif.sample(4, y) for y in range(1, 8)], [4, 1, 2, 4, 1, 2, 4])
        self.assertEqual(self.step(), (0, 0, 6, 8))
        self.assertEqual(self.gif.sample(0, 0), 2)
        self.assertTrue(all(v is None for v in self.gif.raster()[1:]))

    def test_uncached_wrap_recovers_first_local_frame_and_global_background(self):
        data = header(176, 112) + LOOP + b"\0\0\0"
        data += frame(0, 0, 1, 1, [0], local=LOCAL)
        data += frame(0, 0, 1, 1, [1])
        data += frame(175, 111, 1, 1, [1])
        self.open(data+b";")
        self.assertEqual(self.gif.sample(0, 0), 2)
        self.assertEqual(self.gif.sample(175, 111), 4)
        self.step()
        self.assertEqual(self.gif.sample(0, 0), 1)
        self.step()
        self.assertEqual(self.gif.sample(175, 111), 1)
        self.assertEqual(self.step(), (0, 0, 176, 112))
        self.assertEqual(self.gif.sample(0, 0), 2)
        self.assertEqual(self.gif.sample(175, 111), 4)

    def test_loop_with_frame_zero_disposal3_restores_pristine_background_again(self):
        data = header(5, 5) + LOOP + b"\0\0\0"
        data += frame(0, 0, 2, 1, [2, 2], disposal=3)
        data += frame(4, 4, 1, 1, [1], disposal=3)
        self.open(data+b";")
        for _ in range(3):
            self.assertEqual(self.gif.sample(0, 0), 2)
            self.assertEqual(self.gif.sample(4, 4), 4)
            self.assertEqual(self.step(), (0, 0, 5, 5))
            self.assertEqual(self.gif.sample(0, 0), 4)
            self.assertEqual(self.gif.sample(4, 4), 1)
            self.step()

    def test_bad_lzw_does_not_apply_prior_disposal(self):
        first = header(8, 4) + frame(0, 0, 1, 1, [2], disposal=2)
        invalid = bytearray(frame(3, 1, 1, 1, [0]))
        invalid[-3] = 0xff
        self.open(first + invalid + b";")
        baseline = self.gif.raster()
        self.step(-1)
        self.assertEqual(self.gif.raster(), baseline)

    def test_structural_errors_and_budgets_use_still_fallback(self):
        small = frame(0, 0, 1, 1, [0])
        for blob in [
            header(176, 112) + small + b";",
            header(177, 112) + small * 2 + b";",
            header(176, 113) + small * 2 + b";",
            header(1, 1) + small * 25 + b";",
            header(1, 1) + small * 2,
            header(1, 1) + small * 2 + b";" + b"\0" * 32768,
            header(1, 1) + small + frame(1, 0, 1, 1, [0]) + b";",
            header(1, 1) + small + frame(0, 0, 1, 1, [0], disposal=7) + b";",
        ]:
            self.open(blob, plays=False)


if __name__ == "__main__":
    unittest.main()
