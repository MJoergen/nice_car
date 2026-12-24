import numpy as np, math, random
from PIL import Image, ImageDraw
F=150.; W=320
def mix(a,b,t): return tuple(int(round(a[i]+(b[i]-a[i])*t)) for i in range(3))
def hx(s): return tuple(int(s[i:i+2],16) for i in (0,2,4))
# ---------------------------------------------------------------- 3D cars -> sprites
def raster(quads,yaw,cam,light,amb,ppm=110):
    """quads: (pts[n,3], colour, emissive). x right, y up, z forward. cam=(height,dist)."""
    c,s=math.cos(yaw),math.sin(yaw); H,D=cam; w,h=ppm*7,ppm*4
    img=np.zeros((h,w,4),np.uint8); zb=np.full((h,w),1e9)
    L=np.array(light,float); L/=np.linalg.norm(L)
    for pts,col,em in quads:
        p=np.array(pts,float); q=p.copy(); zc=p[:,2]-2.2
        q[:,0]=p[:,0]*c+zc*s; q[:,2]=-p[:,0]*s+zc*c+2.2
        n=np.cross(q[1]-q[0],q[2]-q[0]); ln=np.linalg.norm(n)
        if ln<1e-9: continue
        n/=ln; view=q.mean(0)-np.array([0,H,-D])
        if n@view>0: n=-n
        if em: rgb=col
        else:
            k=amb+(1-amb)*max(0,n@L)*1.15+0.12*max(0,n[1])
            rgb=tuple(min(255,int(v*k)) for v in col)
        Z=q[:,2]+D; X=w/2+q[:,0]/Z*D*ppm; Y=h*0.36-(q[:,1]-H)/Z*D*ppm*0.9
        Y=Y-(h*0.36+H*ppm*0.9)+h*0.95
        for i in range(1,len(p)-1):
            t=[0,i,i+1]; x,y,z=X[t],Y[t],Z[t]
            x0,x1=max(0,int(x.min())),min(w-1,int(x.max())+1); y0,y1=max(0,int(y.min())),min(h-1,int(y.max())+1)
            if x1<=x0 or y1<=y0: continue
            gx,gy=np.meshgrid(np.arange(x0,x1+1),np.arange(y0,y1+1))
            d=(y[1]-y[2])*(x[0]-x[2])+(x[2]-x[1])*(y[0]-y[2])
            if abs(d)<1e-6: continue
            a=((y[1]-y[2])*(gx-x[2])+(x[2]-x[1])*(gy-y[2]))/d; b=((y[2]-y[0])*(gx-x[2])+(x[0]-x[2])*(gy-y[2]))/d; g=1-a-b
            zz=1/(a/z[0]+b/z[1]+g/z[2]+1e-12); m=(a>=-1e-3)&(b>=-1e-3)&(g>=-1e-3)&(zz<zb[y0:y1+1,x0:x1+1])
            zb[y0:y1+1,x0:x1+1][m]=zz[m]; img[y0:y1+1,x0:x1+1][m]=(*rgb,255)
    im=Image.fromarray(img); bb=im.getbbox(); im=im.crop(bb)
    im.info['m']=im.width/ppm; return im
def box(x0,x1,y0,y1,z0,z1,c,em=0):
    P=lambda *a:[(x,y,z) for x,y,z in a]
    return [(P((x0,y0,z0),(x1,y0,z0),(x1,y1,z0),(x0,y1,z0)),c,em),(P((x0,y0,z1),(x1,y0,z1),(x1,y1,z1),(x0,y1,z1)),c,em),
     (P((x0,y0,z0),(x0,y0,z1),(x0,y1,z1),(x0,y1,z0)),c,em),(P((x1,y0,z0),(x1,y0,z1),(x1,y1,z1),(x1,y1,z0)),c,em),
     (P((x0,y1,z0),(x1,y1,z0),(x1,y1,z1),(x0,y1,z1)),c,em)]
def rq(x0,x1,y0,y1,z,c,em=0): return [([(x0,y0,z),(x1,y0,z),(x1,y1,z),(x0,y1,z)],c,em)]
def wheels(zs,x=.93,r=.34):
    o=[]
    for z in zs:
        for s in(-1,1):
            a=[i*math.pi/7 for i in range(15)]
            for i in range(14):
                p=[(z+r*math.cos(t),r+r*math.sin(t)) for t in(a[i],a[i+1])]
                o.append(([(s*x,p[0][1],p[0][0]),(s*x,p[1][1],p[1][0]),(s*(x-.3),p[1][1],p[1][0]),(s*(x-.3),p[0][1],p[0][0])],(46,46,54),0))
            for rr,cc,e in((r,(38,38,44),0),(r*.66,(190,194,204),0),(r*.2,(70,70,80),.01)):
                o.append(([(s*(x+e+(r-rr)*.05),r+rr*math.sin(t),z+rr*math.cos(t)) for t in a[:-1]],cc,0))
    return o
def car(col,kind='sport',lights=False,brake=False,yaw=0,cam=(2.3,7),light=(-.5,1,-.7),amb=.45,stripe=None):
    col2=stripe or col; q=[]
    if kind in('truck','van'):
        L,Hh=(8,3.3) if kind=='truck' else (4.8,2.2)
        q+=box(-1.15,1.15,.65,Hh,0,L-1.6,col); q+=box(-1.05,1.05,.45,Hh*.78,L-1.5,L,col2)
        q+=box(-1.1,1.1,.4,.62,0,L,(50,50,58)); q+=rq(-.95,.95,Hh*.48,Hh*.72,L+.01,(50,70,95))
        q+=rq(-1.0,-.03,.8,Hh-.15,-.01,mix(col,(0,0,0),.1)); q+=rq(.03,1.0,.8,Hh-.15,-.01,mix(col,(0,0,0),.1))
        q+=rq(-1.1,1.1,1.5,1.75,-.02,col2)
        for s in(-1,1):
            q+=rq(s*1.08,s*.8,.45,.62,-.02,(255,50,40),1); q+=rq(s*.95,s*.6,.65,.85,L+.03,(255,250,210),1)
        return raster(q+wheels((1,2,L-1) if kind=='truck' else (.9,3.9),1.1,.42),yaw,cam,light,amb,80)
    st=[(0,.90,.30,.86),(.35,.95,.2,.93),(1.2,.97,.17,.90),(2.3,.92,.17,.82),(3.0,.95,.17,.78),(3.7,.93,.18,.66),(4.25,.78,.22,.5)]
    if kind=='sedan': st=[(0,.86,.3,.93),(.35,.89,.2,.97),(1.2,.9,.18,.95),(2.3,.9,.18,.92),(3.0,.9,.18,.9),(3.9,.88,.18,.8),(4.35,.8,.22,.66)]
    def sec(z,w,b,t):
        r=[(w*.93,b),(w,b+(t-b)*.35),(w*.99,b+(t-b)*.65),(w*.86,t),(0,t+.03)]
        return [(x,y,z) for x,y in r]+[(-x,y,z) for x,y in r[-2::-1]]
    S=[sec(*a) for a in st]
    for A,B in zip(S,S[1:]):
        for i in range(8): q.append(([A[i],A[i+1],B[i+1],B[i]],col2 if (kind=='sedan' and stripe and i in(1,2,5,6)) else col,0))
    q.append((S[0],col,0)); q.append((S[-1],col,0))
    G=(44,62,88)
    if kind=='sedan': zb,zr1,zr2,zf,yb,yr,wb,wr=.75,1.35,2.5,3.15,.95,1.46,.8,.62
    else: zb,zr1,zr2,zf,yb,yr,wb,wr=.55,1.55,2.15,3.05,.91,1.22,.8,.56
    a=lambda s,z,w,y:(s*w,y,z)
    q.append(([a(-1,zb,wb,yb),a(1,zb,wb,yb),a(1,zr1,wr,yr),a(-1,zr1,wr,yr)],G,0))
    q.append(([a(-1,zr1,wr,yr),a(1,zr1,wr,yr),a(1,zr2,wr,yr),a(-1,zr2,wr,yr)],col,0))
    q.append(([a(-1,zf,wb,yb-.1),a(1,zf,wb,yb-.1),a(1,zr2,wr,yr),a(-1,zr2,wr,yr)],G,0))
    for s in(-1,1): q.append(([a(s,zb,wb,yb),a(s,zr1,wr,yr),a(s,zr2,wr,yr),a(s,zf,wb,yb-.1)],mix(G,(0,0,0),.25),0))
    R=(255,70,50) if (lights or brake) else (190,24,30); e=1
    q+=rq(-.80,.80,.2,.42,-.03,(34,34,42)); q+=rq(-.24,.24,.47,.60,-.03,(232,228,200))
    if kind=='sport':
        q+=rq(-.86,.86,.64,.80,-.02,(30,28,36))
        for s in(-1,1):
            q+=rq(s*.84,s*.58,.655,.785,-.04,R,e); q+=rq(s*.54,s*.36,.655,.785,-.04,mix(R,(0,0,0),.12),e)
            q+=rq(s*.52,s*.36,.24,.35,-.05,(170,172,184)); q+=box(s*.7,s*.62,.88,1.08,.08,.3,(40,40,48))
        q+=box(-.94,.94,1.07,1.13,-.05,.36,col)
        if stripe:
            for s in(-1,1): q+=[([(s*.1,yr+.01,zr1),(s*.26,yr+.01,zr1),(s*.26,yr+.01,zr2),(s*.1,yr+.01,zr2)],stripe,0)]; q+=[([(s*.1,1.14,-.05),(s*.26,1.14,-.05),(s*.26,1.14,.36),(s*.1,1.14,.36)],stripe,0)]
    else:
        for s in(-1,1): q+=rq(s*.80,s*.5,.62,.82,-.03,R,e)
    zf=st[-1][0]+.02
    for s in(-1,1): q+=rq(s*.74,s*.42,.36,.5,zf,(255,250,215),1)
    q+=rq(-.38,.38,.27,.42,zf,(30,30,36))
    if kind=='sedan' and stripe:
        q+=box(-.55,-.04,1.47,1.63,1.75,2.0,(60,110,255),1)+box(.04,.55,1.47,1.63,1.75,2.0,(255,50,60),1)
    return raster(q+wheels((.82,3.35),.93),yaw,cam,light,amb)
# ---------------------------------------------------------------- scenery sprites
def cv(w,h): im=Image.new('RGBA',(w,h)); return im,ImageDraw.Draw(im)
def fin(im,m): im=im.crop(im.getbbox()); im.info['m']=m; return im
def tree(seed,cols,m=6):
    r=random.Random(seed); im,d=cv(400,480); d.polygon([(185,470),(215,470),(208,280),(192,280)],fill=(84,58,40))
    B=[(200+r.gauss(0,70),190+r.gauss(0,60),r.uniform(45,75)) for _ in range(26)]
    for k,c in enumerate(cols):
        for x,y,s in B:
            s2=s*(1-.2*k); d.ellipse([x-s2-k*13,y-s2-k*17,x+s2-k*13,y+s2-k*17],fill=c)if k<2 or r.random()<.5 else 0
    return fin(im,m)
def pine(cols,m=4):
    im,d=cv(300,520); d.rectangle([138,430,162,515],fill=(74,50,36))
    for i in range(5):
        y=20+i*82; w=52+i*22; d.polygon([(150,y-10),(150-w,y+128),(150+w,y+128)],fill=cols[0]); d.polygon([(150,y-10),(150-w,y+128),(150-w*.1,y+112)],fill=cols[1])
    return fin(im,m)
def palm(cols,m=6,seed=1):
    im,d=cv(480,560); P=[(235+40*math.sin(t/12*1.5),550-t*32) for t in range(13)]
    d.line(P,fill=(92,60,52),width=20); d.line([(x-5,y) for x,y in P],fill=(140,94,70),width=7); x,y=P[-1]
    for k,a in enumerate([-175,-150,-120,-60,-30,-5,20,160]):
        q=[]; n=12
        for i in range(n+1):
            t=i/n; q.append((x+math.cos(math.radians(a))*200*t,y+math.sin(math.radians(a))*170*t+150*t*t))
        for i in range(n): d.line([q[i],(q[i][0]+(-8 if q[-1][0]<x else 8),q[i][1]+58*(1-i/n)+12)],fill=cols[0],width=15)
        d.line(q,fill=cols[1],width=11)
    return fin(im,m)
def cactus(cols,m=2.4):
    im,d=cv(260,400)
    for b in([105,20,155,400],[25,130,60,240],[25,215,120,250],[200,90,235,210],[140,180,235,215]): d.rounded_rectangle(b,17,fill=cols[0]); d.line([(b[0]+10,b[1]+12),(b[0]+10,b[3]-12)],fill=cols[1],width=9)
    return fin(im,m)
def chevron(left,m=2.6,c=((235,235,235),(200,30,40))):
    im,d=cv(320,300); d.rectangle([40,150,58,300],fill=(110,110,120)); d.rectangle([262,150,280,300],fill=(110,110,120)); d.rectangle([0,20,320,170],fill=c[0])
    for i in range(3):
        x=18+i*100; p=[(0,0),(38,0),(78,62),(38,124),(0,124),(40,62)]
        d.polygon([((x+78-a) if left else (x+a),33+b) for a,b in p],fill=c[1])
    return fin(im,m)
def lamp(right,m=3):
    im,d=cv(260,620); d.rectangle([20,20,34,620],fill=(92,96,120)); d.line([(27,26),(200,12)],fill=(92,96,120),width=12); d.rectangle([180,8,250,30],fill=(255,240,180))
    if not right: im=im.transpose(Image.FLIP_LEFT_RIGHT)
    return fin(im,m)
def board(t,bg,fg,m=7):
    im,d=cv(56,40); d.rectangle([8,24,10,39],fill=(90,90,100)); d.rectangle([45,24,47,39],fill=(90,90,100)); d.rectangle([0,0,55,25],fill=fg); d.rectangle([1,1,54,24],fill=bg)
    text(im,(28-len(t)*3,9),t,fg); im=im.resize((448,320),0); im.info['m']=m; im.info['px']=56; return im
# ---------------------------------------------------------------- font / HUD
G5={k:v.split() for k,v in {'0':"01110 10001 10011 10101 11001 10001 01110",'1':"00100 01100 00100 00100 00100 00100 01110",'2':"01110 10001 00001 00110 01000 10000 11111",'3':"11110 00001 00001 01110 00001 00001 11110",'4':"00010 00110 01010 10010 11111 00010 00010",'5':"11111 10000 11110 00001 00001 10001 01110",'6':"01110 10000 10000 11110 10001 10001 01110",'7':"11111 00001 00010 00100 01000 01000 01000",'8':"01110 10001 10001 01110 10001 10001 01110",'9':"01110 10001 10001 01111 00001 00001 01110",
'A':"01110 10001 10001 11111 10001 10001 10001",'B':"11110 10001 10001 11110 10001 10001 11110",'C':"01111 10000 10000 10000 10000 10000 01111",'D':"11110 10001 10001 10001 10001 10001 11110",'E':"11111 10000 10000 11110 10000 10000 11111",'F':"11111 10000 10000 11110 10000 10000 10000",'G':"01111 10000 10000 10011 10001 10001 01111",'H':"10001 10001 10001 11111 10001 10001 10001",'I':"01110 00100 00100 00100 00100 00100 01110",'K':"10001 10010 10100 11000 10100 10010 10001",'L':"10000 10000 10000 10000 10000 10000 11111",'M':"10001 11011 10101 10101 10001 10001 10001",'N':"10001 11001 10101 10011 10001 10001 10001",'O':"01110 10001 10001 10001 10001 10001 01110",'P':"11110 10001 10001 11110 10000 10000 10000",'R':"11110 10001 10001 11110 10100 10010 10001",'S':"01111 10000 10000 01110 00001 00001 11110",'T':"11111 00100 00100 00100 00100 00100 00100",'U':"10001 10001 10001 10001 10001 10001 01110",'V':"10001 10001 10001 10001 10001 01010 00100",'W':"10001 10001 10001 10101 10101 11011 10001",'X':"10001 10001 01010 00100 01010 10001 10001",'Y':"10001 10001 01010 00100 00100 00100 00100",'J':"00111 00010 00010 00010 00010 10010 01100",'Q':"01110 10001 10001 10001 10101 10010 01101",'Z':"11111 00001 00010 00100 01000 10000 11111",
':':"0 1 0 0 0 1 0",'.':"0 0 0 0 0 0 1",'/':"001 001 010 010 010 100 100",' ':"000 000 000 000 000 000 000",'+':"00000 00100 00100 11111 00100 00100 00000",'-':"0000 0000 0000 1111 0000 0000 0000",'!':"1 1 1 1 1 0 1"}.items()}
def tw(s,k=1): return sum((len(G5[c][0])+1)*k for c in s)-k
def text(im,xy,s,col,k=1,sh=(12,12,24),right=False):
    px=im.load(); x,y=xy
    if right: x-=tw(s,k)
    for pas in(0,1):
        cx=x
        for ch in s:
            for r,row in enumerate(G5[ch]):
                for c,b in enumerate(row):
                    if b=='1':
                        for i in range(k):
                            for j in range(k):
                                u,v=cx+c*k+i,y+r*k+j
                                for du,dv in ([(0,0)] if pas else [(1,1),(1,0),(0,1)]):
                                    if (pas or sh) and 0<=u+du<im.width and 0<=v+dv<im.height: px[u+du,v+dv]=(col if pas else sh)+((255,) if im.mode=='RGBA' else ())
            cx+=(len(G5[ch][0])+1)*k
def panel(im,b,t=.55,c=(10,12,28)):
    a=np.array(im); x0,y0,x1,y1=b; a[y0:y1,x0:x1]=(a[y0:y1,x0:x1]*(1-t)+np.array(c)*t).astype(np.uint8); im.paste(Image.fromarray(a))
def tach(im,cx,cy,r,rpm,speed,gear,ac):
    d=ImageDraw.Draw(im)
    N=22
    for i in range(N):
        a=math.radians(150+240*i/(N-1)); on=i/(N-1)<=rpm; c=((255,60,50) if i>N*.82 else ac) if on else (62,66,88)
        p=lambda q,da:(cx+math.cos(a+da)*q,cy+math.sin(a+da)*q)
        d.polygon([p(r,-.07),p(r,.07),p(r-6,.07),p(r-6,-.07)],fill=c)
    text(im,(cx-tw(speed,2)//2,cy-9),speed,(255,255,255),2); text(im,(cx-tw('KM/H')//2,cy+8),'KM/H',(190,196,214)); text(im,(cx-2,cy+19),gear,(255,214,70))
def minimap(im,x,y,pts,dots,s=1.):
    d=ImageDraw.Draw(im); P=[(x+a*s,y+b*s) for a,b in pts]; P.append(P[0]); d.line(P,fill=(16,18,34),width=5); d.line(P,fill=(226,230,240),width=2)
    for t,c in dots:
        i=int(t*(len(P)-1)); u,v=P[i]; d.rectangle([u-2,v-2,u+2,v+2],fill=(12,12,24)); d.rectangle([u-1,v-1,u+1,v+1],fill=c)
def smooth(c,n=8):
    o=[];L=len(c)
    for i in range(L):
        p=[np.array(c[(i+k-1)%L],float) for k in range(4)]
        for j in range(n):
            t=j/n; o.append(tuple(.5*((2*p[1])+(-p[0]+p[2])*t+(2*p[0]-5*p[1]+4*p[2]-p[3])*t*t+(-p[0]+3*p[1]-3*p[2]+p[3])*t**3)))
    return o
# ---------------------------------------------------------------- road view
class View:
    def __init__(s,h,hz,th,curve,hill,camx=0,camh=3.2,pos=0,f=F,w=W,back=None,headl=0,RW=5.6):
        s.w,s.h,s.f=w,h,f; s.n=0; s.sp=[]; a=np.zeros((h,w,3),np.uint8); s.th=th
        s.a=a; 
        if back is not None: a[:]=np.array(back.convert('RGB').crop((0,0,w,h)))
        SEG=4.; N=90; x=0;dx=0;y0=hill(0); s.P=[]
        for i in range(N+1):
            z=max(i*SEG-(pos%1)*SEG,.9); s.P.append((z,x-camx,hill(z)-y0-camh)); dx+=curve(z)*.05; x+=dx
        clip=h; s.clip=[]; s.hz=hz; X=np.arange(w)
        pr=lambda p:(w/2+f*p[1]/p[0], hz-f*p[2]/p[0], f/p[0])
        for i in range(N):
            s.clip.append(clip); A=pr(s.P[i]);B=pr(s.P[i+1]); y1,y2=A[1],B[1]
            top=max(0,int(math.ceil(y2))); 
            if top>=clip: continue
            fog=min(1,(i/N)**1.3)*th['fogk']; fog=round(fog*10)/10
            j=int(i+pos); alt=(j//2)%2; g=th['grass'][alt];rd=th['road'][alt];ru=th['rumble'][(j//2)%2]
            for y in range(top,clip):
                t=0 if y1==y2 else min(1,max(0,(y1-y)/(y1-y2))); 
                ia,ib=A[2],B[2]; k=ia+(ib-ia)*t; cx=A[0]+(B[0]-A[0])*t; hw=RW*k
                c=lambda q:mix(q,th['fog'],fog)
                a[y,:]=c(g)
                def run(l,r,q):
                    l,r=max(0,int(round(l))),min(w,int(round(r)))
                    if r>l: a[y,l:r]=c(q)
                run(cx-hw*1.32,cx+hw*1.32,th['verge'][alt]); run(cx-hw*1.13,cx+hw*1.13,ru); run(cx-hw,cx+hw,rd)
                if headl:
                    zz=f/k
                    if 3<zz<46:
                        q=min(1,(46-zz)/26)*headl; l=1.0+zz*.085; mm=w/2+(16*4.35/zz)+ (cx-w/2)*min(1,zz/46)
                        L2=max(cx-hw,mm-l*k*1.0); R2=min(cx+hw,mm+l*k*1.0); 
                        for e,g2 in((1,.13),(.8,.24),(.55,.34)):
                            run(max(cx-hw,mm-l*k*e),min(cx+hw,mm+l*k*e),mix(rd,(236,224,170),round(q*g2*10)/10))
                run(cx-hw*.95,cx-hw*.925,th['line']); run(cx+hw*.925,cx+hw*.95,th['line'])
                if (j//2)%2==0:
                    for o in(-1/3,1/3): run(cx+hw*o-hw*.013,cx+hw*o+hw*.013+.5,th['line'])
            clip=top
        s.top=clip; s.pr=pr
    def at(s,z,off):
        for i in range(len(s.P)-1):
            if s.P[i][0]<=z<s.P[i+1][0]:
                A,B=s.P[i],s.P[i+1]; t=(z-A[0])/(B[0]-A[0]); p=(z,A[1]+(B[1]-A[1])*t+off,A[2]+(B[2]-A[2])*t); return s.pr(p)+(s.clip[i],i)
    def add(s,im,z,off,scale=1,shadow=False,fogm=1,glow=None): s.sp.append((z,im,off,scale,shadow,fogm,glow))
    def draw(s):
        img=Image.fromarray(s.a); s.im=img
        for z,sp,off,sc,sh,fm,glow in sorted(s.sp,key=lambda q:-q[0]):
            r=s.at(z,off)
            if not r: continue
            x,y,k,cl,i=r; w=sp.info['m']*sc*k; w=2**(round(math.log2(max(w,1))*4)/4); w=sp.info.get('px') or max(2,int(round(w))); h=max(2,int(round(w*sp.height/sp.width)))
            if x+w/2<0 or x-w/2>s.w: continue
            fog=round(min(1,(i/90)**1.3)*s.th['fogk']*fm*8)/8
            put(s,sp,int(round(x-w/2)),int(round(y-h)),w,h,fog,int(cl),sh)
            if glow: glow(s.im,x,y,k)
        return s.im
def put(s,sp,x,y,w,h,fog=0,clip=999,shadow=False):
    q=sp.resize((w,h),Image.BOX if w<sp.width else 0); a=np.array(q); m=a[...,3]>=120; rgb=a[...,:3]
    if m.any() :
        z=Image.fromarray(rgb).quantize(15,method=Image.MEDIANCUT,dither=0).convert('RGB') if False else Image.fromarray(np.where(m[...,None],rgb,rgb[m][0])).quantize(15,dither=0).convert('RGB')
        rgb=np.array(z).astype(float)
    rgb=rgb*(1-fog)+np.array(s.th['fog'])*fog
    d=np.array(s.im); H,W_=d.shape[:2]
    if shadow:
        hh=max(1,h//9)
        for r in range(-hh,hh//2+1):
            yy=y+h-1+r; e=int(w*.54*math.sqrt(max(0,1-(r/(hh+.5))**2)))
            if 0<=yy<min(H,clip): l,rr=max(0,x+w//2-e),min(W_,x+w//2+e); d[yy,l:rr]=(d[yy,l:rr]*.42).astype(np.uint8)
    for j in range(h):
        yy=y+j
        if not 0<=yy<min(H,clip): continue
        l=max(0,-x); r=min(w,W_-x)
        if r>l: mm=m[j,l:r]; d[yy,x+l:x+r][mm]=rgb[j,l:r][mm].astype(np.uint8)
    for v in range(0,h,32):
        for u in range(0,w,32):
            if m[v:v+32,u:u+32].any() and 0<=x+u+31 and x+u<W_ and y+v<min(H,clip): s.n+=1
    s.im=Image.fromarray(d)
BAY=np.array([[0,8,2,10],[12,4,14,6],[3,11,1,9],[15,7,13,5]])/16
def sky(stops,h,bands=22):
    im=np.zeros((h,W,3),np.uint8); cols=[]
    for i in range(bands):
        t=i/(bands-1)
        for (a,c),(b,e) in zip(stops,stops[1:]):
            if a<=t<=b: cols.append(mix(c,e,(t-a)/(b-a))); break
    for y in range(h):
        for x in range(W): im[y,x]=cols[min(bands-1,int(y/h*(bands-1)+BAY[y%4,x%4]))]
    return Image.fromarray(im)
def ridge(d,base,amp,col,seed,step=1,lit=None,rough=1):
    r=random.Random(seed); ph=[(r.uniform(0,6),r.uniform(.6,1.4)*f,1/f**.8) for f in(1,2.3,4.7,9,17)]
    prev=None
    for x in range(W):
        y=base-amp*sum(w*math.sin(x/W*6.28*f*.8+p) for p,f,w in ph)*.5*rough
        d.line([(x,y),(x,256)],fill=col)
        if lit and prev is not None and y<prev: d.line([(x,y),(x,y+3+(prev-y)*5)],fill=lit)
        prev=y
def cloud(im,x,y,s,seed,c):
    r=random.Random(seed); d=ImageDraw.Draw(im); B=[(x+r.uniform(-1,1)*s*2,y-r.uniform(0,.5)*s,r.uniform(.35,.75)*s) for _ in range(12)]
    for k,cc in enumerate(c):
        for u,v,q in B: d.ellipse([u-q*1.5-k,v-q*.6-k*2,u+q*1.5-k*2,min(y+2-k*2,v+q*.6-k*2)] if v+q*.6-k*2>v-q*.6-k*2 and min(y+2-k*2,v+q*.6-k*2)>v-q*.6-k*2 else [u,v,u,v],fill=cc)
def puff(im,x,y,n,seed,c):
    r=random.Random(seed); d=ImageDraw.Draw(im)
    for i in range(n):
        t=i/n; u=x+r.gauss(0,5+9*t); v=y-r.uniform(0,3+9*t); q=r.uniform(1.5,3+3*t); d.ellipse([u-q*1.4,v-q,u+q*1.4,v+q],fill=c[r.randrange(len(c))])
def save(im,name):
    p=im.convert('RGB').quantize(256,method=Image.MEDIANCUT,dither=0); n=len(p.convert('RGB').getcolors()); p.convert('RGB').save(name+'.png'); p.convert('RGB').resize((im.width*4,im.height*4),0).save(name+'_x4.png'); return n
OUT=smooth([(4,14),(14,3),(30,8),(42,2),(52,14),(44,24),(34,20),(28,32),(12,34),(8,24)])
W_=(255,255,255); Y_=(255,214,70)
# ================================================================ 1. day
def day():
    th=dict(grass=((98,166,64),(76,140,52)),verge=((150,146,92),(138,134,84)),road=((108,110,120),(97,99,109)),rumble=((226,48,44),(240,240,240)),line=(236,236,236),fog=(176,208,226),fogk=.62)
    bg=sky([(0,hx('2a6fd0')),(.6,hx('7fbcf0')),(1,hx('d6ecf6'))],112); b=Image.new('RGB',(W,256)); b.paste(bg); 
    for a in((60,40,15,3),(236,30,18,8),(160,58,9,5),(300,64,8,2)): cloud(b,*a,((196,214,236),(238,244,252),(255,255,255)))
    d=ImageDraw.Draw(b); ridge(d,86,17,(122,152,190),5,lit=(156,182,212)); ridge(d,98,9,(98,146,128),9,lit=(118,164,136)); ridge(d,104,4,(74,128,70),3)
    v=View(256,108,th,lambda z:0 if z<24 else .75,lambda z:-1.6*math.sin(z/62)+z*.018,camx=.9,pos=5,back=b)
    T=[tree(i,((34,84,40),(52,116,48),(92,156,62))) for i in range(4)]; P=pine(((30,84,58),(52,118,74))); r=random.Random(4)
    for i in range(34):
        z=11+i*8.5; s=-1 if i%2 else 1; v.add(P if r.random()<.4 else T[i%4],z+r.uniform(-2,2),s*r.uniform(10,15),r.uniform(.8,1.15))
    for z in(46,56,66,76): v.add(chevron(False),z,-8.2)
    v.add(board('NICE 32',(24,60,150),(255,255,255)),22,10.5)
    v.add(car((250,196,30),yaw=.13),12.5,3.3,1.2,True); v.add(car((40,120,226),yaw=.2),24,-.4,1.2,True); v.add(car((240,240,244),yaw=.25,stripe=(30,150,80)),43,2.6,1.2,True)
    v.draw(); puff(v.im,104,233,30,3,((206,206,214),(184,186,198),(224,224,230)))
    pl=car((222,34,40),yaw=.2,brake=True,stripe=(248,248,248),cam=(2.5,6)); w=94; h=int(w*pl.height/pl.width); put(v,pl,158-w//2,238-h,w,h,0,999,True)
    im=v.im
    panel(im,(4,4,62,37)); text(im,(9,8),'4',Y_,3); text(im,(27,9),'TH',Y_); text(im,(27,21),'/ 8',W_)
    text(im,(130,6),'LAP 2/3',W_); text(im,(125,16),'1:07.42',Y_,1); text(im,(112,28),'BEST 1:31.08',(196,220,255))
    panel(im,(252,4,316,46)); minimap(im,257,7,OUT,((.60,(120,230,120)),(.86,W_),(.81,(60,140,255)),(.76,(250,196,30)),(.70,(255,60,60))))
    panel(im,(251,186,317,250)); tach(im,284,219,29,.8,'187','4',(90,220,120))
    text(im,(8,244),'+0.24 NEXT CAR',(255,255,255))
    return im,v.n
# ================================================================ 2. night pursuit
def halo(im,x,y,r,c,k=.6,sq=1.):
    a=np.array(im).astype(float); yy,xx=np.mgrid[:a.shape[0],:a.shape[1]]; q=np.clip(1-np.sqrt((xx-x)**2+((yy-y)/sq)**2)/r,0,1); 
    q=np.floor(q*4+BAY[yy%4,xx%4]*.99)/4*k; q=q[...,None]; im.paste(Image.fromarray(np.clip(a+np.array(c)*q,0,255).astype(np.uint8)))
def city(b,base,seed,layers):
    r=random.Random(seed); d=ImageDraw.Draw(b)
    for lo,hi,c,win,dens in layers:
        x=-4
        while x<W:
            w=r.randint(12,27); h=r.randint(lo,hi); d.rectangle([x,base-h,x+w-2,base+30],fill=c)
            if r.random()<.35: d.line([(x+w//2,base-h-9),(x+w//2,base-h)],fill=c); d.point((x+w//2,base-h-9),fill=(255,70,70))
            wc=r.choice(win)
            for yy in range(base-h+3,base,4):
                for xx in range(x+2,x+w-4,3):
                    if r.random()<dens: d.line([(xx,yy),(xx+1,yy)],fill=wc)
            x+=w
def night():
    th=dict(grass=((22,26,48),(26,30,54)),verge=((52,54,78),(46,48,72)),road=((44,46,66),(40,42,62)),rumble=((190,150,50),(38,38,56)),line=(190,190,206),fog=(42,34,82),fogk=.75)
    b=Image.new('RGB',(W,256)); b.paste(sky([(0,hx('060818')),(.55,hx('1a1444')),(.85,hx('5a2468')),(1,hx('a83c70'))],118)); r=random.Random(3); d=ImageDraw.Draw(b)
    for _ in range(50): d.point((r.randrange(W),r.randrange(60)),fill=r.choice(((150,160,220),(220,226,255))))
    city(b,112,8,[(28,58,(38,26,76),((112,84,150),(140,96,140)),.35),(12,40,(18,16,46),((255,206,110),(120,200,255),(255,150,90)),.42)])
    v=View(256,112,th,lambda z:0 if z<34 else -.62,lambda z:.7*math.sin(z/50),camx=-1.0,pos=2,back=b,headl=1)
    for i in range(9):
        z=13+i*17
        for s in(-1,1):
            v.add(lamp(s<0),z+(s>0)*8,s*(8.6-1.2),1.5,fogm=.6)
    for z in(62,72,82): v.add(chevron(True,c=((250,190,40),(30,26,40))),z,7.8,fogm=.4)
    v.add(board('OPEN',(210,30,120),(255,220,250)),30,-12.5,fogm=.3); v.add(board('FUEL',(10,90,120),(120,255,240)),44,14,fogm=.3)
    K=dict(light=(-.2,1,-.5),amb=.34)
    v.add(car((150,156,170),'truck',stripe=(196,96,30),**K),27,3.6,1.1,True)
    onc=car((60,130,120),'sedan',yaw=math.pi-.08,cam=(2.3,9),**K)
    v.add(onc,50,-3.7,1.2,True,fogm=.5)
    v.draw(); im=v.im
    for i in range(9):
        for s in(-1,1):
            z=13+i*17+(s>0)*8; p=v.at(z,s*7.4)
            if p and p[2]<14: halo(im,p[0]-s*p[2]*1.65,p[1]-p[2]*10.75,max(4,p[2]*2.6),(255,210,130),.55); 
            if p and p[1]<p[3]+1: halo(im,p[0]-s*p[2]*2.4,p[1],max(4,p[2]*4.2),(120,96,60),.5,.28)
    p=v.at(50,-3.7)
    for s in(-1,1): halo(im,p[0]+s*p[2]*.75,p[1]-p[2]*.6,11,(255,246,210),.9)
    v.im=im
    pol=car((236,238,246),'sedan',lights=True,stripe=(28,34,70),yaw=.30,cam=(2.6,6),**K); w=88; h=int(w*pol.height/pol.width); put(v,pol,14,243-h,w,h,0,999,True)
    im=v.im; halo(im,46,243-h+3,38,(40,90,255),.75); halo(im,72,243-h+3,34,(255,40,60),.6); v.im=im
    pl=car((30,196,190),yaw=-.12,lights=True,cam=(2.5,6),stripe=(20,30,50),**K); w=92; h=int(w*pl.height/pl.width); put(v,pl,176-w//2,238-h,w,h,0,999,True); im=v.im
    for s in(-1,1): halo(im,176+s*31,238-h*.52,13,(255,40,40),.7)
    # mirror
    mb=Image.new('RGB',(104,26),(20,16,48)); d=ImageDraw.Draw(mb); d.rectangle([0,0,103,9],fill=(40,24,72))
    m=View(26,9,th,lambda z:.4 if z>12 else 0,lambda z:0,camh=2.4,pos=1,f=62,w=104,back=mb); 
    pf=car((236,238,246),'sedan',stripe=(28,34,70),yaw=math.pi,cam=(2.3,9),**K); m.add(pf,6.5,-2,1.5,fogm=0); m.add(pf,9,3,1.5,fogm=0); mi=m.draw()
    for z,o in((6.5,-2),(9,3)): 
        p=m.at(z,o); halo(mi,p[0]-p[2]*.7,p[1]-p[2]*2.2,7,(60,110,255),.9); halo(mi,p[0]+p[2]*.7,p[1]-p[2]*2.2,7,(255,50,60),.9)
    d=ImageDraw.Draw(im); d.rectangle([105,3,214,34],fill=(14,14,26)); d.rectangle([106,4,213,33],outline=(96,100,124)); im.paste(mi,(108,6))
    panel(im,(4,4,78,38)); text(im,(9,8),'PURSUIT',(255,90,90)); text(im,(9,18),'2:14.60',Y_)
    for i in range(5): d.rectangle([9+i*13,28,18+i*13,33],fill=(60,130,255) if i<3 else (50,52,74))
    panel(im,(240,4,316,38)); text(im,(245,8),'SAFE ZONE',(150,240,220)); text(im,(245,18),'1.8 KM',W_); d.rectangle([245,29,311,33],fill=(50,52,74)); d.rectangle([245,29,290,33],fill=(90,230,170))
    panel(im,(251,186,317,250)); tach(im,284,219,29,.93,'231','5',(70,210,255))
    return im,v.n+m.n
# ================================================================ 3. dusk split
def split():
    th=dict(grass=((206,122,72),(194,110,66)),verge=((172,96,66),(160,88,62)),road=((98,76,92),(92,70,86)),rumble=((236,220,190),(150,50,56)),line=(250,224,180),fog=(250,160,104),fogk=.7)
    out=Image.new('RGB',(W,256)); tot=0; K=dict(light=(.8,.7,.35),amb=.5)
    b=Image.new('RGB',(W,256)); b.paste(sky([(0,hx('3a1e66')),(.45,hx('b03a72')),(.8,hx('f47a4c')),(1,hx('ffd27a'))],56)); 
    def back(sx,seed,off):
        c=b.copy(); d=ImageDraw.Draw(c); d.ellipse([sx-15,20,sx+15,50],fill=(255,236,150))
        for y in(38,42,46): d.line([(sx-16,y),(sx+16,y)],fill=(248,140,84))
        r=random.Random(seed)
        for x,w,h in((off,46,18),(off+70,24,26),(off+150,60,14),(off+232,30,22)):
            x=x%340-20; d.polygon([(x-6,56),(x,48-h+8),(x+3,48-h),(x+w-4,48-h),(x+w,48-h+9),(x+w+9,56)],fill=(150,58,86)); d.polygon([(x+w*.6,56),(x+w*.62,48-h),(x+w-4,48-h),(x+w,48-h+9),(x+w+9,56)],fill=(196,84,84))
        d.rectangle([0,54,W,256],fill=(176,84,80)); return c
    pc=palm(((60,50,62),(104,84,70))); ca=cactus(((62,84,70),(128,130,84))); 
    red=(226,40,50); gr=(70,190,90)
    cfg=[(0,back(214,1,10),lambda z:0 if z<20 else -.8,lambda z:1.5*math.sin(z/40),-1.2,3,red,-.18,[((60,120,220),15,3.0,-.12),((240,170,40),34,-1.5,-.2)],('1ST',1,'2/3','204','4',.72),7),
         (128,back(120,2,120),lambda z:.0 if z<30 else .8,lambda z:-1.1*math.sin(z/34),1.6,6,gr,.04,[(red,17,-3.4,0),((240,170,40),40,1.4,.12)],('2ND',2,'2/3','196','4',.64),11)]
    for y,bk,cu,hi,cx,pos,col,yaw,opp,h_,sd in cfg:
        v=View(127,54,th,cu,hi,camx=cx,camh=2.55,pos=pos,back=bk,f=118); r=random.Random(sd)
        for i in range(26):
            z=9+i*9; s=-1 if i%2 else 1; v.add((pc,ca)[r.random()<.5],z,s*r.uniform(8.8,14),r.uniform(.8,1.1))
        for z in(44,54,64): v.add(chevron(cu(50)<0),z,(8 if cu(50)<0 else -8))
        for c,z,o,yw in opp: v.add(car(c,yaw=yw,lights=True,**K),z,o,1.2,True,fogm=.6)
        v.draw(); pl=car(col,yaw=yaw,lights=True,cam=(2.4,6),stripe=(250,240,220),**K); w=62; h=int(w*pl.height/pl.width); put(v,pl,160-w//2,121-h,w,h,0,999,True); im=v.im
        t,n,lap,sp,g,rp=h_; panel(im,(4,4,50,31)); text(im,(8,7),t,Y_,1); text(im,(8,18),'LAP '+lap,W_)
        panel(im,(262,97,317,124)); text(im,(312,101),sp,W_,2,right=True); text(im,(266,101),g,Y_); d=ImageDraw.Draw(im)
        for i in range(12): d.rectangle([266+i*4,118,268+i*4,121],fill=((255,70,50) if i>9 else (110,230,130)) if i/12<rp else (70,60,84))
        text(im,(6,115),'P'+str(n),col); tot+=v.n; out.paste(im,(0,y))
    d=ImageDraw.Draw(out); d.rectangle([0,126,W,129],fill=(16,14,28)); 
    panel(out,(256,4,316,46)); minimap(out,259,8,OUT,((.38,(240,170,40)),(.32,(60,120,220)),(.25,red),(.18,gr)))
    return out,tot
if __name__=='__main__':
    for f,n in((day,'1_day_race'),(night,'2_night_pursuit'),(split,'3_dusk_split_screen')):
        im,k=f(); print(n,'colours',save(im,n),'sprites',k)
