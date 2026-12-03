/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Optional WebNX bitmap preview helper. stdin: original file; stdout: WXR1.
 * Stage only the downsampled raster. In particular 8-bit PCX supplies its
 * palette after the picture, and BMP scanlines usually arrive upside down. */
#include <unistd.h>
#include <string.h>
#include <stdlib.h>
#include "rgbi.h"
#include <errno.h>

typedef unsigned char byte;
#define DIM 1024
#define PW 160
#define PH 100
static byte inbuf[512], row[DIM*4], pixels[PW*PH], pal[256];
static unsigned ix, end, w,h,pw,ph, sx[PW], sy[PH];
static unsigned long consumed;
static enum rgbi_mode dither;
static byte preview_rgb[PW * 3];

static int getbyte(void)
{
    int n;
    if(ix==end) {
        do n=read(0,inbuf,sizeof(inbuf)); while(n<0 && errno==EINTR);
        if(n<=0) return n==0 ? -1 : -2;
        ix=0; end=n;
    }
    ++consumed;
    return inbuf[ix++];
}
static int fill(byte *p, unsigned n)
{
    int v;
    while(n--) {
        v=getbyte();
        if(v<0) return 0;
        *p++=(byte)v;
    }
    return 1;
}
static int skip(unsigned long n)
{
    while(n--) if(getbyte()<0) return 0;
    return 1;
}
static unsigned u16(const byte *p) { return p[0] | ((unsigned)p[1]<<8); }
static unsigned long u32(const byte *p)
{ return u16(p) | ((unsigned long)u16(p+2)<<16); }

static int setup(unsigned long width,unsigned long height)
{
    unsigned i;
    if(!width || width>DIM || !height || height>DIM) return 0;
    w=(unsigned)width; h=(unsigned)height;
    pw=w; ph=h;
    if(w>PW || h>PH) {
        if((unsigned long)w*PH >= (unsigned long)h*PW) {
            pw=PW; ph=(unsigned)((unsigned long)h*PW/w);
        } else {
            ph=PH; pw=(unsigned)((unsigned long)w*PH/h);
        }
        if(!pw) pw=1;
        if(!ph) ph=1;
    }
    if(dither && !rgbi_begin(pw,dither)) return 0;
    /* Precompute source positions; no division inside the pixel loops. */
    for(i=0;i<pw;++i) sx[i]=(unsigned)((unsigned long)i*w/pw);
    for(i=0;i<ph;++i) sy[i]=(unsigned)((unsigned long)i*h/ph);
    return 1;
}

/* Six-bit input channels keep the weighted RGB distance in a 16-bit word.
 * Index six is the brown exception, not dark yellow. */
static const byte rgb[16][3] = {
  {0,0,0},{0,0,42},{0,42,0},{0,42,42},{42,0,0},{42,0,42},{42,21,0},{42,42,42},
  {21,21,21},{21,21,63},{21,63,21},{21,63,63},{63,21,21},{63,21,63},{63,63,21},{63,63,63}
};
static byte nearest(byte r, byte g, byte b)
{
    unsigned i,best=0,least=65535U,d;
    int dr,dg,db;
    for(i=0;i<16;++i) {
        dr=(r>>2)-rgb[i][0]; dg=(g>>2)-rgb[i][1]; db=(b>>2)-rgb[i][2];
        d=(unsigned)(dr*dr)*2U+(unsigned)(dg*dg)*4U+(unsigned)(db*db);
        if(d<least) { best=i; least=d; if(!d) break; }
    }
    return (byte)best;
}
static void rle8row(unsigned y, int *dy)
{
    unsigned i;
    if(*dy>=0 && sy[*dy]==h-1-y) {
        for(i=0;i<pw;++i) pixels[(unsigned)*dy*pw+i]=pal[row[sx[i]]];
        --*dy;
    }
    memset(row,0,w);
}
static int rle8(unsigned colors, unsigned long size)
{
    unsigned x=0,y=0,i,count;
    int dy=(int)ph-1,n,v,dx,rows;
    /* Delta and early EOB leave skipped pixels at palette entry zero. */
    memset(pixels,pal[0],pw*ph);
    memset(row,0,w);
    while(consumed<size) {
        n=getbyte(); v=getbyte();
        if(n<0 || v<0) return 0;
        if(n) {
            if(y>=h || (unsigned)n>w-x || (unsigned)v>=colors) return 0;
            memset(row+x,v,n); x+=n;
        } else if(v==0) {
            if(y>=h) return 0;
            rle8row(y++,&dy); x=0;
        } else if(v==1) {
            if(y<h) rle8row(y,&dy);
            return consumed==size;
        } else if(v==2) {
            dx=getbyte(); rows=getbyte();
            if(dx<0 || rows<0 || y>=h || (unsigned)dx>w-x || (unsigned)rows>=h-y) return 0;
            x+=dx;
            while(rows--) rle8row(y++,&dy);
        } else {
            count=(unsigned)v;
            if(y>=h || count>w-x) return 0;
            for(i=0;i<count;++i) {
                n=getbyte(); if(n<0 || (unsigned)n>=colors) return 0;
                row[x++]=(byte)n;
            }
            if((count&1) && getbyte()<0) return 0;
        }
    }
    return 0;
}
static int bmp(void)
{
    byte a[52], q[4], *p;
    unsigned bpp,colors=0,x,y,i,stride,k,src;
    unsigned long size,off,oh,entries,need,imgsize,compression;
    int top,dy;
    /* First two signature bytes already consumed. Accept BITMAPINFOHEADER
     * only: no masks, RLE4, JPEG-in-BMP, or unfamiliar colour profiles. */
    if(!fill(a,sizeof(a))) return 0;
    size=u32(a); off=u32(a+8);
    compression=u32(a+28);
    if(u32(a+12)!=40 || u16(a+24)!=1 || compression>1) return 0;
    oh=u32(a+20); top=(oh&0x80000000UL)!=0;
    if(top) oh=0xffffffffUL-oh+1;
    if(!setup(u32(a+16),oh)) return 0;
    bpp=u16(a+26);
    if(compression && (top || bpp!=8)) return 0;
    if(bpp!=1 && bpp!=4 && bpp!=8 && bpp!=24 && bpp!=32) return 0;
    entries=u32(a+44);
    if(bpp<=8) {
        if(entries>(1U<<bpp)) return 0;
        colors=entries ? (unsigned)entries : (1U<<bpp);
        for(i=0;i<colors;++i) {
            if(!fill(q,4)) return 0;
            pal[i]=nearest(q[2],q[1],q[0]);
        }
    }
    stride=(unsigned)((((unsigned long)w*bpp+31)>>5)*4);
    need=(unsigned long)stride*h; imgsize=u32(a+32);
    if(off<consumed || off>65536UL || size<off || !skip(off-consumed)) return 0;
    if(imgsize && imgsize!=size-off) return 0;
    if(compression) return size-off<=4UL*DIM*DIM && rle8(colors,size);
    if(size-off!=need) return 0;
    dy=top ? 0 : (int)ph-1;
    for(y=0;y<h;++y) {
        src=top ? y : h-1-y;
        if(!fill(row,stride)) return 0;
        /* Validate palettes even in rows excluded from the preview. */
        if(colors && colors<(1U<<bpp)) {
            for(x=0;x<w;++x) {
                k=bpp==8 ? row[x] : bpp==4 ? (row[x/2]>>((1-(x&1))*4))&15 :
                    (row[x/8]>>(7-(x&7)))&1;
                if(k>=colors) return 0;
            }
        }
        if(dy<0 || (unsigned)dy>=ph || sy[dy]!=src) continue;
        p=pixels+(unsigned)dy*pw;
        for(i=0;i<pw;++i) {
            x=sx[i];
            if(bpp>=24) {
                k=x*(bpp/8);
                if(dither) {
                    preview_rgb[i*3]=row[k+2];
                    preview_rgb[i*3+1]=row[k+1];
                    preview_rgb[i*3+2]=row[k];
                } else *p++=nearest(row[k+2],row[k+1],row[k]);
            } else {
                k=bpp==8 ? row[x] : bpp==4 ? (row[x/2]>>((1-(x&1))*4))&15 :
                    (row[x/8]>>(7-(x&7)))&1;
                *p++=pal[k];
            }
        }
        if(dither && bpp>=24) rgbi_row(preview_rgb,p,(unsigned)dy);
        dy+=top ? 1 : -1;
    }
    return 1;
}
static int pcx(void)
{
    byte head[128],triple[3],*p;
    unsigned bytes,planes,bits,x0,y0,x1,y1,bpl,x,y,dy=0,i,j,used,run,idx;
    int c;
    /* Version 5 is the only layout accepted. RLE may cross plane boundaries,
     * but not the end of a scanline (including that row's plane padding). */
    if(!fill(head+2,126) || head[2]!=1) return 0;
    bits=head[3]; planes=head[65]; bpl=u16(head+66);
    if(!((bits==1 && planes>=1 && planes<=4) ||
         (bits==8 && (planes==1 || planes==3)))) return 0;
    x0=u16(head+4); y0=u16(head+6); x1=u16(head+8); y1=u16(head+10);
    if(x1<x0 || y1<y0 || !setup(1UL+x1-x0,1UL+y1-y0)) return 0;
    if(!bpl || (bpl&1) || bpl<(w*bits+7U)/8 ||
       (unsigned long)bpl*planes>sizeof(row)) return 0;
    bytes=bpl*planes;
    if(bits==1) for(i=0;i<(1U<<planes);++i)
        pal[i]=nearest(head[16+i*3],head[17+i*3],head[18+i*3]);
    for(y=0;y<h;++y) {
        used=0;
        while(used<bytes) {
            c=getbyte(); if(c<0) return 0;
            run=1;
            if((c&0xc0)==0xc0) {
                run=c&63;
                if(!run || run>bytes-used) return 0;
                c=getbyte(); if(c<0) return 0;
            }
            memset(row+used,c,run); used+=run;
        }
        if(dy>=ph || sy[dy]!=y) continue;
        p=pixels+dy*pw;
        for(i=0;i<pw;++i) {
            x=sx[i];
            if(bits==1) {
                idx=0;
                for(j=0;j<planes;++j)
                    idx|=((row[j*bpl+x/8]>>(7-(x&7)))&1U)<<j;
                *p++=pal[idx];
            } else if(planes==3) {
                if(dither) {
                    preview_rgb[i*3]=row[x];
                    preview_rgb[i*3+1]=row[bpl+x];
                    preview_rgb[i*3+2]=row[2*bpl+x];
                } else *p++=nearest(row[x],row[bpl+x],row[2*bpl+x]);
            }
            else *p++=row[x];
        }
        if(dither && planes==3 && bits==8) rgbi_row(preview_rgb,p,dy);
        ++dy;
    }
    if(bits==8 && planes==1) {
        /* A 256-colour palette follows the final compressed row. Keep just
         * the sampled indices until that palette has actually arrived. */
        if(getbyte()!=12) return 0;
        for(i=0;i<256;++i) {
            if(!fill(triple,3)) return 0;
            pal[i]=nearest(triple[0],triple[1],triple[2]);
        }
        for(i=0;i<pw*ph;++i) pixels[i]=pal[pixels[i]];
    }
    return 1;
}
static int emit(const byte *p,unsigned n)
{
    int k;
    while(n) {
        do k=write(1,p,n); while(k<0 && errno==EINTR);
        if(k<=0) return 0;
        p+=k; n-=k;
    }
    return 1;
}
static void put16(byte *p,unsigned v) { p[0]=(byte)v; p[1]=(byte)(v>>8); }
int main(void)
{
    byte head[12];
    const char *option=getenv("WEBNX_DITHER");
    int a=getbyte(), b=getbyte();
    if(option && !strcmp(option,"ordered")) dither=RGBI_ORDERED;
    if(option && !strcmp(option,"diffuse")) dither=RGBI_DIFFUSE;
    if(!((a=='B' && b=='M' && bmp()) || (a==10 && b==5 && pcx())) || getbyte()!=-1) return 1;
    memcpy(head,"WXR1",4);
    put16(head+4,pw); put16(head+6,ph); put16(head+8,w); put16(head+10,h);
    return emit(head,12) && emit(pixels,pw*ph) ? 0 : 1;
}
