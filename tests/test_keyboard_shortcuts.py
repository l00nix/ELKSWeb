"""Exercise actual browser dispatch, framebuffer, local help and HTTP reload."""
import ctypes as C
from pathlib import Path
import tempfile
import unittest
import test_repaint_regions as repaint
from test_core_regression import OneHTTP


class Shortcuts:
    @classmethod
    def setUpClass(cls):
        cls.defines = list(getattr(cls, 'backend', [])) + ['-DEW_HOME_URL="http://127.0.0.1:1/closed"']
        repaint.RepaintRegions.setUpClass.__func__(cls)
        cls.lib.qa_field_value.restype = C.c_char_p
        cls.lib.qa_download_filename.restype = C.c_char_p

    @classmethod
    def tearDownClass(cls):
        repaint.RepaintRegions.tearDownClass.__func__(cls)

    setUp = repaint.RepaintRegions.setUp
    tearDown = repaint.RepaintRegions.tearDown
    prepare = repaint.RepaintRegions.prepare

    def ctrl(self, letter):
        self.lib.qa_shortcut(ord(letter.upper()) & 31)

    def test_redraw_restores_pixels_without_reload_or_losing_form_edits(self):
        self.prepare(html=b'<form><input name=q value=seed></form>')
        self.ctrl('n')
        self.lib.qa_shortcut(ord('X'))
        value = self.lib.qa_field_value()
        url = self.lib.qa_current_url()
        self.lib.qa_repaint_snapshot()
        self.lib.qa_shortcut_stale_pixel()
        self.ctrl('d')
        self.assertEqual(self.lib.qa_repaint_difference(0,0,640,200), 0)
        self.assertEqual(self.lib.qa_field_value(), value)
        self.assertEqual(self.lib.qa_current_url(), url)
        self.assertEqual(self.lib.qa_address_status(), b'')

    def test_themes_bars_and_reserved_tab_backspace(self):
        self.prepare()
        self.ctrl('v'); self.assertEqual(self.lib.qa_shortcut_inverse(), 1)
        self.ctrl('v'); self.assertEqual(self.lib.qa_shortcut_inverse(), 0)
        self.ctrl('t'); self.assertEqual(self.lib.qa_shortcut_chrome(), 0)
        self.ctrl('l'); self.assertEqual(self.lib.qa_shortcut_chrome(), 1)
        self.lib.qa_shortcut(ord('x'))
        self.ctrl('h'); self.assertEqual(self.lib.qa_address_value(), b'')
        self.lib.qa_shortcut(27)
        self.ctrl('i'); self.assertEqual(self.lib.qa_shortcut_focus(), 0)
        self.ctrl('n'); self.assertEqual(self.lib.qa_shortcut_focus(), 1)
        self.lib.qa_shortcut(self.lib.qa_shortcut_backtab())
        self.assertEqual(self.lib.qa_shortcut_focus(), 0)

    def test_help_from_http_is_local_and_history_returns_to_original(self):
        self.prepare()
        with tempfile.TemporaryDirectory() as d:
            f = Path(d)/'original.htm';f.write_text('<title>Original</title>Original')
            self.assertEqual(self.lib.qa_repaint_load(('file:'+str(f)).encode()), 1)
            self.ctrl('g')
            self.assertIn(b'about:home', self.lib.qa_current_url())
            self.assertNotIn(b'http:', self.lib.qa_current_url())
            self.ctrl('b');self.assertIn(b'original.htm', self.lib.qa_current_url())
            self.ctrl('f');self.assertIn(b'about:home', self.lib.qa_current_url())
        # The initial fixture uses an HTTP base: help must remain internal.
        self.prepare();self.ctrl('g')
        self.assertNotIn(b'http:', self.lib.qa_current_url())
        self.assertEqual(self.lib.qa_address_status(), b'')

    def test_failed_default_load_falls_back_but_explicit_url_reports_failure(self):
        self.prepare()
        self.assertEqual(self.lib.qa_repaint_initial_load(None), 1)
        self.assertEqual(self.lib.qa_current_url(), b'about:home')
        self.assertIn(b'Offline guide', self.lib.qa_address_status())
        self.assertEqual(self.lib.qa_repaint_initial_load(b'file:/nonexistent-16.htm'),0)
        self.assertIn(b'Cannot open',self.lib.qa_address_status())

    def test_typed_local_path_and_internal_guide_from_online_home(self):
        self.prepare()
        with tempfile.NamedTemporaryFile(suffix='.htm') as f:
            f.write(b'<title>My file</title>Local');f.flush()
            self.lib.qa_address_base(b'http://example.invalid/web/')
            self.lib.qa_repaint_bad_address(f.name.encode())
            self.assertEqual(self.lib.qa_current_url(),f.name.encode())
        self.lib.qa_repaint_bad_address(b'about:home')
        self.assertEqual(self.lib.qa_current_url(),b'about:home')

    def test_builtin_demo_is_interactive_and_reloadable(self):
        self.prepare()
        self.assertEqual(self.lib.qa_repaint_load(b'about:home'),1)
        self.ctrl('n')
        self.ctrl('n')
        self.lib.qa_shortcut(13)
        self.assertEqual(self.lib.qa_current_url(),b'about:home#try')
        self.ctrl('r')
        self.assertEqual(self.lib.qa_current_url(),b'about:home#try')
        self.ctrl('b')
        self.assertEqual(self.lib.qa_current_url(),b'about:home')

    def test_reload_requests_same_http_url_without_growing_history(self):
        page=b'<title>Reload</title>Hello'
        response=b'HTTP/1.0 200 OK\r\nContent-Length: '+str(len(page)).encode()+b'\r\n\r\n'+page
        server=OneHTTP([response,response])
        try:
            self.prepare();self.lib.qa_repaint_load(server.url.encode())
            history=self.lib.qa_shortcut_history()
            self.ctrl('d')
            self.assertEqual(len(server.requests),1)
            self.ctrl('r')
            self.assertEqual(len(server.requests),2)
            self.assertEqual(server.requests[0],server.requests[1])
            self.assertEqual(self.lib.qa_shortcut_history(),history)
        finally:server.close()

    def test_navigation_shortcuts_do_not_discard_address_or_download_edits(self):
        self.prepare();self.ctrl('l');self.lib.qa_shortcut(ord('x'))
        for letter in 'rgbf':self.ctrl(letter)
        self.assertEqual(self.lib.qa_address_value(),b'x')
        self.assertTrue(self.lib.qa_repaint_editing())
        self.ctrl('d');self.assertEqual(self.lib.qa_address_value(),b'x')
        self.lib.qa_shortcut(27)
        repaint.RepaintRegions.download(self)
        name=self.lib.qa_download_filename()
        for letter in 'rgbf':self.ctrl(letter)
        self.ctrl('d')
        self.assertTrue(self.lib.qa_repaint_download())
        self.assertEqual(self.lib.qa_download_filename(),name)
        self.ctrl('l');self.assertFalse(self.lib.qa_repaint_download())
        self.assertTrue(self.lib.qa_repaint_editing())



class DirectShortcuts(Shortcuts, unittest.TestCase):
    def test_ctrl_w_still_selects_previous_in_direct_browser(self):
        self.prepare()
        self.ctrl('n')
        self.ctrl('n')
        self.ctrl('w')
        self.assertEqual(self.lib.qa_shortcut_focus(), 0)


class NanoXShortcuts(Shortcuts, unittest.TestCase):
    backend = ['-DELKSWEB_NANOX']

    def test_ctrl_w_and_alt_enter_share_window_toggle(self):
        self.prepare()
        self.ctrl('n')
        self.ctrl('n')
        self.ctrl('w')
        self.assertEqual(self.lib.qa_window_width(), 320)
        self.assertEqual(self.lib.qa_shortcut_focus(), 1)
        self.lib.qa_window_toggle()
        self.assertEqual(self.lib.qa_window_width(), 640)
        self.lib.qa_window_toggle()
        self.ctrl('w')
        self.assertEqual(self.lib.qa_window_width(), 640)

    def test_startup_coalesces_early_exposures(self):
        page = b'<title>Startup</title><p>First complete page</p>'
        response = (b'HTTP/1.0 200 OK\r\nContent-Length: ' +
                    str(len(page)).encode() + b'\r\n\r\n' + page)
        for count, clears in ((0, 1), (3, 2)):
            self.prepare(html=b'')
            self.lib.qa_startup_load.argtypes = [C.c_char_p]
            self.lib.qa_startup_exposures(count)
            server = OneHTTP(response)
            try:
                self.assertEqual(self.lib.qa_startup_load(server.url.encode()), 1)
                self.assertEqual(self.lib.qa_repaint_clears(), clears)
                self.assertEqual(self.lib.qa_repaint_full_equivalence(), 0)
            finally:
                server.close()
                self.lib.qa_startup_exposures(0)

    def test_monochrome_scrollbar_follows_window_width(self):
        self.prepare()
        for width, bar in ((480, 16), (320, 8), (640, 16)):
            self.lib.qa_window_resize(width)
            top = self.lib.qa_scroll_top()
            if not top:
                top = 32
            # The outer border uses foreground, the trough below the thumb background.
            self.assertNotEqual(self.lib.qa_window_pixel(width - bar, top + 20),
                                self.lib.qa_window_pixel(width - bar + 1, top + 20))
            self.lib.qa_repaint_key(1)
            self.assertGreater(self.lib.qa_scroll_position(), 0)

    def test_toggle_reflows_cached_document_without_adding_history(self):
        with tempfile.TemporaryDirectory() as d:
            f = Path(d) / 'page.htm'
            f.write_text('<p>' + 'word ' * 110 + '</p>')
            self.prepare()
            self.assertEqual(self.lib.qa_repaint_load(('file:' + str(f)).encode()), 1)
            starting_height = self.lib.qa_window_height()
            starting_history = self.lib.qa_shortcut_history()
            f.unlink()
            self.lib.qa_window_toggle()
            self.assertEqual(self.lib.qa_window_width(), 320)
            self.assertGreater(self.lib.qa_window_height(), starting_height)
            self.assertEqual(self.lib.qa_shortcut_history(), starting_history)
            self.lib.qa_window_toggle()
            self.assertEqual(self.lib.qa_window_width(), 640)
            self.assertEqual(self.lib.qa_window_height(), starting_height)

    def test_toggle_preserves_unsaved_form_input(self):
        self.prepare(html=b'<form><input name=q value=seed></form>')
        self.ctrl('n')
        self.lib.qa_shortcut(ord('X'))
        before = self.lib.qa_field_value()
        self.lib.qa_window_toggle()
        self.assertEqual(self.lib.qa_field_value(), before)
        self.lib.qa_window_toggle()
        self.assertEqual(self.lib.qa_field_value(), before)

if __name__ == '__main__':unittest.main()
