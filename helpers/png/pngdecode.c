/* Optional WebNX PNG preview helper for ELKS.
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * Stream PNG and DEFLATE with fixed bounds. The only retained image is a
 * palettized preview; Adam7 pixels go directly to their scaled destinations.
 * Emit a WXR1 image only after all format and stream checks succeed.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_W 768U
#define MAX_H 1024U
#define MAX_PIXELS 524288UL
#define MAX_INPUT 4194304UL
#define OUT_W 160U
#define OUT_H 100U
#define HIST 32768U
#define MAX_BITS 15U

typedef unsigned char byte;
struct huff {
    unsigned count[16];
    unsigned short sym[288];
};

static byte hist_lo[HIST/2], hist_hi[HIST/2];
static byte preview[OUT_W*OUT_H/2], see_through[OUT_W*OUT_H/8];
static byte row[MAX_W * 8U], prev_left[8];
static byte palette[256][3], trans[256];
static unsigned sample_x[OUT_W], sample_y[OUT_H];
static struct huff lit, dist, code_tree;
static byte lens[320], color_cache[32][4];
static unsigned squared[64];
static unsigned width, height, channels, depth, filter_step, ow, oh;
static unsigned pass, pi, passes, px, py, dx, dy, pw, ph, rb, ry, ri, left_index, filter;
static unsigned filled, hist_pos, history_window, adler_a = 1, adler_b;
static unsigned pcount, tr_count, tr_key[3], tr_present;
static unsigned nbits, bitbuf;
static unsigned long input_left = MAX_INPUT, crc, chunk_left;
static byte chunk[4];
static int error, dither;
static const unsigned long crc4[16] = {
    0x00000000UL,0x1db71064UL,0x3b6e20c8UL,0x26d930acUL,
    0x76dc4190UL,0x6b6b51f4UL,0x4db26158UL,0x5005713cUL,
    0xedb88320UL,0xf00f9344UL,0xd6d6a3e8UL,0xcb61b38cUL,
    0x9b64c2b0UL,0x86d3d2d4UL,0xa00ae278UL,0xbdbdf21cUL
};
static const byte steps[7][4] = {
    {0,0,8,8},{4,0,8,8},{0,4,4,8},{2,0,4,4},
    {0,2,2,4},{1,0,2,2},{0,1,1,2}
};
static const byte rgb16[16][3] = {
    {0,0,0},{0,0,42},{0,42,0},{0,42,42},
    {42,0,0},{42,0,42},{42,21,0},{42,42,42},
    {21,21,21},{21,21,63},{21,63,21},{21,63,63},
    {63,21,21},{63,21,63},{63,63,21},{63,63,63}
};
static const byte bayer[16] = {0,8,2,10,12,4,14,6,3,11,1,9,15,7,13,5};

static int raw_byte(void)
{
    int c;
    if (!input_left || (c = getchar()) == EOF) return error = 1, -1;
    --input_left;
    return c;
}

static unsigned long raw_be32(void)
{
    unsigned i;
    unsigned long n = 0;
    for (i=0;i<4;++i) n=(n<<8)|(unsigned)(raw_byte()&255);
    return n;
}

static void crc_byte(unsigned c)
{
    crc ^= c;
    crc=(crc>>4)^crc4[crc&15U];
    crc=(crc>>4)^crc4[crc&15U];
}

static int chunk_byte(void)
{
    int c;
    if (!chunk_left || (c=raw_byte())<0) return error=1,-1;
    --chunk_left;
    crc_byte((unsigned)c);
    return c;
}

static int chunk_is(const char *id)
{
    return !memcmp(chunk,id,4);
}

static int read_chunk(void)
{
    unsigned i;
    int c;
    chunk_left=raw_be32();
    if (error || chunk_left>input_left || input_left-chunk_left<8) return -1;
    crc=0xffffffffUL;
    for (i=0;i<4;++i) {
        if ((c=raw_byte())<0 || !((c>='A' && c<='Z') || (c>='a' && c<='z'))) return -1;
        chunk[i]=(byte)c;
        crc_byte((unsigned)c);
    }
    return chunk[2]&32 ? -1 : 0;  /* reserved bit */
}

static int chunk_end(void)
{
    unsigned long stored;
    if (error || chunk_left) return -1;
    stored=raw_be32();
    return !error && stored==(crc^0xffffffffUL) ? 0 : -1;
}

/* Advance only through consecutive IDATs, verifying each chunk's CRC. */
static int stream_byte(void)
{
    while (!chunk_left) {
        if (chunk_end() || read_chunk() || !chunk_is("IDAT")) return error=1,-1;
    }
    return chunk_byte();
}

static unsigned bits(unsigned n)
{
    unsigned out;
    /* Our largest single request is 13 bits. Appending one byte at a time
     * extracts it before widening could overflow a 16-bit unsigned. */
    unsigned got=0;
    int c;
    out=0;
    while (n) {
        unsigned take;
        if (!nbits) {
            c=stream_byte();
            if (c<0) return 0;
            bitbuf=(unsigned)c;
            nbits=8;
        }
        take=n<nbits?n:nbits;
        out|=(bitbuf&((1U<<take)-1))<<got;
        bitbuf>>=take;
        nbits-=take; n-=take; got+=take;
    }
    return out;
}

/* Return nonzero on oversubscription or an incomplete code. Deflate permits
 * one single-bit literal or distance symbol; an all-zero distance alphabet
 * can only decode blocks with literals and EOB. */
static int huff_build(struct huff *t, const byte *ls, unsigned n, int special)
{
    unsigned i,k, offsets[16];
    unsigned free_slots=1;
    memset(t->count,0,sizeof(t->count));
    for (i=0;i<n;++i) {
        if (ls[i]>MAX_BITS) return -1;
        ++t->count[ls[i]];
    }
    if (t->count[0]==n) return special==2 ? 0 : -1;
    if (special && n-t->count[0]==1 && t->count[1]==1) free_slots=0;
    else {
        for (k=1;k<=MAX_BITS;++k) {
            free_slots<<=1;
            if (t->count[k]>free_slots) return -1;
            free_slots-=t->count[k];
        }
        if (free_slots) return -1;
    }
    offsets[1]=0;
    for (k=2;k<=MAX_BITS;++k) offsets[k]=offsets[k-1]+t->count[k-1];
    for (i=0;i<n;++i) if (ls[i]) t->sym[offsets[ls[i]]++]=i;
    return 0;
}

static int decode(const struct huff *t)
{
    unsigned k, code=0, first=0, pos=0, count;
    for (k=1;k<=MAX_BITS;++k) {
        code|=bits(1);
        if (error) break;
        count=t->count[k];
        if (code>=first && code-first<count) return t->sym[pos+code-first];
        pos+=count;
        first=(first+count)<<1;
        code<<=1;
    }
    return error=1,-1;
}

static int tables(unsigned type)
{
    unsigned i,n,hn,dn,ln,repeat,value;
    int sym;
    if (type==1) {
        for (i=0;i<288;++i) lens[i]=(byte)(i<144?8:i<256?9:i<280?7:8);
        if (huff_build(&lit,lens,288,1)) return -1;
        memset(lens,5,32);
        return huff_build(&dist,lens,32,2);
    }
    ln=bits(5)+257; dn=bits(5)+1; hn=bits(4)+4;
    if (error || ln>286 || dn>32) return -1;
    {
        static const byte order[19]={16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
        memset(lens,0,19);
        for (i=0;i<hn;++i) lens[order[i]]=(byte)bits(3);
    }
    if (error || huff_build(&code_tree,lens,19,0)) return -1;
    i=0;
    n=ln+dn;
    while (i<n) {
        sym=decode(&code_tree);
        if (sym<0) return -1;
        if (sym<16) lens[i++]=(byte)sym;
        else {
            value=0;
            if (sym==16) {
                if (!i) return -1;
                value=lens[i-1];
                repeat=bits(2)+3;
            } else if (sym==17) repeat=bits(3)+3;
            else if (sym==18) repeat=bits(7)+11;
            else return -1;
            if (error || repeat>n-i) return -1;
            do {lens[i++]=(byte)value;} while (--repeat);
        }
    }
    if (!lens[256] || huff_build(&lit,lens,ln,1)) return -1;
    return huff_build(&dist,lens+ln,dn,2);
}

static unsigned paeth(unsigned a, unsigned b, unsigned c)
{
    int ab=(int)a-(int)c, bb=(int)b-(int)c, s=ab+bb;
    unsigned da=(unsigned)(bb<0?-bb:bb), db=(unsigned)(ab<0?-ab:ab);
    unsigned dc=(unsigned)(s<0?-s:s);
    return da<=db && da<=dc ? a : db<=dc ? b : c;
}

/* Look at two nearest hardware colors. Ordered mixing chooses the useful
 * fraction along their RGB line, avoiding a full RGB image or error buffers. */
static unsigned mix(unsigned r, unsigned g, unsigned b, unsigned x, unsigned y)
{
    unsigned j, slot, best=~0U, next=~0U, first=0, second=0, d;
    int rr=(int)(r>>2), gg=(int)(g>>2), bb=(int)(b>>2);
    int dr,dg,db,mr,mg,mb,p,dd;
    slot=((rr*3)^(gg*5)^(bb*11))&31;
    if (color_cache[slot][0]==rr && color_cache[slot][1]==gg &&
        color_cache[slot][2]==bb) {
        first=color_cache[slot][3]&15;
        second=color_cache[slot][3]>>4;
    } else {
        for (j=0;j<16;++j) {
            dr=rr-rgb16[j][0]; dg=gg-rgb16[j][1]; db=bb-rgb16[j][2];
            d=2*squared[dr<0?-dr:dr]+4*squared[dg<0?-dg:dg]+
              squared[db<0?-db:db];
            if (d<best) {next=best;second=first;best=d;first=j;}
            else if (d<next) {next=d;second=j;}
        }
        color_cache[slot][0]=(byte)rr;
        color_cache[slot][1]=(byte)gg;
        color_cache[slot][2]=(byte)bb;
        color_cache[slot][3]=(byte)(first|(second<<4));
    }
    if (!dither) return first;
    dr=rr-rgb16[first][0];dg=gg-rgb16[first][1];db=bb-rgb16[first][2];
    mr=rgb16[second][0]-rgb16[first][0]; mg=rgb16[second][1]-rgb16[first][1];
    mb=rgb16[second][2]-rgb16[first][2];
    p=2*dr*mr+4*dg*mg+db*mb;
    if (p<=0) return first;
    dd=2*mr*mr+4*mg*mg+mb*mb;
    if ((unsigned long)p*32UL>(unsigned long)dd*(2U*bayer[((y&3)<<2)|(x&3)]+1))
        return second;
    return first;
}

static unsigned component(const byte *s, unsigned index)
{
    if (depth==8) return s[index];
    if (depth==16) return ((unsigned)s[index*2]<<8)|s[index*2+1];
    return (s[index/(8/depth)]>>(8-depth-(index%(8/depth))*depth))&((1U<<depth)-1);
}

static unsigned convert_sample(unsigned sample)
{
    if (depth==8) return sample;
    if (depth==16) return sample>>8;
    return sample*255U/((1U<<depth)-1);
}

static int row_done(void)
{
    unsigned x,y,ix,ox,oy,c,r,g,b,a,key,idx,at;
    const byte *s=row;
    y=py+ry*dy;
    /* Every packed index must be valid, even when no thumbnail pixel samples
     * it. Other PNG color types can use every bit pattern at their depth. */
    if (pi==3) for (x=0;x<pw;++x) if (component(s,x)>=pcount) return -1;
    for (oy=0;oy<oh;++oy) {
        if (sample_y[oy]!=y) continue;
        for (ox=0;ox<ow;++ox) {
            x=sample_x[ox];
            if (x<px || (x-px)%dx) continue;
            ix=(x-px)/dx;
            idx=ix*channels;
            a=255;
            c=component(s,idx);
            if (pi==3) {
                r=palette[c][0];g=palette[c][1];b=palette[c][2];
                if (c<tr_count) a=trans[c];
            } else if (pi==0 || pi==4) {
                if (pi==4) a=convert_sample(component(s,idx+1));
                else if (tr_present && c==tr_key[0]) a=0;
                r=g=b=convert_sample(c);
            } else {
                g=component(s,idx+1); b=component(s,idx+2); key=c;
                if (pi==6) a=convert_sample(component(s,idx+3));
                else if (tr_present && key==tr_key[0] && g==tr_key[1] && b==tr_key[2]) a=0;
                r=convert_sample(c); g=convert_sample(g); b=convert_sample(b);
            }
            /* WXR1 has binary transparency. Dither partial alpha in ordered
             * preview space so these pixels blend with either viewer theme. */
            at=oy*ow+ox;
            if (a<255 && a<=(dither?16U*bayer[((oy&3)<<2)|(ox&3)]+7:127U))
                see_through[at>>3]|=1U<<(at&7);
            else {
                c=mix(r,g,b,ox,oy);
                preview[at>>1]|=(byte)(c<<((at&1)*4));
            }
        }
        break; /* downscaling never samples an input row twice */
    }
    return 0;
}

static void setup_pass(void)
{
    while (pass<passes) {
        if (passes==1) {px=py=0;dx=dy=1;}
        else {px=steps[pass][0];py=steps[pass][1];dx=steps[pass][2];dy=steps[pass][3];}
        pw=width>px?(width-px+dx-1)/dx:0;
        ph=height>py?(height-py+dy-1)/dy:0;
        if (pw && ph) {
            rb=pw*(channels*depth/8);
            if (!rb) rb=(pw*channels*depth+7)/8;
            ry=ri=0;
            memset(row,0,rb);
            break;
        }
        ++pass;
    }
}

static int output(unsigned c)
{
    unsigned a,b,cc;
    if (pass==passes) return -1; /* never produce beyond expected raw length */
    if (hist_pos<HIST/2) hist_lo[hist_pos]=(byte)c;
    else hist_hi[hist_pos-HIST/2]=(byte)c;
    hist_pos=(hist_pos+1)&(HIST-1);
    if (filled<history_window) ++filled;
    if (adler_a>=65521U-c) adler_a-=65521U-c;
    else adler_a+=c;
    if (adler_b>=65521U-adler_a) adler_b-=65521U-adler_a;
    else adler_b+=adler_a;
    if (!ri) {
        filter=c;
        if (filter>4) return -1;
        ri=1; left_index=0;
        return 0;
    }
    /* The prior-row byte at this column loses its slot when overwritten.
     * Retain the last pixel's prior-row channels for Paeth's upper left. */
    a=ri>filter_step?row[ri-1-filter_step]:0;
    b=row[ri-1];
    cc=ri>filter_step?prev_left[left_index]:0;
    prev_left[left_index]=(byte)b;
    if (++left_index==filter_step) left_index=0;
    switch (filter) {
    case 1: c+=a; break;
    case 2: c+=b; break;
    case 3: c+=(a+b)>>1; break;
    case 4: c+=paeth(a,b,cc); break;
    }
    row[ri-1]=(byte)c;
    if (ri++==rb) {
        if (row_done()) return -1;
        ri=0;
        if (++ry==ph) {++pass;setup_pass();}
    }
    return 0;
}

static int inflate_png(void)
{
    static const unsigned short lbase[29]={
        3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,
        51,59,67,83,99,115,131,163,195,227,258
    };
    static const byte lextra[29]={
        0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0
    };
    unsigned last, kind, n, k, d, cb, symbol;
    int cmf=stream_byte(), flg=stream_byte(), got;
    if (error || (cmf&15)!=8 || (cmf>>4)>7 || (flg&32) ||
        ((((unsigned)cmf<<8)|(unsigned)flg)%31)) return -1;
    history_window=256U<<((unsigned)cmf>>4);
    do {
        last=bits(1); kind=bits(2);
        if (error || kind==3) return -1;
        if (!kind) {
            nbits=0;
            n=bits(16);
            k=bits(16);
            if (error || (unsigned short)(n^k)!=65535U) return -1;
            while (n--) {
                got=stream_byte();
                if (got<0 || output((unsigned)got)) return -1;
            }
            continue;
        }
        if (tables(kind)) return -1;
        for (;;) {
            got=decode(&lit);
            if (got<0 || got>285) return -1;
            if (got<256) {
                if (output((unsigned)got)) return -1;
                continue;
            }
            if (got==256) break;
            symbol=(unsigned)(got-257);
            n=lbase[symbol]+bits(lextra[symbol]);
            got=decode(&dist);
            if (got<0 || got>29) return -1;
            symbol=(unsigned)got;
            if (symbol<4) d=symbol+1;
            else {
                cb=(symbol>>1)-1;
                d=((2+(symbol&1))<<cb)+1+bits(cb);
            }
            if (error || !d || d>filled) return -1;
            k=(hist_pos+HIST-d)&(HIST-1);
            while (n--) {
                if (output(k<HIST/2 ? hist_lo[k] : hist_hi[k-HIST/2])) return -1;
                k=(k+1)&(HIST-1);
            }
        }
    } while (!last);
    if (pass!=passes) return -1;
    n=0;
    nbits=0;
    for (k=0;k<4;++k) {
        got=stream_byte();
        if (got<0) return -1;
        if (k&1) {
            if ((n*256U+(unsigned)got)!=(k==1?adler_b:adler_a)) return -1;
        } else n=(unsigned)got;
    }
    return 0;
}

static unsigned long chunk_be32(void)
{
    unsigned i;
    unsigned long n=0;
    for (i=0;i<4;++i) n=(n<<8)|(unsigned)(chunk_byte()&255);
    return n;
}

static int header(void)
{
    static const byte sig[8]={137,80,78,71,13,10,26,10};
    unsigned i;
    unsigned long w,h;
    int z,f,interlace;
    for (i=0;i<8;++i) if (raw_byte()!=sig[i]) return -1;
    if (read_chunk() || !chunk_is("IHDR") || chunk_left!=13) return -1;
    w=chunk_be32();h=chunk_be32();
    if (!w || !h || w>MAX_W || h>MAX_H || w*h>MAX_PIXELS) return -1;
    width=(unsigned)w;height=(unsigned)h;
    depth=(unsigned)chunk_byte();pi=(unsigned)chunk_byte();
    z=chunk_byte();f=chunk_byte();interlace=chunk_byte();
    if (chunk_end() || z || f || interlace>1 || interlace<0) return -1;
    switch (pi) {
    case 0:
        if (depth!=1 && depth!=2 && depth!=4 && depth!=8 && depth!=16) return -1;
        channels=1;break;
    case 3:
        if (depth!=1 && depth!=2 && depth!=4 && depth!=8) return -1;
        channels=1;break;
    case 2: case 4: case 6:
        if (depth!=8 && depth!=16) return -1;
        channels=pi==2?3:pi==4?2:4;break;
    default:return -1;
    }
    filter_step=(channels*depth+7)/8;
    passes=interlace?7:1;
    ow=width;oh=height;
    if (width>OUT_W || height>OUT_H) {
        if ((unsigned long)width*OUT_H>=(unsigned long)height*OUT_W) {
            ow=OUT_W;oh=(unsigned)((unsigned long)height*OUT_W/width);
        } else {oh=OUT_H;ow=(unsigned)((unsigned long)width*OUT_H/height);}
        if (!ow) ow=1;
        if (!oh) oh=1;
    }
    for (i=0;i<ow;++i) sample_x[i]=(unsigned)(((2UL*i+1)*width)/(2U*ow));
    for (i=0;i<oh;++i) sample_y[i]=(unsigned)(((2UL*i+1)*height)/(2U*oh));
    setup_pass();
    return 0;
}

static int metadata(int after)
{
    unsigned i,n,u,v;
    if (chunk_is("PLTE")) {
        if (after || pcount || tr_present || pi==0 || pi==4 || !chunk_left ||
            chunk_left>768UL || chunk_left%3) return -1;
        pcount=(unsigned)(chunk_left/3);
        if (pi==3 && pcount>(1U<<depth)) return -1;
        for (i=0;i<pcount;++i) for (n=0;n<3;++n) palette[i][n]=(byte)chunk_byte();
    } else if (chunk_is("tRNS")) {
        if (after || tr_present || pi==4 || pi==6) return -1;
        tr_present=1;
        if (pi==3) {
            if (!pcount || !chunk_left || chunk_left>pcount) return -1;
            tr_count=(unsigned)chunk_left;
            for (i=0;i<tr_count;++i) trans[i]=(byte)chunk_byte();
        } else {
            n=pi==2?3:1;
            if (chunk_left!=n*2) return -1;
            for(i=0;i<n;++i) {
                u=(unsigned)chunk_byte();v=(unsigned)chunk_byte();
                tr_key[i]=(u<<8)|v;
                if (depth<16 && tr_key[i]>=(1U<<depth)) return -1;
            }
        }
    } else {
        if (!(chunk[0]&32)) return -1; /* unsupported critical chunk */
        while (chunk_left) if (chunk_byte()<0) return -1;
    }
    return chunk_end();
}

int main(void)
{
    unsigned i,x,y,at;
    unsigned nums[4];
    const char *option=getenv("WEBNX_DITHER");
    dither=option && !strcmp(option,"ordered");
    if (header()) return 1;
    memset(color_cache,255,sizeof(color_cache));
    for (i=0;i<64;++i) squared[i]=i*i;
    for (;;) {
        if (read_chunk()) return 1;
        if (chunk_is("IDAT")) break;
        if (metadata(0)) return 1;
    }
    if ((pi==3 && !pcount) || inflate_png()) return 1;
    /* PNG decoders ignore encoder padding after Adler in the final IDAT.
     * Still apply the byte budget, CRC and consecutive-IDAT checks. */
    do {
        while (chunk_left) if (chunk_byte()<0) return 1;
        if (chunk_end() || read_chunk()) return 1;
    } while (chunk_is("IDAT"));
    while (!chunk_is("IEND")) {
        if (metadata(1) || read_chunk()) return 1;
    }
    if (chunk_end() || getchar()!=EOF || ferror(stdin)) return 1;
    if (fwrite("WXR1",1,4,stdout)!=4) return 1;
    nums[0]=ow;nums[1]=oh;nums[2]=width;nums[3]=height;
    for (i=0;i<4;++i) {
        if (putchar(nums[i]&255)==EOF || putchar(nums[i]>>8)==EOF) return 1;
    }
    at=0;
    for (y=0;y<oh;++y) {
        for (x=0;x<ow;++x,++at)
            row[x]=see_through[at>>3]&(1U<<(at&7)) ? 255 :
                      (preview[at>>1]>>((at&1)*4))&15;
        if (fwrite(row,1,ow,stdout)!=(size_t)ow) return 1;
    }
    return fflush(stdout)==EOF;
}
