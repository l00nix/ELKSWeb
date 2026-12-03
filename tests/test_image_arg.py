"""Exercise the real argv, image-source and viewer key paths in a fresh process."""
import pathlib
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]


class LocalImage(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()
        cls.dir = pathlib.Path(cls.tmp.name)
        runner = cls.dir / 'run.c'
        runner.write_text('int qa_unused_repaint_main(int,char **);\n'
                          'int main(int n,char **v){return qa_unused_repaint_main(n,v);}')
        cls.exe = cls.dir / 'webnx'
        src = [ROOT/'src'/(n+'.c') for n in ('html','url','net','images','memory')]
        src += [ROOT/n for n in ('font/font.c','font/body_font.c','image/gif.c',
                                  'image/dimensions.c','tests/qa_repaint_shim.c')]
        subprocess.run(['cc','-DELKSWEB_NANOX','-DEW_HOST_TEST','-DEW_TEST_IMAGE_ARG',
                        '-DEW_TEST_IMAGE_HELPERS','-I'+str(ROOT/'platform'),'-I'+str(ROOT/'src'),
                        *src,runner,'-o',cls.exe],check=True)

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def launch(self, name):
        return subprocess.run([self.exe,name],cwd=self.dir,text=True,capture_output=True,timeout=4)

    def test_literal_relative_name_is_never_rewritten_or_unlinked(self):
        name = 'Moon #2.GiF'
        original = (ROOT/'tests/fixtures/image.gif').read_bytes()
        (self.dir/'nested').mkdir(exist_ok=True)
        path = self.dir/name
        path.write_bytes(original)
        r = self.launch('nested/../'+name)
        self.assertEqual(r.returncode,0,r.stderr)
        self.assertIn('caption='+name,r.stdout)
        self.assertEqual(path.read_bytes(),original)

    def test_missing_bad_and_unopenable_inputs_exit(self):
        for name, data in [('missing.gif',None),('empty.gif',b''),('bad.gif',b'not a GIF')]:
            if data is not None: (self.dir/name).write_bytes(data)
            r = self.launch(name)
            self.assertEqual(r.returncode,1,r.stderr)
            self.assertIn(name,r.stderr)
        self.assertEqual(self.launch('x'*1000+'.png').returncode,1)

    def test_png_without_helper_names_the_executable(self):
        (self.dir/'color.png').write_bytes((ROOT/'tests/fixtures/direct.png').read_bytes())
        r = self.launch('color.png')
        self.assertEqual(r.returncode,1)
        self.assertIn('/lib/web/pngdecode',r.stderr)

    def test_bmp_and_pcx_missing_helper_exit_with_install_hint(self):
        for name,header in [('pixel.BMP',b'BM'),('image.pcx',b'\x0a\x05\x01\x08')]:
            (self.dir/name).write_bytes(header+b'\0'*128)
            r = self.launch(name)
            self.assertEqual(r.returncode,1)
            self.assertIn('/lib/web/stilldecode',r.stderr)

    def test_large_local_image_uses_helper_not_page_cache_limit(self):
        name = 'large.BMP'
        path = self.dir/name
        with path.open('wb') as f:
            f.write(b'BM')
            f.truncate(921654)
        result = self.launch(name)
        self.assertEqual(result.returncode, 1)
        self.assertIn('/lib/web/stilldecode', result.stderr)
        with path.open('r+b') as f:
            f.truncate(7*1024*1024+1)
        result = self.launch(name)
        self.assertEqual(result.returncode, 1)
        self.assertIn('exceeds size limit', result.stderr)

    def test_html_still_opens_as_browser(self):
        (self.dir/'file.htm').write_text('<title>Hello</title>hello')
        r = self.launch('file.htm')
        self.assertEqual(r.returncode,0,r.stderr)
        self.assertIn('caption=(browser)',r.stdout)
