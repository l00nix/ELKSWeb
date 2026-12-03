/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Compact RGBI quantization. WebNX helper-side work, no resident tables. */
#include "rgbi.h"
#include <string.h>

typedef unsigned char u8;
const u8 rgbi_colors[16][3]={
    {0,0,0},{0,0,170},{0,170,0},{0,170,170},{170,0,0},{170,0,170},
    {170,85,0},{170,170,170},{85,85,85},{85,85,255},{85,255,85},
    {85,255,255},{255,85,85},{255,85,255},{255,255,85},{255,255,255}
};
/* All distances (3R²+5G²+2B² at six-bit depth) fit in one word. A 128-byte
 * table avoids software or slow 8088 multiplications in the hot scan. */
static unsigned square[64];
static int initialized;
static int previous_y, bank;
static unsigned width;
static enum rgbi_mode mode;
static int error[2][(RGBI_WIDTH+2)*3];

static int gap(int a,int b) { return a>=b ? a-b : b-a; }

static unsigned dist(unsigned r,unsigned g,unsigned b,const u8 *color)
{
    unsigned r2=square[gap(r,color[0]>>2)];
    unsigned g2=square[gap(g,color[1]>>2)];
    unsigned b2=square[gap(b,color[2]>>2)];
    return (r2<<1)+r2+(g2<<2)+g2+(b2<<1);
}

/* The two closest vertices of a rectangular RGB cube are its nearest
 * vertex and a one-axis neighbor. If the low cube's ideal vertex is the
 * missing yellow, its two closest legal vertices are among its three
 * neighbors. Brown is evaluated separately. A flipped axis adds
 * (42-d)^2-d^2 = 84*(21-d) before channel weighting. */
#define CONSIDER(n,v) do { \
    unsigned n_=(n),v_=(v); \
    if(v_<least || (v_==least && n_<first)) { \
        next=least;runner=first;least=v_;first=n_; \
    } else if(v_<next || (v_==next && n_<runner)) {next=v_;runner=n_;} \
} while(0)
static u8 nearest_two(unsigned r,unsigned g,unsigned b,u8 *second)
{
    unsigned lo,hi,d,first=16,runner=16,least=65535U,next=65535U;
    unsigned tr,tg,tb;
    unsigned rr,gg,bb;
    r>>=2; g>>=2; b>>=2;
    rr=r>21; gg=g>21; bb=b>21;
    lo=(rr<<2)+(gg<<1)+bb;
    tr=square[gap(r,rr?42:0)];tg=square[gap(g,gg?42:0)];tb=square[gap(b,bb?42:0)];
    d=(tr<<1)+tr+(tg<<2)+tg+(tb<<1);
    if(lo!=6) CONSIDER(lo,d);
    if((lo^4)!=6) CONSIDER(lo^4,d+252U*gap(r,21));
    if((lo^2)!=6) CONSIDER(lo^2,d+420U*gap(g,21));
    if((lo^1)!=6) CONSIDER(lo^1,d+168U*gap(b,21));
    CONSIDER(6,dist(r,g,b,rgbi_colors[6]));
    hi=8+(r>42?4:0)+(g>42?2:0)+(b>42?1:0);
    d=dist(r,g,b,rgbi_colors[hi]);
    CONSIDER(hi,d);
    CONSIDER(hi^4,d+252U*gap(r,42));
    CONSIDER(hi^2,d+420U*gap(g,42));
    CONSIDER(hi^1,d+168U*gap(b,42));
    *second=(u8)(least?runner:first);
    return (u8)first;
}
#undef CONSIDER

/* Each RGBI intensity is a cube. The low cube's yellow vertex is
 * replaced with brown, so test brown and the legal face neighbors when
 * the ideal cube vertex would have been yellow. Ties pick the lowest
 * index, matching the exhaustive palette search. */
static u8 nearest_fast(unsigned r,unsigned g,unsigned b)
{
    unsigned lo,hi,d,dhi,t;
    r>>=2; g>>=2; b>>=2;
    lo=(r>21?4:0)+(g>21?2:0)+(b>21?1:0);
    hi=8+(r>42?4:0)+(g>42?2:0)+(b>42?1:0);
    d=dist(r,g,b,rgbi_colors[lo]);
    if(lo==6) {
        t=dist(r,g,b,rgbi_colors[2]); if(t<=d) { lo=2;d=t; }
        t=dist(r,g,b,rgbi_colors[4]); if(t<d || (t==d && lo>4)) { lo=4;d=t; }
        t=dist(r,g,b,rgbi_colors[7]); if(t<d) { lo=7;d=t; }
    } else {
        t=dist(r,g,b,rgbi_colors[6]); if(t<d || (t==d && lo>6)) { lo=6;d=t; }
    }
    dhi=dist(r,g,b,rgbi_colors[hi]);
    return dhi<d ? (u8)hi : (u8)lo;
}

static u8 ordered(unsigned r,unsigned g,unsigned b,unsigned x,unsigned y)
{
    static const u8 bayer[16]={0,8,2,10,12,4,14,6,3,11,1,9,15,7,13,5};
    u8 second,first=nearest_two(r,g,b,&second);
    const u8 *a=rgbi_colors[first], *p=rgbi_colors[second];
    int pr,pg,pb,dr,dg,db;
    int dot;
    unsigned squarelen;
    unsigned threshold;
    if(first==second) return first;
    dr=(p[0]>>3)-(a[0]>>3); dg=(p[1]>>3)-(a[1]>>3); db=(p[2]>>3)-(a[2]>>3);
    pr=(r>>3)-(a[0]>>3); pg=(g>>3)-(a[1]>>3); pb=(b>>3)-(a[2]>>3);
    dot=3*dr*pr+5*dg*pg+2*db*pb;
    if(dot<=0) return first;
    squarelen=(unsigned)(3*dr*dr+5*dg*dg+2*db*db);
    /* Modest high-contrast mixing; freeze exact colors and native edges.
     * First is nearest, so 50% is an upper bound. */
    threshold=bayer[(y&3)*4+(x&3)];
    if(threshold>=8) return first;
    return (unsigned)dot >= (((2UL*threshold+1)*squarelen+31UL)>>5) ? second : first;
}

int rgbi_begin(unsigned w,enum rgbi_mode m)
{
    unsigned i;
    if(!w || w>RGBI_WIDTH || (unsigned)m>RGBI_DIFFUSE) return 0;
    if(!initialized) {
        for(i=0;i<64;++i) square[i]=i*i;
        initialized=1;
    }
    width=w;mode=m;previous_y=-2;bank=0;
    if(mode==RGBI_DIFFUSE) memset(error,0,sizeof error);
    return 1;
}

static unsigned clamp(int value)
{
    if(value<0) return 0;
    if(value>4080) return 255;
    return (unsigned)(value+8)>>4;
}

void rgbi_row(const unsigned char *s,unsigned char *out,unsigned y)
{
    unsigned i,dx,c,v[3];
    int x,step,base,j,delta,*cur,*next;
    u8 which;
    if(!width) return;
    if(mode!=RGBI_DIFFUSE) {
        for(i=0;i<width;++i) {
            if(mode==RGBI_ORDERED) out[i]=ordered(s[0],s[1],s[2],i,y);
            else out[i]=nearest_fast(s[0],s[1],s[2]);
            s+=3;
        }
        return;
    }
    if(previous_y!=-2 && previous_y+1!=(int)y && previous_y-1!=(int)y)
        memset(error,0,sizeof error);
    previous_y=(int)y;
    cur=error[bank];next=error[bank^1];
    memset(next,0,(width+2)*3*sizeof(int));
    bank^=1;
    step=y&1 ? -1 : 1;
    x=step<0 ? (int)width-1 : 0;
    dx=width;
    while(dx--) {
        base=(x+1)*3;
        for(c=0;c<3;++c)
            v[c]=clamp((s[x*3+c]<<4)+cur[base+c]);
        which=nearest_fast(v[0],v[1],v[2]);
        out[x]=which;
        j=step*3;
        for(c=0;c<3;++c) {
            delta=(int)v[c]-rgbi_colors[which][c];
            cur[base+j+c]+=delta*7;
            next[base-j+c]+=delta*3;
            next[base+c]+=delta*5;
            next[base+j+c]+=delta;
        }
        x+=step;
    }
}
