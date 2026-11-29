"""Actual HTML/source/HTTP/GIF/cache integration, rendered pixels tested separately."""
import ctypes as C, os, pathlib, socket, subprocess, tempfile, threading, time, unittest
from test_core_regression import OneHTTP
HERE=pathlib.Path(__file__).resolve().parent
SRC=HERE.parent/'src'
class Images(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temp=tempfile.TemporaryDirectory(prefix='elksweb-image-qa-');library=pathlib.Path(cls.temp.name)/'core.dylib'
        sources=[SRC/(s+'.c') for s in ('html','url','net')]+[HERE.parent/'font/font.c',HERE.parent/'font/body_font.c',HERE.parent/'image/gif.c',HERE.parent/'image/dimensions.c',HERE/'qa_image_shim.c',HERE/'qa_fault_memory.c',HERE/'qa_unsigned_helper_pid.c']
        cls.png_helper=pathlib.Path(cls.temp.name)/'pngdecode'
        cls.jpg_helper=pathlib.Path(cls.temp.name)/'jpgdecode'
        subprocess.run(['cc','-shared','-fPIC','-g','-DEW_HOST_TEST','-DEW_QA_REAL_IMAGES',
                        '-DEW_TEST_IMAGE_HELPERS', f'-DEW_PNG_HELPER="{cls.png_helper}"',
                        f'-DEW_JPEG_HELPER="{cls.jpg_helper}"','-I'+str(SRC),'-I'+str(HERE.parent/'font'),'-I'+str(HERE.parent/'platform'),*[str(s) for s in sources],'-o',str(library)],check=True,capture_output=True)
        cls.lib=C.CDLL(str(library));cls.lib.ew_fetch_document.argtypes=[C.c_char_p,C.c_void_p,C.c_void_p,C.c_uint,C.c_char_p];cls.lib.ew_fetch_document.restype=C.c_int32
        cls.lib.ew_parse_source.argtypes=[C.c_char_p];cls.lib.ew_parse.argtypes=[C.c_char_p,C.c_char_p];cls.lib.ew_source_byte.argtypes=[C.c_uint32];cls.lib.ew_source_byte.restype=C.c_ubyte
        cls.lib.ew_images_load_document.argtypes=[C.c_char_p];cls.lib.ew_image_document_error.restype=C.c_char_p
        cls.lib.ew_image_lookup.argtypes=[C.c_char_p,C.c_void_p,C.c_void_p]
    @classmethod
    def tearDownClass(cls):cls.lib.ew_images_clear();cls.lib.ew_source_free();cls.temp.cleanup()
    def setUp(self):self.lib.ew_images_clear();self.lib.ew_source_free();self.lib.qa_io_reset(0);self.lib.qa_allocator_reset(0);self.lib.qa_helper_process_fault(0)
    def test_gif_load_preserves_entire_spooled_html_for_reflow(self):
        image=(HERE/'fixtures/image.gif').resolve();html=b'<!--'+b'x'*90000+b'--><p>Before</p><img src="'+str(image).encode()+b'"><p>After</p>'
        with tempfile.NamedTemporaryFile() as source:
            source.write(html);source.flush();final=C.create_string_buffer(1024);error=C.create_string_buffer(128)
            self.assertEqual(self.lib.ew_fetch_document(source.name.encode(),final,error,128,None),len(html))
            self.lib.ew_parse_source(source.name.encode());self.lib.ew_images_load()
            width=C.c_uint();height=C.c_uint()
            self.assertGreaterEqual(self.lib.ew_image_lookup(str(image).encode(),C.byref(width),C.byref(height)),0)
            self.assertEqual((width.value,height.value),(16,16))
            self.assertEqual(bytes(self.lib.ew_source_byte(i) for i in range(len(html))),html)
            self.lib.ew_parse_source(source.name.encode());self.assertFalse(self.lib.qa_truncated());self.assertGreater(self.lib.qa_text_len(),0)
    def test_duplicate_successful_images_fetch_once(self):
        gif=(HERE/'fixtures/image.gif').read_bytes();server=OneHTTP(b'HTTP/1.0 200 OK\r\nContent-Length: '+str(len(gif)).encode()+b'\r\n\r\n'+gif)
        try:
            url=(server.url+'/image.gif').encode();self.lib.ew_parse((b'<img src="'+url+b'">')*3,b'http://host/')
            self.lib.ew_images_load();self.lib.ew_images_load()
            self.assertGreaterEqual(self.lib.ew_image_lookup(url,None,None),0)
        finally:server.close()
        self.assertEqual(len(server.requests),1)
    def test_failed_image_cached_until_page_clear(self):
        server=OneHTTP(b'HTTP/1.0 200 OK\r\nContent-Length: 3\r\n\r\nbad')
        try:
            url=(server.url+'/bad.gif').encode();self.lib.ew_parse((b'<img src="'+url+b'">')*3,b'http://host/')
            self.lib.ew_images_load();self.lib.ew_images_load()
            self.assertLess(self.lib.ew_image_lookup(url,None,None),0)
        finally:server.close()
        self.assertEqual(len(server.requests),1)

    def direct_document(self, body, extension, expected, dimensions):
        response=b'HTTP/1.0 200 OK\r\nContent-Length: '+str(len(body)).encode()+b'\r\nContent-Type: image/'+extension.encode()+b'\r\n\r\n'+body
        server=OneHTTP(response)
        try:
            url=(server.url+'/direct.'+extension).encode();final=C.create_string_buffer(1024);error=C.create_string_buffer(128)
            self.assertEqual(self.lib.ew_fetch_document(url,final,error,128,None),len(body))
            self.assertEqual(self.lib.ew_images_load_document(url),expected)
            width=C.c_uint();height=C.c_uint();index=self.lib.ew_image_lookup(url,C.byref(width),C.byref(height))
            self.assertEqual((width.value,height.value),dimensions)
            self.assertEqual(index>=0,expected==0)
            self.assertEqual(bytes(self.lib.ew_source_byte(i) for i in range(len(body))),body)
            self.assertEqual(bool(self.lib.ew_image_document_error()),expected!=0)
        finally:server.close()
        self.assertEqual(len(server.requests),1,'Direct images must reuse document bytes, not refetch')
    def test_direct_gif_one_request_preserves_source(self):
        self.direct_document((HERE/'fixtures/image.gif').read_bytes(),'gif',0,(16,16))
    def test_direct_png_metadata_is_explicitly_unsupported(self):
        import struct,zlib
        def chunk(name,data):return struct.pack('>I',len(data))+name+data+struct.pack('>I',zlib.crc32(name+data))
        png=b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',200,150,8,0,0,0,0))+chunk(b'IDAT',zlib.compress((b'\0'+b'\xff'*200)*150))+chunk(b'IEND',b'')
        self.direct_document(png,'png',1,(200,150))
    def test_helper_transport_retains_raw_local_and_http_image_bytes(self):
        import struct,zlib
        def chunk(name,data):
            return struct.pack('>I',len(data))+name+data+struct.pack('>I',zlib.crc32(name+data))
        image=b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',2,1,8,3,0,0,0))
        image+=chunk(b'IEND',b'')
        raster=struct.pack('<4sHHHH',b'WXR1',2,1,2,1)+bytes([15,255])
        color=C.c_int.in_dll(self.lib,'ew_color')
        old_color=color.value
        color.value=1
        def helper(output, result=0):
            self.png_helper.write_text(f'#!/usr/bin/env python3\nimport sys\n'
                                       f'assert sys.stdin.buffer.read() == {image!r}\n'
                                       f'sys.stdout.buffer.write({output!r})\n'
                                       f'raise SystemExit({result})\n')
            self.png_helper.chmod(0o700)
        try:
            helper(raster)
            self.direct_document(image,'png',0,(2,1))
            with tempfile.NamedTemporaryFile(suffix='.png') as file:
                file.write(image);file.flush()
                url=file.name.encode()
                final=C.create_string_buffer(1024);error=C.create_string_buffer(128)
                self.assertEqual(self.lib.ew_fetch_document(url,final,error,128,None),len(image))
                self.assertEqual(self.lib.ew_images_load_document(url),0)
                # vfork failure on ELKS must not wait for any child; an
                # interrupted wait for the correct child must retry.
                self.lib.qa_helper_process_fault(1)
                self.assertEqual(self.lib.ew_images_load_document(url),1)
                self.assertEqual(self.lib.qa_helper_waits(),0)
                self.lib.qa_helper_process_fault(2)
                self.assertEqual(self.lib.ew_images_load_document(url),0)
                self.assertEqual(self.lib.qa_helper_waits(),2)
                self.lib.qa_helper_process_fault(0)
                for output,status in ((raster[:-1],0),(raster+b'x',0),
                                      (raster,1),(raster[:-1]+b'\x10',0),
                                      (raster[:4]+b'\xff\xff'+raster[6:],0)):
                    helper(output,status)
                    self.assertEqual(self.lib.ew_images_load_document(url),1)
                    self.assertEqual(self.lib.ew_image_lookup(url,None,None),-1)
                    self.assertEqual(bytes(self.lib.ew_source_byte(i) for i in range(len(image))),image)
        finally:
            color.value=old_color
            self.png_helper.unlink(missing_ok=True)
    def test_jpeg_helper_handles_dimensions_past_the_metadata_probe(self):
        import struct
        app = b'Exif\0\0' + b'A' * 600
        sof = b'\xff\xc0\x00\x0b\x08\x00\x01\x00\x02\x01\x01\x11\x00'
        image = b'\xff\xd8\xff\xe1' + struct.pack('>H', len(app)+2) + app + sof
        raster = struct.pack('<4sHHHH', b'WXR1', 2, 1, 2, 1) + bytes([15,5])
        color = C.c_int.in_dll(self.lib, 'ew_color')
        old = color.value
        color.value = 1
        self.jpg_helper.write_text(f'#!/usr/bin/env python3\nimport sys\n'
                                   f'assert sys.stdin.buffer.read() == {image!r}\n'
                                   f'sys.stdout.buffer.write({raster!r})\n')
        self.jpg_helper.chmod(0o700)
        try:
            self.direct_document(image, 'jpeg', 0, (2,1))
        finally:
            self.jpg_helper.unlink(missing_ok=True)
            color.value = old

    def test_direct_gif_over_decoder_capacity_retains_metadata(self):
        self.direct_document((HERE/'fixtures/image.gif').read_bytes()+b'\0'*61000,'gif',1,(16,16))
    def test_direct_invalid_image_is_explicit_failure(self):
        self.direct_document(b'not an image\0','gif',-1,(0,0))
    def test_direct_image_source_read_error_stays_failed_until_refetch(self):
        body=(HERE/'fixtures/image.gif').read_bytes()
        with tempfile.NamedTemporaryFile(suffix='.gif') as file:
            file.write(body);file.flush();url=file.name.encode();final=C.create_string_buffer(1024);error=C.create_string_buffer(128)
            self.assertEqual(self.lib.ew_fetch_document(url,final,error,128,None),len(body))
            self.lib.qa_io_reset(8)
            self.assertEqual(self.lib.ew_images_load_document(url),-1)
            self.assertTrue(self.lib.ew_image_document_error())
            self.lib.qa_io_reset(0)
            self.assertEqual(self.lib.ew_images_load_document(url),-1)
            self.assertEqual(self.lib.ew_source_byte(0),0)
            self.assertEqual(self.lib.ew_fetch_document(url,final,error,128,None),len(body))
            self.assertEqual(self.lib.ew_images_load_document(url),0)

    def paused_image(self,head,first,rest,fail_once=0):
        """Serve head+first, note /tmp spill files mid-body, then send rest."""
        sock=socket.socket();sock.bind(('127.0.0.1',0));sock.listen(1);sock.settimeout(3)
        seen={}
        def spills():return set(pathlib.Path('/tmp').glob(f'ei{os.getpid()&65535:04x}*.gif'))
        def serve():
            conn,_=sock.accept()
            with conn:
                request=b''
                while b'\r\n\r\n' not in request:request+=conn.recv(1024)
                conn.sendall(head+first);time.sleep(.4);seen['mid']=spills();conn.sendall(rest)
        before=spills();thread=threading.Thread(target=serve,daemon=True);thread.start()
        url=f'http://127.0.0.1:{sock.getsockname()[1]}/paused.gif'.encode()
        try:
            self.lib.ew_parse(b'<img src="'+url+b'">',b'http://host/')
            if fail_once:self.lib.qa_allocator_fail_once(fail_once)
            self.lib.ew_images_load()
        finally:thread.join(timeout=4);sock.close()
        return url,before,seen['mid'],spills()
    def test_sized_image_streams_to_memory_without_tmp_file(self):
        gif=(HERE/'fixtures/image.gif').read_bytes()
        url,before,mid,after=self.paused_image(b'HTTP/1.0 200 OK\r\nContent-Length: '+str(len(gif)).encode()+b'\r\n\r\n',gif[:10],gif[10:])
        width=C.c_uint();height=C.c_uint()
        self.assertGreaterEqual(self.lib.ew_image_lookup(url,C.byref(width),C.byref(height)),0)
        self.assertEqual((width.value,height.value),(16,16))
        self.assertEqual(mid,before,'Content-Length images must not spool to /tmp')
        self.assertEqual(after,before)
    def test_unsized_image_spills_to_tmp_and_cleans_up(self):
        gif=(HERE/'fixtures/image.gif').read_bytes()
        url,before,mid,after=self.paused_image(b'HTTP/1.0 200 OK\r\n\r\n',gif[:10],gif[10:])
        self.assertGreaterEqual(self.lib.ew_image_lookup(url,None,None),0)
        self.assertEqual(len(mid-before),1,'Close-delimited images still need the spill file')
        self.assertEqual(after,before)
    def test_chunked_image_decodes_through_spill(self):
        gif=(HERE/'fixtures/image.gif').read_bytes();half=len(gif)//2
        body=b'%x\r\n'%half+gif[:half]+b'\r\n'+b'%x\r\n'%(len(gif)-half)+gif[half:]+b'\r\n0\r\n\r\n'
        server=OneHTTP(b'HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n'+body)
        try:
            url=(server.url+'/chunked.gif').encode();self.lib.ew_parse(b'<img src="'+url+b'">',b'http://host/');self.lib.ew_images_load()
            self.assertGreaterEqual(self.lib.ew_image_lookup(url,None,None),0)
        finally:server.close()
    def test_short_sized_image_body_fails_cleanly(self):
        gif=(HERE/'fixtures/image.gif').read_bytes()
        server=OneHTTP(b'HTTP/1.0 200 OK\r\nContent-Length: '+str(len(gif)+50).encode()+b'\r\n\r\n'+gif)
        try:
            url=(server.url+'/short.gif').encode();self.lib.ew_parse(b'<img src="'+url+b'">',b'http://host/');self.lib.ew_images_load()
            self.assertLess(self.lib.ew_image_lookup(url,None,None),0)
        finally:server.close()
    def test_image_allocation_failure_reports_memory(self):
        gif=(HERE/'fixtures/image.gif').read_bytes()
        server=OneHTTP(b'HTTP/1.0 200 OK\r\nContent-Length: '+str(len(gif)).encode()+b'\r\n\r\n'+gif)
        try:
            url=(server.url+'/nomem.gif').encode();self.lib.ew_parse(b'<img src="'+url+b'">',b'http://host/')
            self.lib.qa_allocator_reset(2);self.lib.ew_images_load();self.lib.qa_allocator_reset(0)
            self.assertLess(self.lib.ew_image_lookup(url,None,None),0)
            self.assertIn(b'memory',self.lib.ew_image_document_error())
        finally:server.close()

    def test_sized_image_allocation_can_retry_after_connection_closes(self):
        gif=(HERE/'fixtures/image.gif').read_bytes()
        # First allocation stores URLs; fail the direct compressed buffer once.
        url,before,mid,after=self.paused_image(b'HTTP/1.0 200 OK\r\nContent-Length: '+str(len(gif)).encode()+b'\r\n\r\n',gif[:10],gif[10:],fail_once=2)
        self.assertGreaterEqual(self.lib.ew_image_lookup(url,None,None),0)
        self.assertEqual(len(mid-before),1)
        self.assertEqual(after,before)

    def test_empty_image_response_is_safe_and_next_image_still_loads(self):
        gif=(HERE/'fixtures/image.gif').read_bytes()
        server=OneHTTP([b'HTTP/1.0 204 No Content\r\n\r\n',b'HTTP/1.0 200 OK\r\nContent-Length: '+str(len(gif)).encode()+b'\r\n\r\n'+gif])
        spills=lambda:set(pathlib.Path('/tmp').glob(f'ei{os.getpid()&65535:04x}*.gif'))
        before=spills()
        try:
            missing=(server.url+'/empty.gif').encode();valid=(server.url+'/valid.gif').encode()
            self.lib.ew_parse(b'<img src="'+missing+b'"><img src="'+valid+b'">',b'http://host/')
            self.lib.ew_images_load()
            self.assertLess(self.lib.ew_image_lookup(missing,None,None),0)
            self.assertGreaterEqual(self.lib.ew_image_lookup(valid,None,None),0)
        finally:server.close()
        self.assertEqual(len(server.requests),2)
        self.assertEqual(spills(),before)

if __name__=='__main__':unittest.main()
