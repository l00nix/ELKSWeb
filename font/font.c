/* Native fixed bitmap fonts. Runtime GPL-2.0-or-later; glyphs public domain. */
#include "font.h"
#include "../platform/elks_platform.h"
#include "fixed_data.h"
int ew_face_height(int size) { return size==0 ? EW_SMALL_HEIGHT : size==2 ? EW_LARGE_HEIGHT : EW_BODY_HEIGHT; }
int ew_face_advance(int bold,int size) { return size==2 || (size==0 && bold) ? 7 : 6; }
int ew_face_width(const char EW_FONT_FAR *s,unsigned n,int bold,int size) {
    unsigned width=0,advance=ew_face_advance(bold,size);
    while(n-- && *s++) { if(width>32767U-advance)return 32767; width+=advance; }
    return width;
}
void ew_face_draw(int x,int y,unsigned char c,int fg,int bg,int bold,int italic,int size) {
    unsigned index=size ? (size==2 ? 3 : 1)+!!bold : 0;
    int height=ew_face_height(size),advance=ew_face_advance(bold,size);
    const unsigned char *glyph;
#ifndef ELKSWEB_NANOX
    int row,col,skew;
    unsigned char bits, color_line[4];
#endif
    if(x < -10 || x>=EW_SCREEN_WIDTH || y<=-height || y>=EW_SCREEN_HEIGHT)return;
    if(c==160)c=' ';
    if(c<32 || c>126)c='?';
    glyph=faces[index]+(c-32)*height;
#ifdef ELKSWEB_NANOX
    ew_nanox_glyph(x,y,glyph,advance,height,fg,bg,size==0 && bold,italic);
#else
    if(bg>=0)ew_fillrect(x,y,advance,height,bg);
    /* Direct Tandy/PCjr mode is the 320-pixel packed color backend.
     * Leave the newer planar EGA/VGA color raster unchanged. */
    if (ew_color && ew_screen_width==320) {
        bits=(unsigned char)((fg&15)*17U);
        color_line[0]=color_line[1]=color_line[2]=color_line[3]=bits;
    }
    for(row=0;row<height;row++) {
        bits=glyph[row]; if(size==0 && bold)bits|=bits>>1;
        skew=italic ? (height-1-row)/6 : 0;
        if (!ew_color) {
            if (bits) ew_row1(x+skew,y+row,&bits,&bits,0,advance,!fg);
            continue;
        }
        if (ew_screen_width==320) {
            int left=x+skew,width=advance;
            /* Align the repeated RGBI nibble at either destination parity;
             * ew_row4 takes a zero-origin opacity mask. */
            if (left<0) {
                if (left<=-width) continue;
                bits<<=-left; width+=left; left=0;
            }
            if (bits) ew_row4(left,y+row,color_line,&bits,width);
        } else {
            for(col=0;col<advance;col++,bits<<=1)
                if(bits&128)ew_pixel(x+col+skew,y+row,fg);
        }
    }
#endif
}
#ifndef ELKSWEB_NANOX
/* Monochrome page text has one ink color. Form up to eight glyphs'
 * opacity in a bounded packed row, so adjacent glyphs share byte writes.
 * Fixed advances and per-row italic shift match ew_face_draw exactly. */
int ew_face_draw_run(int x,int y,const char EW_FONT_FAR *s,unsigned n,
                     int fg,int bold,int italic,int size) {
    const unsigned char *glyphs[8];
    unsigned index=size ? (size==2 ? 3 : 1)+!!bold : 0;
    int height=ew_face_height(size),advance=ew_face_advance(bold,size);
    unsigned count,i,off,phase,at;
    int row,skew;
    unsigned char bits,mask[7],ink,c;
    while(n) {
        count=n>8 ? 8 : n;
        for(i=0;i<count;i++) {
            c=(unsigned char)*s++;
            if(c==160)c=' ';
            if(c<32||c>126)c='?';
            glyphs[i]=faces[index]+(c-32)*height;
        }
        if(x>=-58 && x<EW_SCREEN_WIDTH && y>-height && y<EW_SCREEN_HEIGHT) {
            for(row=0;row<height;row++) {
                for(i=0;i<sizeof(mask);i++)mask[i]=0;
                off=0;ink=0;
                for(i=0;i<count;i++,off+=advance) {
                    bits=glyphs[i][row];
                    if(size==0&&bold)bits|=bits>>1;
                    bits&=(unsigned char)(255U<<(8-advance));
                    if(!bits)continue;
                    ink|=bits;
                    phase=off&7;at=off>>3;
                    mask[at]|=bits>>phase;
                    if(phase+advance>8)
                        mask[at+1]|=(unsigned char)(bits<<(8-phase));
                }
                skew=italic ? (height-1-row)/6 : 0;
                if(ink)ew_row1(x+skew,y+row,mask,mask,0,count*advance,!fg);
            }
        }
        x+=count*advance;n-=count;
    }
    return x;
}
#endif
int ew_font_char_width(unsigned char c,int bold) { (void)c;return ew_face_advance(bold,2); }
int ew_font_height(int bold) { (void)bold;return EW_LARGE_HEIGHT; }
int ew_font_width(const char EW_FONT_FAR *s,unsigned n,int bold) {return ew_face_width(s,n,bold,2);}
void ew_font_draw(int x,int y,unsigned char c,int fg,int bg,int bold) {ew_face_draw(x,y,c,fg,bg,bold,0,2);}
void ew_font_draw_italic(int x,int y,unsigned char c,int fg,int bg,int bold) {ew_face_draw(x,y,c,fg,bg,bold,1,2);}
