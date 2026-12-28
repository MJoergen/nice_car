import random
from mock import *
DAY=dict(grass=((98,166,64),(76,140,52)),verge=((150,146,92),(138,134,84)),road=((108,110,120),(97,99,109)),rumble=((226,48,44),(240,240,240)),line=(236,236,236),fog=(176,208,226),fogk=.62)
def prof(pts):
    """height from (z, slope) points, slope linear between them"""
    zs,ss=zip(*pts); Z=np.arange(0,400,.5); H=np.concatenate([[0],np.cumsum(np.interp(Z,zs,ss))*.5])
    return lambda z: float(np.interp(z,np.arange(len(H))*.5,H))
def scene(hz,hill,curve,cars,pos_txt,speed,gear,rpm,yaw,seed,camx=.6):
    b=Image.new('RGB',(W,256)); b.paste(sky([(0,hx('2a6fd0')),(.6,hx('7fbcf0')),(1,hx('d6ecf6'))],hz+4))
    for a in((60,44,15,3),(232,34,18,8),(150,62,9,5)): cloud(b,*a,((196,214,236),(238,244,252),(255,255,255)))
    d=ImageDraw.Draw(b); ridge(d,hz-22,17,(122,152,190),5,lit=(156,182,212)); ridge(d,hz-10,9,(98,146,128),9,lit=(118,164,136)); ridge(d,hz-4,4,(74,128,70),3)
    v=View(256,hz,DAY,curve,hill,camx=camx,pos=5,back=b); r=random.Random(seed)
    T=[tree(i,((34,84,40),(52,116,48),(92,156,62))) for i in range(4)]; P=pine(((30,84,58),(52,118,74)))
    for i in range(44):
        z=14+i*7.6; v.add(P if r.random()<.45 else T[i%4],z+r.uniform(-2,2),(-1 if i%2 else 1)*r.uniform(10,16),r.uniform(.8,1.15))
    for c,z,o,y,st in cars: v.add(car(c,yaw=y,stripe=st),z,o,1.2,True)
    v.draw(); pl=car((222,34,40),yaw=yaw,stripe=(248,248,248),cam=(2.5,6)); w=94; h=int(w*pl.height/pl.width); put(v,pl,160-w//2,238-h,w,h,0,999,True); im=v.im
    panel(im,(4,4,62,37)); text(im,(9,8),pos_txt[0],Y_,3); text(im,(27,9),pos_txt[1:],Y_); text(im,(27,21),'/ 8',W_)
    text(im,(130,6),'LAP 2/3',W_); text(im,(125,16),'1:07.42',Y_)
    panel(im,(252,4,316,46)); minimap(im,257,7,OUT,((.60,(120,230,120)),(.86,W_),(.81,(60,140,255)),(.76,(250,196,30)),(.70,(255,60,60))))
    panel(im,(251,186,317,250)); tach(im,284,219,29,rpm,speed,gear,(90,220,120)); return im,v.n
Yl,Bl,Wh=(250,196,30),(40,120,226),(240,240,244); G=(30,150,80)
A=lambda:scene(122,prof([(0,.05),(12,.06),(40,.22),(78,.22),(104,-.1),(400,-.12)]),lambda z:0 if z<30 else -.25,[(Yl,17,3.0,.05,None),(Bl,50,-1.8,0,None),(Wh,100,1.6,0,G)],'4TH','142','3',.88,-.06,5)
B=lambda:scene(100,prof([(0,-.04),(16,-.11),(105,-.11),(140,.17),(300,.17),(340,0),(400,0)]),lambda z:0 if z<110 else(.5 if z<190 else -.9),[(Yl,19,3.0,.05,None),(Bl,60,-1.5,0,None),(Wh,165,1.5,0,G)],'4TH','218','5',.9,.05,8)
if __name__=='__main__':
    for f,n in((A,'4_uphill_crest'),(B,'5_downhill_valley')):
        im,k=f(); print(n,save(im,n),'colours',k,'sprites')
