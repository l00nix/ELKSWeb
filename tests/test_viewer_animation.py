"""Scaling and clipping the FrogFind blink must never repaint the whole viewer."""
import pathlib, subprocess, tempfile, unittest

ROOT=pathlib.Path(__file__).resolve().parents[1]

class AnimatedViewer(unittest.TestCase):
    def test_incremental_equals_full_repaint_while_fitted_zoomed_and_panned(self):
        with tempfile.TemporaryDirectory() as d:
            exe=pathlib.Path(d)/'viewer'
            sources=[ROOT/'src'/(s+'.c') for s in ('html','url','net','images','memory')]
            sources += [ROOT/p for p in ('font/font.c','font/body_font.c','image/gif.c',
                                     'image/dimensions.c','tests/qa_anim_dirty.c')]
            subprocess.run(['cc','-DELKSWEB_NANOX','-DEW_HOST_TEST','-Dgettimeofday=qa_test_time',
                            '-I'+str(ROOT/'platform'),'-I'+str(ROOT/'src'),*sources,'-o',exe],check=True)
            for zoom in ('0','1','2'):
                with self.subTest(zoom=zoom):
                    subprocess.run([exe,ROOT/'tests/fixtures/frogfind/frog.gif',zoom],check=True,timeout=5)
