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
static GR_COLOR foreground;
static GR_COLOR screen[200][640], reference[200][640], scratch[200][640];
static unsigned requested, copies, released, draft_fills, window_fills;
static int scratch_w,scratch_h,shown_rows,frame_left,frame_top,frame_width;
static unsigned heap_left=12*1024;

#define TEST_WINDOW 12
#define TEST_PIXMAP 17
int GrOpen(void) { return 0; }
void GrClose(void) {}
void GrGetScreenInfo(GR_SCREEN_INFO *info) {
    info->cols=640; info->rows=200; info->bpp=4; info->planes=4; info->ncolors=16;
}
GR_WINDOW_ID GrNewWindowEx(GR_WM_PROPS props,const char *title,GR_WINDOW_ID parent,
                          GR_COORD x,GR_COORD y,GR_SIZE w,GR_SIZE h,GR_COLOR bg) {
    (void)props; (void)title; (void)parent; (void)x; (void)y; (void)w; (void)h; (void)bg;
    return TEST_WINDOW;
}
GR_GC_ID GrNewGC(void) { return 19; }
void GrSetGCUseBackground(GR_GC_ID gc,GR_BOOL on) { (void)gc; assert(!on); }
void GrMapWindow(GR_WINDOW_ID win) { assert(win==TEST_WINDOW); }
void GrSelectEvents(GR_WINDOW_ID win,GR_EVENT_MASK mask) { (void)mask; assert(win==TEST_WINDOW); }
void GrSetFocus(GR_WINDOW_ID win) { assert(win==TEST_WINDOW); }

GR_WINDOW_ID GrNewPixmapEx(GR_SIZE w,GR_SIZE h,int format,void *buf) {
    unsigned bytes=(((unsigned)w+7)/8)*4*(unsigned)h;
    ++requested;
    assert(!scratch_w && !format && !buf && w==frame_width && h>0);
    assert(bytes<=12*1024);
    if(bytes>heap_left) return 0;
    scratch_w=w; scratch_h=h;
    memset(scratch,0x10,sizeof(scratch));
    return TEST_PIXMAP;
}
void GrDestroyWindow(GR_WINDOW_ID win) {
    assert(win==TEST_PIXMAP && scratch_w);
    scratch_w=scratch_h=0;
    ++released;
}
void GrCopyArea(GR_DRAW_ID win,GR_GC_ID gc,GR_COORD x,GR_COORD y,GR_SIZE w,GR_SIZE h,
                GR_DRAW_ID src,GR_COORD sx,GR_COORD sy,int op) {
    int row;
    (void)gc;
    assert(win==TEST_WINDOW && src==TEST_PIXMAP && op==MWROP_COPY);
    assert(!sx && !sy && x==frame_left && y==frame_top+shown_rows);
    assert(w==scratch_w && h>0 && h<=scratch_h && y+h<=200);
    for(row=0;row<h;++row) memcpy(screen[y+row]+x,scratch[row],w*sizeof(GR_COLOR));
    shown_rows+=h;
    ++copies;
}

void GrSetGCForeground(GR_GC_ID gc, GR_COLOR color)
{ (void)gc; foreground=color; }
void GrFillRect(GR_DRAW_ID id, GR_GC_ID gc, GR_COORD x, GR_COORD y,
                GR_SIZE w, GR_SIZE h)
{
    int row,col;
    GR_COLOR (*dest)[640]=screen;
    (void)gc;
    assert(x>=0 && y>=0 && w>0 && h>0 && x+w<=640 && y+h<=200);
    if(id==TEST_PIXMAP) {
        assert(x+w<=scratch_w && y+h<=scratch_h);
        ++draft_fills;
        dest=scratch;
    } else {
        assert(id==TEST_WINDOW);
        ++window_fills;
    }
    for(row=y;row<y+h;++row) for(col=x;col<x+w;++col) dest[row][col]=foreground;
    ++fills;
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
        if(bitmap[row*stride+col/16] & (0x8000U>>(col&15))) ++pixels;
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
            ew_image_draw(&run,160,40,640,strip ? 70 : 32,180,inverse,0,0);
            expected=strip ? 10 : 40;
            assert(!fills); /* No per-pixel drawing requests. */
            assert(bitmaps>0 && bitmaps<=2*expected);
            if(!transparent) assert(pixels==320*expected);
            ++cases;
        }
    }
    printf("Nano-X scaled GIF requests: %u cases; 320x40 opaque redraw <=80 bitmaps, 0 pixel fills\n",cases);
    /* Compare buffered presentation to the direct path on every pixel, with
     * opaque/transparent frames, odd width/position, viewport clipping, and
     * a deliberate allocation denial. The visible transport may only copy. */
    assert(!ew_platform_init(NULL));
    images[0].width=83; images[0].height=80; images[0].stride=42; images[0].depth=4;
    for (i=0;i<sizeof(source);++i) { source[i]=i*7; cover[i]=0xaa^(i&1 ? 0xff : 0); }
    for (transparent=0;transparent<2;++transparent) {
        images[0].opacity=transparent ? cover : NULL;
        for (strip=0;strip<2;++strip) {
            run.n=strip ? 211 : 539;
            run.w=strip ? 41 : 113;
            frame_left=103; frame_top=strip ? 70 : 32;
            frame_width=strip ? 211 : 521;
            ew_clip(624,frame_top,180);
            heap_left=0; requested=copies=released=draft_fills=window_fills=shown_rows=0;
            memset(screen,0xfe,sizeof(screen));
            ew_image_draw(&run,103,strip ? 50 : 23,624,frame_top,180,15,8,1);
            assert(requested==(strip ? 1 : 3) && !copies && !released && !draft_fills && window_fills>0);
            memcpy(reference,screen,sizeof(screen));
            heap_left=12*1024; requested=copies=released=draft_fills=window_fills=shown_rows=0;
            memset(screen,0xfe,sizeof(screen));
            ew_image_draw(&run,103,strip ? 50 : 23,624,frame_top,180,15,8,1);
            assert(requested==1 && released==1 && draft_fills>0 && !window_fills);
            assert(copies==(strip ? 1 : 3));
            assert(shown_rows==(strip ? 21 : 104));
            assert(!memcmp(reference,screen,sizeof(screen)));
            if (!strip) {
                heap_left=4096; requested=copies=released=draft_fills=window_fills=shown_rows=0;
                memset(screen,0xfe,sizeof(screen));
                ew_image_draw(&run,103,23,624,frame_top,180,15,8,1);
                assert(requested==3 && released==1 && copies==10 && shown_rows==104);
                assert(draft_fills>0 && !window_fills);
                assert(!memcmp(reference,screen,sizeof(screen)));
            }
        }
    }
    puts("Nano-X GIF staging: 211x21 in one copy, 521x104 in three (ten with 4 KiB); fallback matches");
    return 0;
}
