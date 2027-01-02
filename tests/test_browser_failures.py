"""Fault-inject actual main/navigation/save/core/image code; no native ABI claim."""
import ctypes as C
import os
import pathlib
import socket
import subprocess
import tempfile
import unittest
from test_core_regression import OneHTTP

ROOT=pathlib.Path(__file__).resolve().parents[1]

class BrowserFailures(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp=tempfile.TemporaryDirectory(prefix='ew-recovery-')
        folder=pathlib.Path(cls.tmp.name)
        sources=[ROOT/'src'/(s+'.c') for s in ('html','url','net','images')]
        sources += [ROOT/'font/font.c',ROOT/'font/body_font.c',ROOT/'image/dimensions.c',
                    ROOT/'tests/qa_browser_failure_shim.c',ROOT/'tests/qa_fault_memory.c',
                    ROOT/'tests/qa_fault_gif.c']
        cls.library=folder/'browser.so'
        subprocess.run(['cc','-shared','-fPIC','-g','-DEW_HOST_TEST','-DEW_QA_REAL_IMAGES',
                        '-I'+str(ROOT/'src'),'-I'+str(ROOT/'platform'),
                        *map(str,sources),'-o',str(cls.library)],check=True,capture_output=True)
        cls.lib=C.CDLL(str(cls.library))
        cls.lib.qa_browser_load.argtypes=[C.c_char_p]
        cls.lib.qa_browser_save.argtypes=[C.c_char_p,C.c_uint,C.c_int]
        for name in ('qa_browser_status','qa_browser_current','qa_title','qa_link'):
            getattr(cls.lib,name).restype=C.c_char_p
        cls.lib.ew_image_lookup.argtypes=[C.c_char_p,C.c_void_p,C.c_void_p]
        cls.lib.qa_run_data.restype=C.c_void_p
        cls.home=folder/'home.htm'
        cls.home.write_bytes(b'<title>Safe home</title><p>Retained page</p><a href="next.htm">Next</a>')
        cls.next=folder/'next.htm';cls.next.write_bytes(b'<title>Next page</title><p>Recovered</p>')
        cls.payload=bytes(range(256))*7+b'END\0'

    @classmethod
    def tearDownClass(cls):
        cls.lib.qa_browser_reset();cls.tmp.cleanup()

    def setUp(self):
        self.old_proxy=os.environ.pop('HTTP_PROXY',None)
        self.lib.qa_browser_reset();self.lib.qa_allocator_reset(0);self.lib.qa_io_reset(0)
        self.assertEqual(self.lib.qa_allocator_live(),0)
        self.assertEqual(self.lib.qa_browser_load(os.fsencode(self.home)),1)

    def tearDown(self):
        self.lib.qa_allocator_reset(0);self.lib.qa_io_reset(0)
        self.lib.qa_browser_reset();self.assertEqual(self.lib.qa_allocator_live(),0)
        if self.old_proxy is not None:os.environ['HTTP_PROXY']=self.old_proxy

    def intact(self):
        self.assertEqual(self.lib.qa_title(),b'Safe home')
        self.assertEqual(self.lib.qa_browser_current(),os.fsencode(self.home))
        self.assertEqual(self.lib.qa_links(),1)
        self.assertTrue(self.lib.qa_link(0).endswith(b'/next.htm'))
        self.assertEqual(self.lib.qa_browser_history_count(),1)
        self.assertTrue(self.lib.qa_browser_status())

    def recover(self):
        self.lib.qa_allocator_reset(0);self.lib.qa_io_reset(0)
        self.assertEqual(self.lib.qa_browser_load(os.fsencode(self.next)),1)
        self.assertEqual(self.lib.qa_title(),b'Next page')
        self.lib.qa_browser_back();self.assertEqual(self.lib.qa_title(),b'Safe home')

    def binary_response(self):
        return b'HTTP/1.0 200 OK\r\nContent-Type: application/octet-stream\r\nContent-Length: '+str(len(self.payload)).encode()+b'\r\n\r\n'+self.payload

    def binary(self):
        server=OneHTTP(self.binary_response())
        try:self.assertEqual(self.lib.qa_browser_load(server.url.encode()+b'/download.bin'),0)
        finally:server.close()
        self.assertTrue(self.lib.qa_browser_download_open())

    def test_failed_navigation_preserves_old_page_and_history(self):
        responses=(b'not an HTTP response\r\n\r\n',
                   b'HTTP/1.0 200 OK\r\nContent-Length: 99\r\n\r\nshort',
                   b'HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n5\r\nhi')
        for response in responses:
            server=OneHTTP(response)
            try:self.assertEqual(self.lib.qa_browser_load(server.url.encode()+b'/bad'),0)
            finally:server.close()
            self.intact()
        self.recover()

    def test_refused_connection_preserves_page_then_recovers(self):
        with socket.socket() as reserved:
            reserved.bind(('127.0.0.1',0))
            url=f'http://127.0.0.1:{reserved.getsockname()[1]}/'.encode()
            self.assertEqual(self.lib.qa_browser_load(url),0)
        self.intact();self.recover()

    def test_cache_create_write_flush_rewind_failure_preserves_page(self):
        for fault in (1,2,4,16,32):
            self.lib.qa_io_reset(fault)
            self.assertEqual(self.lib.qa_browser_load(os.fsencode(self.next)),0)
            self.intact()
        self.recover()

    def test_save_partial_write_close_zero_write_and_cancel_cleanup(self):
        self.binary()
        with tempfile.TemporaryDirectory(prefix='ew-save-') as folder:
            path=pathlib.Path(folder)/'out.bin'
            for fault,cancel in ((2,0),(4,0),(64,0),(0,1)):
                self.lib.qa_browser_save(os.fsencode(path),fault,cancel)
                self.assertFalse(path.exists(),(fault,cancel))
                self.assertIn(b'incomplete file removed',self.lib.qa_browser_status())
                self.assertTrue(self.lib.qa_browser_download_open())
            self.lib.qa_browser_save(os.fsencode(path),16|32,0)
            self.assertEqual(path.read_bytes(),self.payload)
            self.assertFalse(self.lib.qa_browser_download_open())
        self.recover()

    def test_save_create_failure_and_existing_file_leave_bytes_untouched(self):
        self.binary()
        with tempfile.TemporaryDirectory(prefix='ew-save-') as folder:
            path=pathlib.Path(folder)/'out.bin'
            self.lib.qa_browser_save(os.fsencode(path),1,0)
            self.assertFalse(path.exists());self.assertIn(b'Cannot create',self.lib.qa_browser_status())
            path.write_bytes(b'Keep existing bytes')
            self.lib.qa_browser_save(os.fsencode(path),0,0)
            self.assertEqual(path.read_bytes(),b'Keep existing bytes')
            self.assertIn(b'File exists',self.lib.qa_browser_status())
        self.lib.qa_browser_cancel_download();self.recover()

    def test_cleanup_failure_reports_remaining_partial_file(self):
        self.binary()
        with tempfile.TemporaryDirectory(prefix='ew-save-') as folder:
            path=pathlib.Path(folder)/'out.bin'
            self.lib.qa_browser_save(os.fsencode(path),2|8,0)
            self.assertEqual(path.read_bytes(),self.payload[:23])
            self.assertIn(b'incomplete file remains',self.lib.qa_browser_status())
            self.assertNotIn(b'removed',self.lib.qa_browser_status())
        self.lib.qa_browser_cancel_download();self.recover()

    def test_save_cache_read_failure_requires_refetch_then_saves_exactly(self):
        server=OneHTTP([self.binary_response(),self.binary_response()])
        server.sock.settimeout(2)
        url=server.url.encode()+b'/download.bin'
        try:
            self.assertEqual(self.lib.qa_browser_load(url),0)
            self.assertTrue(self.lib.qa_browser_download_open())
            self.lib.qa_io_reset(8)
            with tempfile.TemporaryDirectory(prefix='ew-save-') as folder:
                path=pathlib.Path(folder)/'out.bin'
                self.lib.qa_browser_save(os.fsencode(path),0,0)
                self.assertFalse(path.exists())
                self.assertTrue(self.lib.qa_browser_download_open())
                # The cache error is sticky: clearing the fault does not make
                # the already damaged resource safe to save in this dialog.
                self.lib.qa_io_reset(0)
                other=pathlib.Path(folder)/'retry.bin'
                self.lib.qa_browser_save(os.fsencode(other),0,0)
                self.assertFalse(other.exists())
                self.assertIn(b'incomplete file removed',self.lib.qa_browser_status())
                self.assertEqual(len(server.requests),1)
                self.lib.qa_browser_cancel_download()
                self.assertFalse(self.lib.qa_browser_download_open())
                self.assertEqual(self.lib.qa_browser_load(url),0)
                self.assertTrue(self.lib.qa_browser_download_open())
                self.lib.qa_browser_save(os.fsencode(path),0,0)
                self.assertEqual(path.read_bytes(),self.payload)
                self.assertFalse(self.lib.qa_browser_download_open())
            self.assertEqual(len(server.requests),2)
            self.assertEqual([r.split(b'\r\n',1)[0] for r in server.requests],
                             [b'GET /download.bin HTTP/1.0']*2)
        finally:server.close()
        self.recover()

    def test_save_flushes_after_close_before_success(self):
        self.binary()
        with tempfile.TemporaryDirectory(prefix='ew-sync-') as folder:
            path=pathlib.Path(folder)/'saved.bin'
            self.lib.qa_browser_save(os.fsencode(path),16|32,0)
            self.assertEqual(path.read_bytes(),self.payload)
            self.assertEqual(self.lib.qa_browser_sync_calls(),1)
            self.assertTrue(self.lib.qa_browser_sync_order())
            self.assertEqual(self.lib.qa_browser_status(),b'File saved')
            self.assertFalse(self.lib.qa_browser_download_open())

    def test_save_failures_do_not_flush_or_report_success(self):
        for fault,cancel in ((1,0),(2,0),(4,0),(64,0),(2|8,0),(0,1)):
            with self.subTest(fault=fault,cancel=cancel):
                self.binary()
                with tempfile.TemporaryDirectory(prefix='ew-sync-fail-') as folder:
                    path=pathlib.Path(folder)/'saved.bin'
                    self.lib.qa_browser_save(os.fsencode(path),fault,cancel)
                    self.assertEqual(self.lib.qa_browser_sync_calls(),0)
                    self.assertNotEqual(self.lib.qa_browser_status(),b'File saved')
                    self.assertTrue(self.lib.qa_browser_download_open())
                self.lib.qa_browser_cancel_download()

    def test_history_slot_allocation_failure_preserves_navigation(self):
        before=self.lib.qa_allocator_live()
        # Document buffers and URL bank are already retained from home;
        # loading this text-only page next allocates only its history slot.
        self.lib.qa_allocator_reset(1)
        self.assertEqual(self.lib.qa_browser_load(os.fsencode(self.next)),1)
        self.assertEqual(self.lib.qa_title(),b'Next page')
        self.assertIn(b'History unavailable',self.lib.qa_browser_status())
        self.assertEqual(self.lib.qa_browser_history_count(),1)
        self.assertEqual(self.lib.qa_allocator_live(),before)
        self.lib.qa_browser_back()
        self.assertEqual(self.lib.qa_title(),b'Safe home')
        self.assertEqual(self.lib.qa_browser_current(),os.fsencode(self.home))
        self.lib.qa_allocator_reset(0)
        self.assertEqual(self.lib.qa_browser_load(os.fsencode(self.next)),1)
        self.assertEqual(self.lib.qa_browser_history_count(),2)
        with tempfile.TemporaryDirectory(prefix='ew-history-') as folder:
            last=pathlib.Path(folder)/'last.htm';last.write_bytes(b'<title>Last page</title>Last')
            self.assertEqual(self.lib.qa_browser_load(os.fsencode(last)),1)
            self.assertEqual(self.lib.qa_browser_history_count(),3)
            self.lib.qa_browser_back();self.assertEqual(self.lib.qa_title(),b'Next page')
            self.lib.qa_browser_back();self.assertEqual(self.lib.qa_title(),b'Safe home')

    def test_embedded_gif_allocation_failure_keeps_text_and_allows_retry(self):
        gif=ROOT/'tests/fixtures/frogfind/frog.gif'
        with tempfile.TemporaryDirectory(prefix='ew-embedded-') as folder:
            page=pathlib.Path(folder)/'embedded.htm'
            page.write_bytes(b'<title>Embedded image</title><p>Before embedded</p><img src="'+
                             os.fsencode(gif)+b'" alt="Frog"><p>After embedded</p><a href="'+
                             os.fsencode(self.next)+b'">Continue</a>')
            self.assertEqual(self.lib.qa_browser_load(os.fsencode(page)),1)
            self.assertGreaterEqual(self.lib.ew_image_lookup(os.fsencode(gif),None,None),0)
            scratch=set(pathlib.Path('/tmp').glob(f'ei{os.getpid()&65535:04x}*.gif'))
            # Reload reuses document/history storage. Embedded URL and
            # compressed bytes allocate first, then decoder pixels fail.
            self.lib.qa_allocator_reset(3)
            self.assertEqual(self.lib.qa_browser_load(os.fsencode(page)),1)
            self.assertLess(self.lib.ew_image_lookup(os.fsencode(gif),None,None),0)
            text=b''.join(C.string_at(self.lib.qa_run_data(i),self.lib.qa_run_length(i))
                          for i in range(self.lib.qa_runs()) if self.lib.qa_run_kind(i)==0)
            self.assertIn(b'Before embedded',text);self.assertIn(b'After embedded',text)
            self.assertEqual(self.lib.qa_link(0),os.fsencode(self.next))
            self.assertEqual(set(pathlib.Path('/tmp').glob(f'ei{os.getpid()&65535:04x}*.gif')),scratch)
            self.lib.qa_allocator_reset(0)
            self.assertEqual(self.lib.qa_browser_load(os.fsencode(self.next)),1)
            self.assertEqual(self.lib.qa_title(),b'Next page')
            self.lib.qa_browser_back()
            self.assertEqual(self.lib.qa_title(),b'Embedded image')
            self.assertGreaterEqual(self.lib.ew_image_lookup(os.fsencode(gif),None,None),0)

    def test_first_document_allocation_failure_allows_retry(self):
        for fault in (1,2):
            self.lib.qa_browser_reset();self.lib.qa_allocator_reset(fault)
            self.lib.qa_browser_load(os.fsencode(self.home))
            self.assertEqual(self.lib.qa_runs(),0)
            self.assertIn(b'memory',self.lib.qa_title().lower())
            self.lib.qa_allocator_reset(0)
            self.assertEqual(self.lib.qa_browser_load(os.fsencode(self.home)),1)
            self.assertEqual(self.lib.qa_title(),b'Safe home')
            self.assertEqual(self.lib.qa_links(),1)

    def test_image_limit_keeps_links_and_cached_images_and_resets(self):
        gif=(ROOT/'share/elksweb.gif').read_bytes()
        with tempfile.TemporaryDirectory() as folder:
            page=pathlib.Path(folder)/'many.htm'
            for i in range(9):
                (page.parent/f'{i}.gif').write_bytes(gif)
            page.write_text('<title>Gallery</title>'+''.join(
                f'<img src="{i}.gif" alt="Picture {i}">' for i in [0,0,1,2,3,4,5,6,7,8,0])+
                '<a href="read.htm">Keep reading</a>')
            self.assertEqual(self.lib.qa_browser_load(os.fsencode(page)),1)
            self.assertIn(b'Image limit',self.lib.qa_browser_status())
            self.assertEqual(self.lib.qa_links(),1)
            for i in range(9):
                index=self.lib.ew_image_lookup(os.fsencode(page.parent/f'{i}.gif'),None,None)
                self.assertEqual(index,i if i<8 else -1)
            self.assertEqual(self.lib.qa_browser_load(os.fsencode(self.next)),1)
            self.assertEqual(self.lib.qa_browser_status(),b'')
            self.lib.qa_browser_back()
            self.assertEqual(self.lib.qa_title(),b'Gallery')
            self.assertIn(b'Image limit',self.lib.qa_browser_status())

    def test_inline_memory_errors_cover_url_input_pixels_and_workspace(self):
        # Release logo has no transparency: URL table, compressed input,
        # bitmap and LZW workspace are the four image allocations on reload.
        gif=ROOT/'share/elksweb.gif'
        with tempfile.TemporaryDirectory(prefix='ew-inline-memory-') as folder:
            page=pathlib.Path(folder)/'logo.htm'
            page.write_bytes(b'<title>Logo page</title><p>Text survives</p><img src="'+
                             os.fsencode(gif)+b'" width=320 height=107><a href="'+
                             os.fsencode(self.next)+b'">Continue</a>')
            self.assertEqual(self.lib.qa_browser_load(os.fsencode(page)),1)
            for failure in (1,2,3,4):
                self.lib.qa_allocator_reset(failure)
                self.assertEqual(self.lib.qa_browser_load(os.fsencode(page)),1)
                self.assertIn(b'Not enough memory',self.lib.qa_browser_status(),failure)
                self.assertEqual(self.lib.qa_title(),b'Logo page')
                self.assertEqual(self.lib.qa_link(0),os.fsencode(self.next))
                self.assertLess(self.lib.ew_image_lookup(os.fsencode(gif),None,None),0)
                self.lib.qa_allocator_reset(0)
                self.assertEqual(self.lib.qa_browser_load(os.fsencode(self.next)),1)
                self.assertEqual(self.lib.qa_browser_status(),b'')
                self.assertEqual(self.lib.qa_browser_load(os.fsencode(page)),1)
                self.assertGreaterEqual(self.lib.ew_image_lookup(os.fsencode(gif),None,None),0)
                self.assertEqual(self.lib.qa_browser_status(),b'')

    def test_malformed_and_truncated_image_documents_allow_navigation(self):
        gif=(ROOT/'tests/fixtures/frogfind/frog.gif').read_bytes()
        with tempfile.TemporaryDirectory(prefix='ew-image-fail-') as folder:
            path=pathlib.Path(folder)/'bad.gif'
            for body in (b'',b'not a GIF',gif[:20]):
                path.write_bytes(body)
                self.assertEqual(self.lib.qa_browser_load(os.fsencode(path)),1)
                self.assertTrue(self.lib.qa_browser_status())
                self.assertLess(self.lib.ew_image_lookup(os.fsencode(path),None,None),0)
                self.assertEqual(self.lib.qa_browser_load(os.fsencode(self.next)),1)
                self.assertEqual(self.lib.qa_title(),b'Next page')

    def test_direct_image_allocation_failures_are_explicit_and_recoverable(self):
        gif=ROOT/'tests/fixtures/frogfind/frog.gif'
        for fault in range(1,6):
            self.lib.qa_allocator_reset(fault)
            self.assertEqual(self.lib.qa_browser_load(os.fsencode(gif)),1)
            self.assertIn(b'memory',self.lib.qa_browser_status(),fault)
            self.lib.qa_allocator_reset(0)
            self.assertEqual(self.lib.qa_browser_load(os.fsencode(gif)),1)
            self.assertGreaterEqual(self.lib.ew_image_lookup(os.fsencode(gif),None,None),0)
        self.assertEqual(self.lib.qa_browser_load(os.fsencode(self.next)),1)
        self.assertEqual(self.lib.qa_title(),b'Next page')

if __name__=='__main__':unittest.main()
