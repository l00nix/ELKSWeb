import os
import random
import struct
import subprocess
import sys
import zlib

exe = sys.argv[1] if len(sys.argv) > 1 else './pngdecode'
sig = b'\x89PNG\r\n\x1a\n'
adam = ((0,0,8,8),(4,0,8,8),(0,4,4,8),(2,0,4,4),
        (0,2,2,4),(1,0,2,2),(0,1,1,2))
rgbi = ((0,0,0),(0,0,170),(0,170,0),(0,170,170),
        (170,0,0),(170,0,170),(170,85,0),(170,170,170),
        (85,85,85),(85,85,255),(85,255,85),(85,255,255),
        (255,85,85),(255,85,255),(255,255,85),(255,255,255))
n = 0

def chunk(kind, payload):
    return struct.pack('>I',len(payload))+kind+payload+struct.pack('>I',zlib.crc32(kind+payload))

def pack(samples, depth):
    if depth==8: return bytes(samples)
    if depth==16: return struct.pack('>%dH'%len(samples),*samples)
    stride = 8//depth
    samples += [0]*((-len(samples))%stride)
    return bytes(sum(samples[i+j]<<(8-depth*(1+j)) for j in range(stride))
                 for i in range(0,len(samples),stride))

def paeth(a,b,c):
    return min((a,b,c),key=lambda x:abs(a+b-c-x))

def raw(rows,depth,inter):
    h,w=len(rows),len(rows[0]); bpp=(len(rows[0][0])*depth+7)//8
    out=[]
    for px,py,dx,dy in adam if inter else ((0,0,1,1),):
        if px>=w or py>=h: continue
        prev=None
        for y in range(py,h,dy):
            line=pack([v for x in range(px,w,dx) for v in rows[y][x]],depth)
            if prev is None: prev=bytes(len(line))
            f=((y-py)//dy)%5
            out.append(bytes([f]))
            filtered=[]
            for i,c in enumerate(line):
                a,b,d=(line[i-bpp] if i>=bpp else 0),prev[i],(prev[i-bpp] if i>=bpp else 0)
                filtered.append((c-(0,a,b,(a+b)//2,paeth(a,b,d))[f])%256)
            out.append(bytes(filtered))
            prev=line
    return b''.join(out)

def wrap(w,h,mode,depth,inter,idat,meta=b'',split=0):
    start=sig+chunk(b'IHDR',struct.pack('>2I5B',w,h,depth,mode,0,0,inter))+meta
    if split:
        start+=chunk(b'IDAT',b'')
        for i in range(0,len(idat),split): start+=chunk(b'IDAT',idat[i:i+split])
        start+=chunk(b'IDAT',b'')
    else: start+=chunk(b'IDAT',idat)
    return start+chunk(b'IEND',b'')

def run(blob, expected=None, dither=None):
    global n
    env=dict(os.environ)
    env.pop('WEBNX_DITHER',None)
    if dither: env['WEBNX_DITHER']=dither
    p=subprocess.run([exe],input=blob,stdout=subprocess.PIPE,stderr=subprocess.PIPE,
                     env=env,timeout=2)
    n+=1
    if expected:
        w,h,ow,oh,body=expected
        assert p.returncode==0,(n,p.returncode,p.stderr)
        assert p.stdout[:12]==struct.pack('<4s4H',b'WXR1',ow,oh,w,h),p.stdout[:12]
        assert len(p.stdout)==12+ow*oh
        if body is not None: assert p.stdout[12:]==body, (n,p.stdout[12:60],body[:48])
    else: assert p.returncode==1 and not p.stdout, (n,p.returncode,p.stdout[:12],p.stderr)
    return p.stdout

rng=random.Random(16865)
for w,h in [(1,1),(2,3),(91,15),(13,67),(23,17),(141,99),(640,480)]:
    rows=[[(r,g,b,255*(i%23!=0)) for i in range(y*w,(y+1)*w)
           for r,g,b in [rgbi[(i*13^(i//31))%16]]] for y in range(h)]
    colors=bytes((i*13^(i//31))%16 if i%23 else 255 for i in range(w*h))
    ow,oh=w,h
    if w>160 or h>100:
        if w*100>=h*160: ow,oh=160,max(1,h*160//w)
        else: ow,oh=max(1,w*100//h),100
    body=bytes(colors[((2*y+1)*h//(2*oh))*w+(2*x+1)*w//(2*ow)]
               for y in range(oh) for x in range(ow))
    for inter in (0,1):
        plain=raw(rows,8,inter)
        for level,strategy in ((6,zlib.Z_DEFAULT_STRATEGY),(0,zlib.Z_DEFAULT_STRATEGY),
                               (6,zlib.Z_FIXED)):
            compressor=zlib.compressobj(level,zlib.DEFLATED,15,8,strategy)
            compressed=compressor.compress(plain)+compressor.flush()
            run(wrap(w,h,6,8,inter,compressed,split=11 if w<200 else 443),
                (w,h,ow,oh,body))

for mode,depth in [(0,d) for d in (1,2,4,8,16)]+[(3,d) for d in (1,2,4,8)]+[(t,d) for t in (2,4,6) for d in (8,16)]:
    w,h=19,13
    chans={0:1,2:3,3:1,4:2,6:4}[mode]
    mask=(1<<depth)-1
    meta=b''
    if mode==3:
        limit=1<<depth
        meta=chunk(b'PLTE',bytes(k for i in range(limit) for k in rgbi[i%16]))
        meta+=chunk(b'tRNS',bytes([0,128]))
    rows=[[tuple(rng.randrange(mask+1) for _ in range(chans)) for _ in range(w)] for _ in range(h)]
    for d in (None,'ordered'):
        o=[run(wrap(w,h,mode,depth,j,zlib.compress(raw(rows,depth,j)),meta), (w,h,w,h,None), d)
           for j in (0,1)]
        assert o[0]==o[1],(mode,depth,d)

data=zlib.compress(raw([[(255,85,85,255)]],8,0))
valid=wrap(1,1,6,8,0,data)
run(valid,(1,1,1,1,b'\x0c'))
for i in range(len(valid)): run(valid[:i])
run(valid+b'x')
run(wrap(0,1,6,8,0,data))
run(wrap(769,1,6,8,0,data))
run(wrap(768,1024,6,8,0,data))
run(wrap(1,1,6,4,0,data))
run(wrap(1,1,6,8,2,data))
run(wrap(1,1,6,8,0,data[:-1]+bytes([data[-1]^1])))
run(wrap(1,1,6,8,0,zlib.compress(b'\x05\x01\x02\x03\xff')))
run(wrap(1,1,6,8,0,zlib.compress(b'\x00\x01\x02\x03\xff\x00')))
run(wrap(1,1,6,8,0,zlib.compress(b'\x00\x01\x02\x03')))
run(wrap(1,1,3,1,0,zlib.compress(b'\x00\x80'),chunk(b'PLTE',b'\x00\x00\x00')))
run(wrap(1,1,3,1,0,zlib.compress(b'\x00\x00')))
run(wrap(1,1,6,8,0,data,chunk(b'ZZZZ',b'')))
run(valid[:-1]+bytes([valid[-1]^1]))
print(f'PNG preview: {n} successful regression checks')
