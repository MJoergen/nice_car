"""Test in niceemu that a mask of sprites hides cars and trees behind a crest.

Usage: NICE_CPU=<a clone of nice_cpu, with the emulator built> python3 crest.py

Writes crest_without_mask.png and crest_with_mask.png, the frames of niceemu.
"""
import os,subprocess,sys,tempfile
from hills import *
P=os.environ.get('NICE_CPU') or sys.exit(__doc__)
EMU=P+'/emulator/zig-out/bin/niceemu'
TMP=tempfile.mkdtemp()+'/'
hz=118; b=Image.new('RGB',(W,256)); b.paste(sky([(0,hx('2a6fd0')),(.6,hx('7fbcf0')),(1,hx('d6ecf6'))],hz+4)); ridge(ImageDraw.Draw(b),hz-18,14,(122,152,190),5,lit=(156,182,212))
v=View(256,hz,DAY,lambda z:0,prof([(0,.04),(6,.05),(14,.17),(20,.17),(27,-.2),(400,-.2)]),camx=0,pos=5,back=b)
crest=int(v.top); print('crest row',crest)
def spr(im,w):
    h=int(w*im.height/im.width); q=np.array(im.resize((w,h),Image.BOX)); c=np.zeros((32,32,4),np.uint8); c[32-h:,(32-w)//2:(32-w)//2+w]=q; return c
S=dict(near=spr(car(Yl),32),far=spr(car(Bl),30),tree=spr(tree(1,((34,84,40),(52,116,48),(92,156,62))),26))
# one palette: picture + sprites, colour 0 kept free
allpx=np.concatenate([v.a.reshape(-1,3)]+[np.repeat(s[s[...,3]>=120][:,:3],8,0) for s in S.values()])
q=Image.fromarray(allpx.reshape(1,-1,3)).quantize(255,dither=0); pal=np.array(q.getpalette()).reshape(-1,3); pal=np.vstack([[0,0,0],pal]).astype(int)
pal=np.vstack([pal,np.zeros((256-len(pal),3),int)]); ix=np.array(q).ravel()+1
pic=ix[:W*256].astype(np.uint32).reshape(-1,4); wd=lambda a:[int(r[0]|r[1]<<8|r[2]<<16|r[3]<<24) for r in a]
def enc(s):
    o=np.zeros((32,32),np.uint32); m=s[...,3]>=120; px=s[...,:3][m].astype(int); o[m]=((px[:,None]-pal[None,1:])**2).sum(2).argmin(1)+1; return wd(o.reshape(-1,4))
SH,B8,BH,MM=1<<31,1<<13,1<<12,3<<10
pos=lambda x,y:((2*y)&0xffff)<<16|((2*x)&0xffff)
for name,mask in(('crest_without_mask',0),('crest_with_mask',1)):
    sp=[0]*256; put_=lambda n,x,y,c:sp.__setitem__(slice(2*n,2*n+2),[pos(x,y),c|SH|MM])
    put_(0,190,crest-14,B8|0)                                  # near car: in front of the crest
    if mask:
        for i in range(10): put_(1+i,32*i,crest,BH|6)          # the mask: solid, behind the foreground
    put_(11,135,crest-20,B8|2); put_(12,176,crest-23,B8|4); put_(13,84,crest-18,B8|4)   # beyond the crest
    T=[(0xFFFF0000,wd(pic)),(0xFFFD2000,[int(r<<16|g<<8|b) for r,g,b in pal]),(0xFFFD4000,enc(S['near'])+enc(S['far'])+enc(S['tree'])+[0x11111111]*128),(0xFFFD0000,sp)]
    a=''; d=''
    for i,(ad,ws) in enumerate(T):
        a+=f"                MOVE    R1, 0x{ad:X}\n                MOVE    R2, T{i}\n                MOVE    R5, {len(ws)}\n:               MOVE    @R1++, @R2++\n                SUB[M]  R5, R5, 1\n        ?!Z     JMP     :-\n"
        d+=f"T{i}\n"+''.join('                .DAT   '+', '.join(f'0x{x:X}' for x in ws[k:k+8])+'\n' for k in range(0,len(ws),8))
    a+="                MOVE    @0xFFFFFF80, 0\n                MOVE    @0xFFFFFF87, 0x102\n                HALT\n"
    open(TMP+name+'.nasm','w').write(a+d)
    subprocess.run([sys.executable,P+'/assembler/niceasm.py','-o',TMP+name+'.bin',TMP+name+'.nasm'],check=True)
    r=subprocess.run([EMU,'-n','5000000','--snap',name+'.png',TMP+name+'.bin'],capture_output=True,text=True); print(name,r.returncode,(r.stdout+r.stderr).splitlines()[:1])
