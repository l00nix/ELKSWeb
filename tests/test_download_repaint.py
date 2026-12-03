"""Download controls: write scope and full-frame equivalence in both clients."""
import ctypes as C
import os
from pathlib import Path
import tempfile
import time
from unittest.mock import patch
import unittest
import test_repaint_regions as repaint

class DownloadEditing:
    @classmethod
    def setUpClass(cls):
        repaint.RepaintRegions.setUpClass.__func__(cls)
        cls.lib.qa_download_filename.restype=C.c_char_p
        cls.lib.qa_download_name.argtypes=[C.c_char_p]
    @classmethod
    def tearDownClass(cls):repaint.RepaintRegions.tearDownClass.__func__(cls)
    setUp=repaint.RepaintRegions.setUp
    tearDown=repaint.RepaintRegions.tearDown
    prepare=repaint.RepaintRegions.prepare
    count=repaint.RepaintRegions.count
    reset=repaint.RepaintRegions.reset
    no_full_clear=repaint.RepaintRegions.no_full_clear
    download=repaint.RepaintRegions.download
    test_edit_only_controls=repaint.RepaintRegions.test_download_edit_only_paints_controls
    test_cancel_restores_page=repaint.RepaintRegions.test_download_progress_then_cancel_restores_page
    test_save_restores_page=repaint.RepaintRegions.test_download_save_restores_page_and_exact_binary
    def controls_only(self):
        self.no_full_clear()
        self.assertEqual(self.count(0,0,640,102),0)
        self.assertEqual(self.count(0,152,640,self.height),0)
        self.assertEqual(self.count(624,102,640,152),0)
        self.assertGreater(self.count(0,102,624,152),0)
        self.assertEqual(self.lib.qa_repaint_full_equivalence(),0)
    def test_long_filename_themes_and_stale_caret(self):
        for height in (200,350,480):
            for color,inverted in ((0,0),(0,1),(1,0),(1,1)):
                with self.subTest(height=height,color=color,inverted=inverted):
                    self.prepare(height);self.download();self.lib.qa_download_style(color,inverted)
                    self.lib.qa_download_name(b'/mnt/'+b'a'*100+b'.bin')
                    for key in (2,ord('X'),3,4,0,5,6,7):
                        self.reset();self.lib.qa_download_key(key);self.controls_only()
                    self.reset();self.lib.qa_download_click_name();self.controls_only()
                    # Repeated deletion erases old text, caret and focus borders.
                    self.lib.qa_download_key(3)
                    for _ in range(110):
                        self.reset();self.lib.qa_download_key(4);self.controls_only()
                    self.assertEqual(self.lib.qa_download_filename(),b'')
    def test_escape_and_address_edit_leave_dialog(self):
        for key in (27,12):
            self.prepare();self.download();self.lib.qa_download_key(key)
            self.assertFalse(self.lib.qa_repaint_download())
            self.assertEqual(self.lib.qa_repaint_editing(),int(key==12))
            self.assertEqual(self.lib.qa_repaint_full_equivalence(),0)

class DirectDownloadEditing(DownloadEditing,unittest.TestCase):pass
class NanoXDownloadEditing(DownloadEditing,unittest.TestCase):
    defines=['-DELKSWEB_NANOX=1']

    def launch_picker(self, path, body=None):
        self.prepare(200)
        self.assertEqual(self.lib.qa_repaint_load(
            b"file:" + os.fsencode(repaint.ROOT / "tests/fixtures/image.gif")), 1)
        self.lib.qa_shortcut(19)  # Ctrl+S opens the real image-save UI.
        self.assertTrue(self.lib.qa_repaint_download())
        if body is not None:
            exe = path / "nxselect"
            exe.write_text("#!/bin/sh\n[ \"$1\" = --directory ] || exit 2\n" + body)
            exe.chmod(0o700)
        with patch.dict(os.environ, {"PATH": str(path)}):
            self.lib.qa_picker_click()  # Real Browse button input path.

    def poll_until_closed(self):
        for _ in range(300):
            if not self.lib.qa_picker_tick():
                return
            time.sleep(.005)
        self.lib.qa_download_key(27)
        self.fail("folder picker did not exit")

    def test_folder_picker_updates_path_only_then_saves_original(self):
        import shlex
        with tempfile.TemporaryDirectory() as directory:
            base = Path(directory)
            target = base / 'folder ; with spaces'
            target.mkdir()
            out = target / 'image.gif'
            self.launch_picker(base, "printf '%s\\n' " + shlex.quote(str(target)))
            self.poll_until_closed()
            self.assertEqual(self.lib.qa_download_filename(), os.fsencode(out))
            self.assertFalse(out.exists())
            self.lib.qa_download_key(13)  # Existing exclusive Save, no implicit write.
            self.assertEqual(out.read_bytes(), (repaint.ROOT / "tests/fixtures/image.gif").read_bytes())

    def test_folder_picker_cancel_missing_and_bad_output_keep_path(self):
        with tempfile.TemporaryDirectory() as directory:
            base = Path(directory)
            for body in (None, "printf '[]\\n'", "printf '/etc/passwd\\n'",
                         "printf '/tmp\\n/etc\\n'", "printf '%0129d\\n' 0"):
                with self.subTest(body=body):
                    self.launch_picker(base, body)
                    self.poll_until_closed()
                    self.assertTrue(self.lib.qa_repaint_download())
                    self.assertEqual(self.lib.qa_download_filename(), b"/root/image.gif")

    def test_waiting_picker_does_not_freeze_paint_and_esc_cancels(self):
        with tempfile.TemporaryDirectory() as directory:
            self.launch_picker(Path(directory), "while :; do :; done")
            try:
                self.assertTrue(self.lib.qa_picker_tick())
                self.reset()
                self.lib.qa_shortcut(4)  # Ctrl+D still services redraw.
                self.assertGreater(self.count(0, 0, 640, self.height), 0)
                self.lib.qa_download_key(27)
                self.assertFalse(self.lib.qa_picker_tick())
                self.assertTrue(self.lib.qa_repaint_download())
                self.assertEqual(self.lib.qa_download_filename(), b"/root/image.gif")
            finally:
                if self.lib.qa_picker_tick():
                    self.lib.qa_download_key(27)
