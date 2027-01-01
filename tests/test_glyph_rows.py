"""Pixel oracle for native fixed-font drawing with the real packed raster.

The existing simulated platform test supplies an ordinary RAM framebuffer.
No physical video reservation or BIOS is overridden on an actual machine.
"""
import pathlib
import subprocess
import tempfile
import unittest
from test_video_modes import HEADER, SOURCE

ROOT=pathlib.Path(__file__).resolve().parents[1]
TEST=r'''
#include "FONT"
static void glyph_pixel(int x,int y,int color) {
    unsigned off,keep;
    if(x<0||x>=ew_screen_width||y<0||y>=ew_screen_height||
        x>=oracle_right||y<oracle_top||y>=oracle_bottom)return;
    if(!ew_color){oracle_pixel(x,y,color,ew_screen_height);return;}
    off=((unsigned)y%4)*8192+((unsigned)y/4)*160+(unsigned)x/2;
    keep=x&1?0xf0:0x0f;
    expected[off]=(expected[off]&keep)|((color&15)<<(x&1?0:4));
}
static void glyph_oracle(int x,int y,unsigned char c,int fg,int bg,int bold,int italic,int size) {
    int advance=size==2||(size==0&&bold)?7:6;
    int height=size==0?10:size==2?14:13, row,col;
    unsigned index=size?(size==2?3:1)+!!bold:0;
    const unsigned char *glyph;
    if(x < -10 || x>=ew_screen_width || y<=-height||y>=ew_screen_height)return;
    if(c==160)c=' ';
    if(c<32||c>126)c='?';
    glyph=faces[index]+(c-32)*height;
    if(bg>=0)for(row=0;row<height;row++)for(col=0;col<advance;col++)glyph_pixel(x+col,y+row,bg);
    for(row=0;row<height;row++){
        unsigned char bits=glyph[row];
        if(size==0&&bold)bits|=bits>>1;
        for(col=0;col<advance;col++)
            if(bits&(0x80>>col))glyph_pixel(x+col+(italic?(height-1-row)/6:0),y+row,fg);
    }
}
int main(int argc,char **argv) {
    int p,c,size,bold,italic,fg,bg,i,x,y;
    unsigned char *frame;
    static const int xs[]={-11,-10,-7,-4,-1,0,1,17,31,306,309,310,318,319,320};
    static const int ys[]={-15,-14,-9,-2,0,1,10,18,36,39,79,187,193,199,200};
    unsigned long cases=0;
    assert(argc==2);setup();
    if(!strcmp(argv[1],"color")) {adapter=0;reserved_segment=0x9800;assert(!ew_platform_init("tandy"));frame=test_planar;}
    else {assert(!ew_platform_init("cga"));frame=test_cga;}
    for(i=0;i<65536;i++)frame[i]=(unsigned char)(i*31+(i>>8)*13+0xa5);
    memcpy(expected,frame,65536);
    for(size=0;size<3;size++)for(bold=0;bold<2;bold++)for(italic=0;italic<2;italic++)
      for(c=0;c<256;c++)for(p=0;p<(int)(sizeof(xs)/sizeof(xs[0]));p++) {
        x=xs[p];
        if(!ew_color&&x>306)x+=320;
        y=ys[(p+c+size)%15];
        fg=ew_color?(c+p+size+bold*4)&15:(c+p)&1;
        bg=(c+p+italic)%3==0?-1:ew_color?(15-fg)&15:1-fg;
        oracle_right=p%3==0?ew_screen_width:p%3==1?ew_screen_width-(ew_color?8:16):ew_screen_width/2;
        oracle_top=p%4==0?20:0;
        oracle_bottom=p%4==1?189:p%4==2?40:200;
        ew_clip(oracle_right,oracle_top,oracle_bottom);
        ew_face_draw(x,y,(unsigned char)c,fg,bg,bold,italic,size);
        glyph_oracle(x,y,(unsigned char)c,fg,bg,bold,italic,size);
        assert(!memcmp(frame,expected,65536));
        ++cases;
      }
    if(ew_color) {
        int width,mask,xp,j,pos;unsigned char line[4],opaque;
        unsigned long rows=0;
        for(width=1;width<=7;width++)for(mask=0;mask<256;mask++)for(xp=0;xp<4;xp++){
            x=xp<2?16+xp:318+(xp&1);y=(mask+width*3)%200;
            oracle_right=xp==2?319:320;oracle_top=0;oracle_bottom=200;
            ew_clip(oracle_right,0,200);
            for(j=0;j<4;j++)line[j]=(unsigned char)(mask*19+j*37+width);
            opaque=(unsigned char)mask;
            ew_row4(x,y,line,&opaque,width);
            for(j=0;j<width;j++)if(opaque&(0x80>>j)){
                pos=j+(x&1);
                glyph_pixel(x+j,y,pos&1?line[pos/2]&15:line[pos/2]>>4);
            }
            assert(!memcmp(frame,expected,65536));rows++;
        }
        printf("%lu independent short masked rows identical\n",rows);
    }
    if(!ew_color){
        static const int starts[]={-73,-58,-57,-56,-11,-7,-1,0,1,7,17,603,621,639,640};
        unsigned char text[35];unsigned long runs=0;
        int length,j;
        for(size=0;size<3;size++)for(bold=0;bold<2;bold++)for(italic=0;italic<2;italic++)
          for(length=1;length<=35;length++)for(p=0;p<15;p++){
            x=starts[p];y=ys[(p+length+size)%15];
            fg=(p+length)&1;
            oracle_right=p%3==0?640:p%3==1?624:311;
            oracle_top=p%4==0?20:0;oracle_bottom=p%4==1?189:p%4==2?40:200;
            ew_clip(oracle_right,oracle_top,oracle_bottom);
            for(j=0;j<length;j++)text[j]=(unsigned char)(length*37+j*29+p);
            assert(ew_face_draw_run(x,y,(const char *)text,length,fg,bold,italic,size)==
                   x+length*ew_face_advance(bold,size));
            for(j=0;j<length;j++)glyph_oracle(x+j*ew_face_advance(bold,size),y,text[j],fg,-1,bold,italic,size);
            assert(!memcmp(frame,expected,65536));runs++;
          }
        printf("%lu packed monochrome runs identical\n",runs);
    }
    ew_platform_shutdown();restored();
    printf("%lu glyph cases identical\n",cases);
    return 0;
}
'''
class GlyphRows(unittest.TestCase):
    def test_color_and_mono_glyph_rows(self):
        with tempfile.TemporaryDirectory(prefix='ew-glyph-') as t:
            p=pathlib.Path(t)
            (p/'platform_test.h').write_text(HEADER)
            (p/'glyph.c').write_text('#define main existing_test_main\n'+
                SOURCE.replace('DRIVER',str(ROOT/'platform/elks_platform.c'))+
                '\n#undef main\n'+TEST.replace('FONT',str(ROOT/'font/font.c')))
            exe=p/'glyph'
            subprocess.run(['cc','-std=c99','-Wall','-Wextra','-O2','-DEW_PLATFORM_TEST',
                '-I'+str(p),'-I'+str(ROOT/'platform'),str(p/'glyph.c'),
                str(ROOT/'platform/elks_keys.c'),'-o',str(exe)],check=True,capture_output=True)
            for mode in ['color','mono']:
                r=subprocess.run([str(exe),mode],capture_output=True,text=True,timeout=30)
                self.assertEqual(r.returncode,0,r.stdout+r.stderr)
                self.assertIn('46080 glyph cases identical',r.stdout)
                if mode=='color':self.assertIn('7168 independent short masked rows identical',r.stdout)
                else:self.assertIn('6300 packed monochrome runs identical',r.stdout)
if __name__=='__main__':unittest.main()
