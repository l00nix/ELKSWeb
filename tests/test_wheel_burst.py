"""Playback tests for the input loop and drawing of real browser pages."""
import ctypes as C
import unittest
import test_repaint_regions as repaint


class WheelBurst(unittest.TestCase):
    defines = ['-DELKSWEB_NANOX=1']
    setUpClass = classmethod(repaint.RepaintRegions.setUpClass.__func__)
    tearDownClass = classmethod(repaint.RepaintRegions.tearDownClass.__func__)
    setUp = repaint.RepaintRegions.setUp
    tearDown = repaint.RepaintRegions.tearDown
    prepare = repaint.RepaintRegions.prepare
    reset = repaint.RepaintRegions.reset
    count = repaint.RepaintRegions.count

    def wheel(self, codes):
        self.lib.qa_wheel_input.argtypes = [C.c_char_p, C.c_int]
        return self.lib.qa_wheel_input(codes, len(codes))

    def test_burst_paints_one_page_and_keeps_all_detents(self):
        self.prepare(480, b'<p>Scrolling test</p>' * 100)
        self.assertEqual(self.wheel(b'D_D-D_'), 6)
        self.assertEqual(self.lib.qa_scroll_position(), 252)
        # At x=500 the fixture is blank except for the single page fill.
        self.assertEqual(self.count(500, 40, 501, 400), 360)
        self.assertEqual(self.lib.qa_repaint_full_equivalence(), 0)
        self.reset()
        self.assertEqual(self.wheel(b'U_UU_'), 5)
        self.assertEqual(self.lib.qa_scroll_position(), 0)
        self.assertEqual(self.lib.qa_repaint_full_equivalence(), 0)

    def test_input_boundary_preserves_keyboard_and_scroll_limits(self):
        self.prepare(480, b'<p>Scrolling test</p>' * 100)
        self.assertEqual(self.wheel(b'D_KD'), 3)
        self.assertEqual(self.lib.qa_scroll_position(), 70)
        self.assertEqual(self.wheel(b'UUU'), 3)
        self.assertEqual(self.lib.qa_scroll_position(), 0)
        self.reset()
        self.assertEqual(self.wheel(b'UU'), 2)
        self.assertEqual(self.count(500, 40, 501, 400), 0)


if __name__ == '__main__':
    unittest.main()
