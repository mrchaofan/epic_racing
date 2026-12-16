"""Day cloud mask and distant city windows. Sources in Data/Lighting/day-sources.json."""
from PIL import Image,ImageDraw,ImageFilter
from pathlib import Path
import numpy as np,random,hashlib,json
root=Path(__file__).resolve().parents[1]/'Data'
d=root/'Lighting'
for obj in json.loads((d/'day-sources.json').read_text()):
    assert hashlib.md5((d/obj['file']).read_bytes()).hexdigest()==obj['md5']
im=Image.open(d/'kloofendal_48d_partly_cloudy_puresky.jpg')
im.draft('RGB',(4096,2048))
w,h=im.size
c=np.array(im.crop((0,0,w,h//2)).resize((4096,1024)),dtype='f')/255
# Estimate optical coverage from local sky chroma, remove the sun baked into the photo.
y,x=np.mgrid[:1024,:4096].astype('f')
r=c[:,:,0]; b=c[:,:,2]
alpha=np.clip((.358-(b-r)-.11*(y/1024)**2)*3.2,0,1)
alpha*=np.clip((r-.36)*1.32,0.,1.)
alpha*=np.clip((1015-y)/94,0,1)
a=np.clip((np.hypot(x-2440,y-485)-160)/150,0,1)
alpha*=a*a*(3-2*a)
cloud=Image.fromarray((255*alpha).astype('uint8'))
# Orthographic sky using the stereographic x,y/(1+z) mapping. Keeps the zenith seamless.
size=2048
yy,xx=np.mgrid[:size,:size].astype('f')/(size/2)-1
u=(np.arctan2(yy,xx)/np.pi+1)*2048
v=1024*4/np.pi*np.arctan(np.hypot(xx,yy))
i=np.rint(v).astype('i').clip(0,1023);j=np.rint(u).astype('i')%4096
mask=np.asarray(cloud)[i,j]
cloud=Image.fromarray(mask).filter(ImageFilter.GaussianBlur(.48))
stars=Image.new('L',(size,size))
random.seed(4017)
dr=ImageDraw.Draw(stars)
for _ in range(3600):
    x=random.randrange(size);y=random.randrange(size)
    k=int(random.uniform(29,180))
    dr.point((x,y),k)
    if k>161:dr.ellipse((x-1,y-1,x+1,y+1),k)
stars=stars.filter(ImageFilter.GaussianBlur(.6))
Image.merge('RGB',(cloud,stars,Image.fromarray((255*r[i,j]).astype('uint8')))).save(d/'T_JDWeather.png')
# Warm / cool lit floor bands are clipped to the original Shanghai photo silhouettes.
src=Image.open(root/'CityTextures/T_JDSHorizon.png').convert('RGBA')
w,h=src.size
light=Image.new('RGB',(w,h))
pen=ImageDraw.Draw(light)
for layer in range(2):
 x=3640
 while x<w+540:
    bw=random.randrange(7,36)
    tone=random.choice([(255,183,104),(248,218,176),(212,226,255),(243,218,172),(149,206,255)])
    levels=random.randrange(3,6)
    for y in range(120+random.randrange(4),419,levels):
        if random.random()<.58:continue
        k=random.uniform(.35,.87)
        for a in range(x,x+bw,random.choice([3,4])):
            if random.random()<.42:continue
            col=tuple(int(t*k) for t in tone)
            pen.line([(a%w,y),(min(w-1,a%w+1),y)],col)
    x+=bw
glow=np.asarray(light,dtype='f')+.92*np.asarray(light.filter(ImageFilter.GaussianBlur(1.55)),dtype='f')
a=np.asarray(src)[:,:,3]/255.
glow*=a[:,:,None]
Image.fromarray(glow.clip(0,255).astype('uint8')).save(d/'T_JDSkylineNight.png')
