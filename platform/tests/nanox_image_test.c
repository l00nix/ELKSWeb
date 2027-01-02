/* Exercise scaled GIF drawing through the real Nano-X row implementation.
 * Pixel correctness (including scaling phase) has a separate independent
 * coverage oracle in tests/test_pixels_scaling.py. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <nano-X.h>
#include "../../src/images.c"

struct ew_document ew_doc;
static unsigned bitmaps, fills, pixels;
static unsigned char source[80*80], cover[80*80];
static GR_COLOR frame[8][640], ink, bg;
static int usebg;
static const GR_COLOR expected[16]={
            GR_RGB(0,0,0),GR_RGB(0,0,170),GR_RGB(0,170,0),GR_RGB(0,170,170),
            GR_RGB(170,0,0),GR_RGB(170,0,170),GR_RGB(170,85,0),GR_RGB(170,170,170),
            GR_RGB(85,85,85),GR_RGB(85,85,255),GR_RGB(85,255,85),GR_RGB(85,255,255),
            GR_RGB(255,85,85),GR_RGB(255,85,255),GR_RGB(255,255,85),GR_RGB(255,255,255)
        };

static int verify_colors;

void GrSetGCForeground(GR_GC_ID gc, GR_COLOR color)
{ (void)gc; ink=color; }
void GrSetGCBackground(GR_GC_ID gc, GR_COLOR color)
{ (void)gc; bg=color; }
void GrSetGCUseBackground(GR_GC_ID gc, GR_BOOL use)
{ (void)gc; usebg=use; }
void GrFillRect(GR_DRAW_ID id, GR_GC_ID gc, GR_COORD x, GR_COORD y,
                GR_SIZE w, GR_SIZE h)
{
    int col, row;
    (void)id; (void)gc; ++fills;
    if (verify_colors) {
        assert(x>=0 && x+w<=640 && y>=40 && y+h<=48);
        for(row=y;row<y+h;++row) for(col=x;col<x+w;++col)
            frame[row-40][col]=ink;
    }
}
void GrBitmap(GR_DRAW_ID id, GR_GC_ID gc, GR_COORD x, GR_COORD y,
              GR_SIZE w, GR_SIZE h, GR_BITMAP *bitmap)
{
    int col, row, stride=(w+15)/16;
    (void)id; (void)gc;
    assert(x>=0 && x+w<=640 && y>=32 && y+h<=180);
    assert(h==1);
    ++bitmaps;
    for(row=0;row<h;++row) for(col=0;col<w;++col)
        if(bitmap[row*stride+col/16] & (0x8000U>>(col&15))) {
            ++pixels;
            if (verify_colors) frame[y+row-40][x+col]=ink;
        } else if(usebg && verify_colors) frame[y+row-40][x+col]=bg;
}

static void color_requests(void)
{
    unsigned char line[320], mask[80];
    int i, y;
    ew_color=1;
    ew_clip(640,40,48);
    verify_colors=1;
    memset(line,0x12,sizeof(line));
    memset(mask,0xff,sizeof(mask));
    mask[40]=0x7f; /* First pixel after the 320-pixel split is transparent. */
    memset(frame,0,sizeof(frame));
    fills=bitmaps=0;
    ew_row4(1,40,line,mask,639);
    assert(fills==0 && bitmaps==4);
    for(i=1;i<640;++i) {
        GR_COLOR expected=i==321 ? 0 : (i&1) ? GR_RGB(0,170,0) : GR_RGB(0,0,170);
        assert(frame[0][i]==expected);
    }
    memset(frame,0,sizeof(frame));
    fills=bitmaps=0;
    ew_row4(1,41,line,NULL,639);
    assert(fills==0 && bitmaps==2 && !usebg);
    for(i=1;i<640;++i)
        assert(frame[1][i]==((i&1) ? GR_RGB(0,170,0) : GR_RGB(0,0,170)));
    /* Every colour, odd-phase input across both chunks, rows clipped.
     * Opaque first background may be overwritten by later COPY masks. */
    for(i=0;i<320;++i)line[i]=(unsigned char)(((2*i)&15)<<4 | ((2*i+1)&15));
    memset(frame,0,sizeof(frame));fills=bitmaps=0;
    ew_nanox_rows4(1,40,line,639,4);
    assert(fills==0 && bitmaps==120 && !usebg);
    for(y=0;y<4;++y) for(i=1;i<640;++i) {
        int index=i&15;
        assert(frame[y][i]==expected[index]);
    }
    memset(line,0x11,160);
    memset(line+160,0x22,160);
    fills=bitmaps=0;
    ew_nanox_rows4(0,42,line,640,12); /* Clipped to six visible rows. */
    assert(fills==2 && bitmaps==0);
    for(y=2;y<8;++y) for(i=0;i<640;++i)
        assert(frame[y][i]==(i<320 ? GR_RGB(0,0,170) : GR_RGB(0,170,0)));
    puts("Colour GIF requests: 639 alternating pixels use 4 bitmaps; six clipped identical rows use 2 rectangles");
}

static void color_oracle(void)
{
    unsigned char line[321], mask[80];
    unsigned seed=29, i, trial;
    int x, w, y, rows, visible, opaque, clip;
    ew_color=1;
    verify_colors=1;
    for(trial=0;trial<240;++trial) {
        seed=seed*25173U+13849U;
        x=(seed>>4)&31; y=40+(seed&3);
        w=1+(seed%640U); if(x+w>640)w=640-x;
        rows=1+(trial%7); opaque=trial&1;
        clip=(trial%4)?640:320+(trial%200);
        ew_clip(clip,40,48);
        for(i=0;i<sizeof(line);++i){seed=seed*25173U+13849U;line[i]=(unsigned char)(seed>>4);}
        for(i=0;i<sizeof(mask);++i){seed=seed*25173U+13849U; mask[i]=(unsigned char)(seed>>4);}
        if (trial%3==0) for(i=0;i<sizeof(line);++i)line[i]=0x12;
        for(i=0;i<640*8U;++i)frame[i/640][i%640]=GR_RGB(14,23,37);
        if(opaque)ew_nanox_rows4(x,y,line,w,rows);
        else {rows=1;ew_row4(x,y,line,mask,w);}
        visible=w;if(x+visible>clip)visible=clip-x;
        if(y+rows>48)rows=48-y;
        for(i=0;i<640*8U;++i){
            int row=i/640+40,col=i%640;
            GR_COLOR want=GR_RGB(14,23,37);
            if(row>=y&&row<y+rows&&col>=x&&col<x+visible){
                unsigned n=col-x,phase=n+(x&1);
                if(opaque || (mask[n/8]&(128U>>(n&7)))){
                    int ink=(line[phase/2]>>((phase&1)?0:4))&15;
                    want=expected[ink];
                }
            }
            assert(frame[row-40][col]==want);
        }
        assert(!usebg);
    }
    puts("240 colour mask oracle cases; odd source phase, clipping, sparse/dense, repeated and transparent rows");
}

int main(void)
{
    struct ew_run run;
    unsigned i, expected, cases=0;
    int inverse, transparent, strip, enlarged;
    memset(&run,0,sizeof(run));
    run.kind=EW_RUN_IMAGE;
    image_count=1;
    images[0].height=80;
    images[0].pixels=source;
    ew_screen_width=640; ew_screen_height=200; ew_pixel_aspect=2; ew_color=0;
    ew_clip(640,32,180);
    for(enlarged=0;enlarged<2;++enlarged) {
        images[0].width=enlarged ? 160 : 640;
        images[0].stride=images[0].width/8;
        run.n=320; run.w=40;
        for(i=0;i<sizeof(source);++i) { source[i]=i&1 ? 0x33 : 0xcc; cover[i]=0xf0; }
        for(transparent=0;transparent<2;++transparent)
        for(inverse=0;inverse<2;++inverse)
        for(strip=0;strip<2;++strip) {
            images[0].opacity=transparent ? cover : NULL;
            fills=bitmaps=pixels=0;
            ew_image_draw(&run,160,40,strip ? 70 : 32,180,inverse);
            expected=strip ? 10 : 40;
            assert(!fills); /* No per-pixel drawing requests. */
            assert(bitmaps>0 && bitmaps<=2*expected);
            if(!transparent) assert(pixels==320*expected);
            ++cases;
        }
    }
    printf("Nano-X scaled GIF requests: %u cases; 320x40 opaque redraw <=80 bitmaps, 0 pixel fills\n",cases);
    color_requests();
    color_oracle();
    return 0;
}
