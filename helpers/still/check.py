#!/usr/bin/env python3
"""Compare actual stdin/stdout with independent, hand-constructed pixels."""
import pathlib, struct, subprocess, sys
from struct import pack as P
exe=sys.argv[1] if len(sys.argv)>1 else './stilldecode'
rgb=[(0,0,0),(0,0,170),(0,170,0),(0,170,170),(170,0,0),(170,0,170),(170,85,0),(170,170,170),
     (85,85,85),(85,85,255),(85,255,85),(85,255,255),(255,85,85),(255,85,255),(255,255,85),(255,255,255)]
def run(data):
    return subprocess.run([exe],input=data,stdout=subprocess.PIPE,check=False)
def bad(data):
    p=run(data)
    assert p.returncode and p.stdout==b'', ('accepted invalid file',len(data))
def raster(img):
    h,w=len(img),len(img[0]); pw,ph=w,h
    if w>160 or h>100:
        if w*100>=h*160: pw,ph=160,max(1,h*160//w)
        else: pw,ph=max(1,w*100//h),100
    return P('<4s4H',b'WXR1',pw,ph,w,h)+bytes(img[y*h//ph][x*w//pw] for y in range(ph) for x in range(pw))
def good(data,img):
    p=run(data)
    assert p.returncode==0 and p.stdout==raster(img), ('wrong pixels',data[:54].hex())
    bad(data+b'\0'); bad(data[:-1])
def bitmap(w,h,bpp,palette,body,comp=0):
    off=54+4*len(palette)
    return P('<2sIHHI',b'BM',off+len(body),0,0,off)+P('<IiiHHIIiiII',40,w,h,1,bpp,comp,len(body),0,0,len(palette),0)+b''.join(bytes((b,g,r,0)) for r,g,b in palette)+body
def bmp(img,bpp,top=False):
    w,h=len(img[0]),len(img); rows=[]
    for rr in img if top else reversed(img):
        if bpp<=8:
            bits=''.join(format(i,'0%db'%bpp) for i in rr)
            z=bytes(int(bits[i:i+8].ljust(8,'0'),2) for i in range(0,len(bits),8))
        else:
            z=b''.join(bytes(rgb[i][::-1])+(bytes([20]) if bpp==32 else b'') for i in rr)
        rows.append(z+b'\0'*(-len(z)%4))
    return bitmap(w,-h if top else h,bpp,rgb[:(1<<bpp)] if bpp<=8 else [],b''.join(rows))
def pcx(img,bits,planes):
    w,h=len(img[0]),len(img)
    n=(w*bits+7)//8; n+=n%2
    header=bytearray(128); header[:4]=bytes((10,5,1,bits)); header[4:12]=P('<4H',3,4,3+w-1,4+h-1)
    header[16:64]=b''.join(map(bytes,rgb)); header[65]=planes; header[66:68]=P('<H',n)
    rows=[]
    for line in img:
        raw=b''
        for k in range(planes):
            if bits==1:
                s=''.join(str(i>>k&1) for i in line)
                z=bytes(int(s[i:i+8].ljust(8,'0'),2) for i in range(0,w,8))
            else: z=bytes(line if planes==1 else [rgb[i][k] for i in line])
            raw+=z.ljust(n,b'\0')
        i=0
        while i<len(raw):
            j=i+1
            while j<len(raw) and j-i<63 and raw[i]==raw[j]: j+=1
            rows.append((bytes([192+j-i]) if j-i>1 or raw[i]>=192 else b'')+raw[i:i+1]); i=j
    return bytes(header)+b''.join(rows)+(bytes([12])+b''.join(map(bytes,rgb))+bytes(240*3) if (bits,planes)==(8,1) else b'')
img=[[0,4,10,6,15],[7,3,15,1,2],[8,11,14,9,13]]
for bpp in [1,4,8,24,32]:
    gr=[[v%2 if bpp==1 else v for v in row] for row in img]
    for top in [True,False]: good(bmp(gr,bpp,top),gr)
for bits,planes in [(1,1),(1,2),(1,3),(1,4),(8,1),(8,3)]:
    gr=[[v%(1<<planes) if bits==1 else v for v in row] for row in img]
    good(pcx(gr,bits,planes),gr)
for w,h in [(321,203),(2,1024),(1024,1)]:
    gr=[[(x//7+y)%16 for x in range(w)] for y in range(h)]
    good(bmp(gr,4),gr); good(pcx(gr,8,3),gr)
# RLE8 absolute odd-length run, EOL, delta across blank row, early EOB.
rle=bytes([0,3,4,5,6,0,2,9,0,0,0,2,2,1,2,3,0,1])
good(bitmap(5,3,8,rgb,rle,1),[[0,0,3,3,0],[0]*5,[4,5,6,9,9]])
for payload in [b'\x06\x01\0\1',b'\0\x02\x01\x04\0\1',b'\x01\x20\0\1',rle[:-2],rle+b'\x00\x01']:
    bad(bitmap(5,3,8,rgb,payload,1))
bad(bitmap(3,1,8,rgb[:2],b'\0\x02\0\0'))
bad(bitmap(1,1,16,[],bytes(4)))
bad(bitmap(0,1,24,[],b''))
bad(bitmap(1025,1,24,[],b''))
s=pcx(img,8,1)
for dropped in [1,128,700]: bad(s[:-dropped])
bad(s[:128]+b'\xc0'+s[129:]);bad(s[:128]+b'\xff'+s[129:])
bad(s[:-769]+b'X'+s[-768:])
bad(b'P6\n1 1\n255\nxxx')
print('PASS: BI_RGB 1/4/8/24/32, RLE8, PCX mono/planar/indexed/RGB, resize, bad input and no partial output')
if len(sys.argv)>2:
    from PIL import Image
    files=list(pathlib.Path(sys.argv[2]).glob('*.bmp'))
    assert files, 'no BMP artwork found'
    for p in files:
        im=Image.open(p).convert('RGB')
        lookup={}
        def color(pixel):
            if pixel not in lookup:
                lookup[pixel]=min(range(16),key=lambda i:sum(((a>>2)-(b>>2))**2*t for a,b,t in zip(pixel,rgb[i],(2,4,1))))
            return lookup[pixel]
        good(p.read_bytes(),[[color(im.getpixel((x,y))) for x in range(im.width)] for y in range(im.height)])
    print('PASS: pixel comparison against Pillow for',len(files),'Paint files')

# Native colors and indexed artwork never get a dither pattern. Truecolor
# ordered mode must be identical for different lossless file layouts.
import os
def dithered(data, mode):
    return subprocess.run([exe], input=data, check=True, capture_output=True,
                          env=dict(os.environ, WEBNX_DITHER=mode)).stdout
for mode in ('ordered', 'diffuse'):
    for data in (bmp(img,24,True), bmp(img,32), bmp(img,4), pcx(img,8,1), pcx(img,8,3)):
        assert dithered(data,mode)==raster(img)
w,h=156,96
rgbline=[(x*255//(w-1),)*3 for x in range(w)]
bgr=b''.join(bytes(color[::-1]) for color in rgbline)
top=bitmap(w,-h,24,[],bgr*h)
bottom=bitmap(w,h,24,[],bgr*h)
baseline=run(top).stdout
ordered=dithered(top,'ordered')
diffuse=dithered(top,'diffuse')
assert ordered==dithered(bottom,'ordered')
assert diffuse==dithered(top,'diffuse')
assert baseline!=ordered and baseline!=diffuse and ordered!=diffuse
def tone_error(raw):
    p=raw[12:]; err=0.
    for y in range(0,h,4):
        for x in range(0,w,4):
            for c in range(3):
                mean=sum(rgb[p[(y+j)*w+x+i]][c] for i in range(4) for j in range(4))/16.
                target=sum(rgbline[x+i][c] for i in range(4))/4.
                err+=(mean-target)**2
    return err
assert tone_error(diffuse)<tone_error(ordered)<tone_error(baseline)
print('PASS: native colors unchanged; stable ordered and diffuse gradients reduce tone error')
