"""Draw the two mock-ups of a tunnel. Run it beside mock.py and hills.py."""
from hills import *
TW,CEIL,CAM=7.4,6.6,3.2      # half the width, the height, and the camera, in metres
DK=(16,15,26)
def tunnel(v,hz,i0,i1,rect,exit_glow=0):
    """The rings of segments i0 to i1, near to far, each inside what the nearer ones leave."""
    img=Image.fromarray(v.a); H=256
    def sx(i,m): return W/2+F*(v.P[i][1]+m)/v.P[i][0]
    def sy(i,e): return hz-F*(e-CAM)/v.P[i][0]
    for i in range(i0,i1):
        l,t,r,b=rect
        if r<=l or b<=t: break
        lay=img.copy(); d=ImageDraw.Draw(lay); j=i+5
        z=v.P[i][0]; q=max(0,1-(z-(v.P[i0][0] if i0 else 0))/95)
        q=max(q*.9,exit_glow*max(0,1-(v.P[i1][0]-z)/22)); q=round(q*8)/8
        lamp=j%3==0; s=(1.0 if lamp else .8)
        c=lambda k,s=s:mix(DK,tuple(min(255,int(x*s)) for x in k),q)
        def quad(p1,p2,k,):  # two (x,height) points, extruded from ring i to i+1
            d.polygon([(sx(i,p1[0]),sy(i,p1[1])),(sx(i,p2[0]),sy(i,p2[1])),(sx(i+1,p2[0]),sy(i+1,p2[1])),(sx(i+1,p1[0]),sy(i+1,p1[1]))],fill=k)
        quad((-TW,0),(TW,0),c((132,122,116))); quad((-5.6,0),(5.6,0),c((104,96,98)))
        for m in(-5.3,5.3): quad((m-.09,0),(m+.09,0),c((240,226,190),1))
        if j%2==0:
            for m in(-1.87,1.87): quad((m-.08,0),(m+.08,0),c((240,226,190),1))
        for sd in(-1,1):
            for e0,e1,k in((0,.9,(92,84,92)),(.9,1.35,(226,120,44)),(1.35,4.4,(196,178,150)),(4.4,CEIL,(138,122,116))): quad((sd*TW,e0),(sd*TW,e1),c(k))
        quad((-TW,CEIL),(TW,CEIL),c((96,86,92)))
        if lamp:
            for m in(-2.6,2.6): quad((m-.6,CEIL),(m+.6,CEIL),mix(DK,(255,236,170),max(q,.5)))
        box_=tuple(map(int,(l,t,r,b))); img.paste(lay.crop(box_),box_[:2])
        rect=(max(l,round(sx(i+1,-TW))),max(t,round(sy(i+1,CEIL))),min(r,round(sx(i+1,TW))),min(b,round(sy(i+1,0))))
    v.a=np.array(img); return rect
def dim(im,k,tint=(1.,.92,.84)):
    a=np.array(im).astype(float); lit=(a[...,0]>=235)&(a[...,1]<120); f=np.array(tint)*k
    a[...,:3]=np.where(lit[...,None],a[...,:3],a[...,:3]*f); o=Image.fromarray(a.astype(np.uint8)); o.info.update(im.info); return o
def hud(im,speed,gear,rpm,t):
    panel(im,(4,4,62,37)); text(im,(9,8),'4',Y_,3); text(im,(27,9),'TH',Y_); text(im,(27,21),'/ 8',W_)
    text(im,(130,6),'LAP 2/3',W_); text(im,(125,16),t,Y_)
    panel(im,(252,4,316,46)); minimap(im,257,7,OUT,((.60,(120,230,120)),(.86,W_),(.81,(60,140,255)),(.76,Yl),(.70,(255,60,60))))
    panel(im,(251,186,317,250)); tach(im,284,219,29,rpm,speed,gear,(90,220,120))
def player(v,yaw,k):
    pl=car((222,34,40),yaw=yaw,lights=k<1,stripe=(248,248,248),cam=(2.5,6)); pl=dim(pl,k) if k<1 else pl
    w=94; h=int(w*pl.height/pl.width); put(v,pl,160-w//2,238-h,w,h,0,999,True)
def entrance():
    hz=112; b=Image.new('RGB',(W,256)); b.paste(sky([(0,hx('2a6fd0')),(.6,hx('7fbcf0')),(1,hx('d6ecf6'))],hz+4))
    for a in((34,60,13,3),(292,72,12,8)): cloud(b,*a,((196,214,236),(238,244,252),(255,255,255)))
    d=ImageDraw.Draw(b); ridge(d,hz-22,17,(122,152,190),5,lit=(156,182,212)); ridge(d,hz-4,6,(74,128,70),3)
    v=View(256,hz,DAY,lambda z:0 if z<24 else 1.1,lambda z:0,camx=.3,pos=5,back=b); ip=5; zp=v.P[ip][0]; r=random.Random(12)
    gy=round(hz+F*CAM/zp); img=Image.fromarray(v.a); d=ImageDraw.Draw(img)
    # the hillside: a flat face at the portal's distance, over all that is beyond it
    top=[int(47+((x-172)/150)**2*52+3*math.sin(x/9)+2*math.sin(x/4.1)) for x in range(W)]
    for x in range(W):
        for y0,k in((0,(70,126,62)),(13,(62,112,58)),(30,(54,100,54))):
            y=top[x]+y0+int(2*math.sin(x/6+y0)); d.line([(x,min(y,gy-1)),(x,gy-1)],fill=k)
    for _ in range(16):                                         # rock
        x=r.randrange(20,300); y=r.randrange(top[x]+10,gy-4) if top[x]+10<gy-4 else gy-6; w=r.randint(5,13); d.polygon([(x-w,y+4),(x-w//2,y-3),(x+w//3,y-4),(x+w,y+4)],fill=(134,128,120)); d.line([(x-w//2,y-3),(x+w//3,y-4)],fill=(172,166,154))
    v.im=img; P=pine(((30,84,58),(52,118,74)),3)
    for x in(22,44,96,120,150,186,214,238,268,300): h=r.randint(15,24); put(v,P,x-h//3,top[x]-h+5+r.randint(0,8),int(h*.62),h)
    v.n=0; d=ImageDraw.Draw(v.im); X=lambda m:round(W/2+F*(v.P[ip][1]+m)/zp); Y=lambda e:round(hz-F*(e-CAM)/zp)
    d.rectangle([X(-11),Y(8.6),X(11),gy-1],fill=(168,164,158)); d.rectangle([X(-11.4),Y(9.1),X(11.4),Y(8.6)],fill=(206,202,192))
    for e in(1.4,2.8,4.2,5.6,7.0): d.line([(X(-11),Y(e)),(X(11),Y(e))],fill=(150,146,142))
    d.rectangle([X(-TW)-3,Y(CEIL)-3,X(TW)+2,gy-1],fill=(214,210,198))
    v.a=np.array(v.im); tunnel(v,hz,ip,60,(X(-TW),Y(CEIL),X(TW),gy)); im=Image.fromarray(v.a); text(im,((X(-11)+X(11))//2-tw('NICE TUNNEL')//2,Y(8.6)+3),'NICE TUNNEL',(60,58,66),sh=None); v.a=np.array(im)
    T=[tree(i,((34,84,40),(52,116,48),(92,156,62))) for i in range(4)]
    v.add(T[1],15,-15,1); v.add(T[2],13.5,14.5,1.05); v.add(P,17.5,16.5,1.6)
    v.add(board('LIGHTS',(24,60,150),(255,255,255)),16,-9.6,fogm=0)
    v.add(car(Yl,yaw=.04,lights=True),12,3.2,1.2,True,fogm=0); v.add(dim(car(Bl,lights=True,yaw=.06),.6),27,-1.6,1.2,True,fogm=0)
    v.draw(); player(v,.04,1); hud(v.im,'194','4',.84,'1:07.42'); return v.im,v.n
def inside():
    hz=108; v=View(256,hz,dict(DAY,fog=DK),lambda z:0 if z<8 else 1.7,lambda z:0,camx=.5,pos=5); n=13
    l,t,r,b=rect=tunnel(v,hz,0,n,(0,0,W,256),exit_glow=1)
    img=Image.fromarray(v.a); lay=img.copy(); d=ImageDraw.Draw(lay); z=v.P[n][0]; cx=W/2+F*v.P[n][1]/z     # the exit: daylight, pale with glare
    d.rectangle([l,t,r,hz],fill=(238,246,252)); d.rectangle([l,hz-3,r,hz],fill=(206,226,226)); d.rectangle([l,hz,r,b],fill=(202,224,176))
    k=F/z; d.polygon([(cx-5.6*k,b),(cx+5.6*k,b),(cx+9,hz),(cx+6,hz)],fill=(214,214,216)); d.line([(cx+7,hz+1),(cx,b)],fill=(255,255,255))
    img.paste(lay.crop((l,t,r,b)),(l,t)); d=ImageDraw.Draw(img); d.rectangle([l-1,t-1,r,b-1],outline=(255,240,206)); v.a=np.array(img)
    v.add(dim(car(Yl,yaw=.10,lights=True),.72),12.5,3.0,1.2,True,fogm=0); v.add(dim(car(Bl,yaw=.14,lights=True),.6),27,-1.4,1.2,True,fogm=0)
    v.draw(); player(v,.10,.74); hud(v.im,'208','5',.78,'1:12.86'); return v.im,v.n
if __name__=='__main__':
    for f,n in((entrance,'6_tunnel_entrance'),(inside,'7_tunnel_exit_ahead')):
        im,k=f(); print(n,save(im,n),'colours',k,'sprites')
