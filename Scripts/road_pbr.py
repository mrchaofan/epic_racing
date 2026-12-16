"""Offline PBR asphalt preprocessing. Original CC0 scans in References/Asphalt."""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter
import numpy as np, random, math
project=Path(__file__).resolve().parents[1]
root=project/'Data/RoadTextures'
def read(name,kind):
    return np.array(Image.open(project/'References/Asphalt'/(name+'_'+kind+'_2k.jpg')),dtype=np.float32)
def save(key,array):
    Image.fromarray(np.clip(array,0,255).astype('uint8')).save(root/('T_JD'+key+'.png'),compress_level=2)
def photo(name,key,mean,gain,saturation):
    data=read(name,'diff')
    avg=data.mean(axis=2,keepdims=True)
    rgb=(avg-avg.mean())*gain+mean+(data-avg)*saturation+np.array([-1,0,1],dtype='f')
    rgb=np.maximum(17,rgb)
    raw=read(name,'rough')
    rough=np.clip((raw-raw.mean())*(1.9 if name.endswith('lane') else .84)+156,104,228)
    save(key,np.dstack([rgb,rough]))
    normal_map(name,key)
def normal_map(name,key):
    normal=read(name,'nor_dx')/127.5-1.
    normal[:,:,:2]*=1.65 if name.endswith('lane') else .96
    normal/=np.maximum(.01,np.linalg.norm(normal,axis=2,keepdims=True))
    if key=='Tarmac':
        # At a 2 m repeat, low-frequency scan gradients become regular
        # bands in grazing headlight reflections. Subtract only the excess
        # tilt of each column (R/X) or row (G/Y), keeping the mean slope.
        for channel,axis in ((0,0),(1,1)):
            plane=normal[:,:,channel]
            profile=plane.mean(axis=axis,keepdims=True)
            plane-=.9*(profile-profile.mean())
        # Keep the source image consistent with UE's reconstructed BC5 Z.
        xy=normal[:,:,:2]
        length2=(xy*xy).sum(axis=2)
        xy/=np.sqrt(np.maximum(1.,length2))[:,:,None]
        normal[:,:,2]=np.sqrt(np.maximum(0.,1.-length2))
    save(key+'N',normal*127.5+127.5)

N=2048
random.seed(4131);np.random.seed(743)
def noise(count):
    # Periodic interpolation by a small overscan.
    a=np.random.normal(0,1,(count,count)).astype('f')
    b=Image.fromarray(np.pad(a,2,'wrap')).resize((N*2//count*2+N,)*2,Image.Resampling.BICUBIC)
    q=(b.width-N)//2
    return np.array(b.crop((q,q,q+N,q+N)),dtype='f')
def mask():
    # 51.2 metre macro map; one texel per 25 mm. R is linear reflectance
    # variation, G is patch-dependent roughness, B selects cracked asphalt.
    broad=noise(5);cloud=noise(16);mid=noise(64);grit=noise(288);fine=noise(940)
    wear=Image.new('L',(N,N),0);d=ImageDraw.Draw(wear)
    repairs=Image.new('L',(N,N),0);p=ImageDraw.Draw(repairs)
    for _ in range(37):
        x,y=random.randint(100,N-230),random.randint(100,N-230)
        w,h=random.randint(25,96),random.randint(49,210)
        if random.randrange(2):w,h=h,w
        v=random.randint(28,105)
        p.rounded_rectangle([x,y,x+w,y+h],radius=random.randint(1,5),fill=v,outline=min(175,v+50),width=2)
    # Feathered rubber from the two sides of the same car, following a common arc.
    for _ in range(29):
        a=random.choice([0,math.pi/2,math.pi,1.5*math.pi])+random.uniform(-.12,.12)
        x,y=random.randint(320,N-320),random.randint(320,N-320)
        length=random.randint(130,500);turn=random.uniform(-.54,.54)
        darkness=random.randint(29,85)
        for i in range(length):
            t=i/length
            a+=turn/length
            x+=math.cos(a);y+=math.sin(a)
            if not (10<x<N-10 and 10<y<N-10):break
            for side in (-31,31):
                for r in (-3,-2,-1,1,2,3,4):
                    u=x-(side+r)*math.sin(a);v=y+(side+r)*math.cos(a)
                    if 4<u<N-4 and 4<v<N-4:
                        d.point((u,v),fill=int(darkness*random.uniform(.55,1.25)*math.sin(math.pi*t)**.52))
    rubber=np.array(wear.filter(ImageFilter.GaussianBlur(.75)),dtype='f')
    tar=np.array(repairs.filter(ImageFilter.GaussianBlur(.9)),dtype='f')
    tar*=np.clip(.89+.14*grit+.17*fine,.5,1.18)
    tint=133+13*broad+11*cloud+8*mid+6*grit+5*fine-.63*tar-.85*rubber
    rough=139+13*mid+11*grit+10*broad-1.04*tar-.95*rubber
    cracks=122-94*cloud+28*mid-42*broad-1.7*tar
    save('LaneWear',np.stack([np.clip(tint,44,220),np.clip(rough,29,193),np.clip(cracks,0,255)],axis=2))
if __name__=='__main__':
    import argparse
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--tarmac-normal-only', action='store_true')
    if parser.parse_args().tarmac_normal_only:
        normal_map('asphalt_pit_lane','Tarmac')
    else:
        photo('asphalt_pit_lane','Tarmac',69,1.35,.37)
        photo('asphalt_02','Fracture',71,1.00,.47)
        mask()
