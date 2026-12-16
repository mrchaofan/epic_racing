"""Assemble directional scenery, individual leaf sprays and packed architectural maps."""
from pathlib import Path
from PIL import Image,ImageEnhance,ImageFilter,ImageDraw,ImageOps
import numpy as np
import random,math
root=Path(__file__).resolve().parents[1]/'Data'
ref=root/'Scenery'
out=root/'CityTextures'
def put(name,im):
    im.save(out/('T_JDS'+name+'.png'),compress_level=4)
for key,n in [('pavement_05','Walk'),('dark_brick_wall','Brick'),('concrete_tile_facade','Stone'),
              ('rectangular_facade_tiles','Tile'),('chinese_hackberry_bark','Bark'),('aerial_grass_rock','Ridge')]:
    p=ref/(key+'_Diffuse.jpg') if n in ['Bark','Ridge'] else out/('T_JDC'+n+'.jpg')
    tex=Image.open(p).convert('RGB')
    if n=='Ridge':
        tex=ImageOps.colorize(ImageOps.grayscale(tex),'#0e1918','#46614b')
    if n=='Bark':
        tex=ImageEnhance.Brightness(tex).enhance(.76)
    tex.putalpha(Image.open(ref/(key+'_Rough.jpg')).convert('L'))
    put(n,tex)
    put(n+'N',Image.open(ref/(key+'_nor_dx.jpg')).convert('RGB'))
# Make an irregular twig at 2.2 m scale. The different leaf shapes, colour variation
# and veins come from an atlas of actual leaves, not a uniform noise mask.
random.seed(4361)
rand=random.uniform
fol=Image.open(ref/'tree_small_02_leaves_diff.jpg').convert('RGBA')
fol.putalpha(Image.open(ref/'tree_small_02_leaves_alpha.jpg').convert('L').point(lambda x:255 if x>115 else 0))
leaves=[]
for x,y,w,h in [(361,54,45,63),(393,117,72,63),(402,201,73,52),(393,266,68,53),(71,326,66,51),(61,47,66,43),(66,185,73,46)]:
    bud=fol.crop((2*x-w,2*y-h,2*x+w,2*y+h))
    bud=bud.rotate(-30 if x>340 else 18,expand=True,resample=Image.Resampling.BICUBIC)
    leaves.append(bud)
im=Image.new('RGBA',(1536,1536))
pen=ImageDraw.Draw(im)
def offset(p,a,d):
    return p[0]+math.sin(a)*d,p[1]-math.cos(a)*d
def branch(p,a,length,depth):
    steps=[10,8,7][depth]
    for k in range(steps):
        a+=rand(-.19,.19)
        q=offset(p,a,length/steps)
        pen.line([p,q],fill=(79+depth*3,74,50,255),width=max(1,int((.75-.5*k/steps)*[3,7,15][depth])))
        side=(-1 if k%2 else 1)
        if depth and (k>0 or depth==1):
            branch(q,a+side*rand(.35,1.23),length*rand(.29,.49),depth-1)
        elif depth==0:
            t=a+side*rand(.64,1.45)
            L=rand(62,114)
            leaf=ImageEnhance.Brightness(random.choice(leaves)).enhance(rand(.71,1.39)+.16*(1.-q[1]/1536))
            leaf=leaf.resize((int(L),int(L*rand(.46,.99)))).rotate(90.-math.degrees(t),expand=True,resample=Image.Resampling.BICUBIC)
            mid=offset(q,t,L*.36)
            im.alpha_composite(leaf,(int(mid[0]-leaf.width*.5),int(mid[1]-leaf.height*.5)))
        p=q
for angle,l in [(-.81,483),(.83,635),(.035,779),(-.4,806),(.47,728),(-1.32,399)]:
    branch((765,1187),angle,l,2)
im=im.crop(im.getbbox()).resize((1024,1024),Image.Resampling.LANCZOS)
pad=Image.new('RGB',im.size,(79,95,50))
pad.paste(im,(0,0),im.getchannel('A'));pad.putalpha(im.getchannel('A'))
put('Branch',pad)
# Map metre-scale distant architecture and wooded silhouettes onto a world-fixed
# circumference. Left edge faces west, then north, east, south, and west again.
W,H=8192,512
mid=419
pan=Image.new('RGBA',(W,H),(166,181,192,0))
def keyphoto(name,rect,mask):
    body=Image.open(ref/(name+'_tonemapped.jpg')).crop(rect).convert('RGB')
    b=np.asarray(body).astype(float)
    alpha=mask(*np.moveaxis(b,2,0))
    # Remove isolated sky pixels and continue the photographed ridge down to ground.
    alpha=Image.fromarray(np.uint8(alpha)*255).filter(ImageFilter.MedianFilter(3))
    a=np.maximum.accumulate(np.asarray(alpha),0)
    lum=np.clip(np.asarray(body.convert('L')).astype(float),0,255)
    return lum,a
mtn,mask=keyphoto('shudu_lake',(1140,1610,5900,1996),lambda r,g,b:(r<136)&(b<149)&(g<139))
c,cm=keyphoto('shanghai_riverside',(218,1650,1360,2014),lambda r,g,b:((b-r<22)|(r<112))&(g>0))
def rgba(lum,a,black,white):
    t=np.clip(lum/230,0,1)[:,:,None]
    rgb=np.array(black)*(1-t)+np.array(white)*t
    return Image.fromarray(np.uint8(np.dstack([rgb,a])))
def place(im,x,y):
    pan.alpha_composite(im,(x,y))
    if x+im.width>W:pan.alpha_composite(im,(x-W,y))
    if x<0:pan.alpha_composite(im,(x+W,y))
def drawmount(x,w,h,dark,light,flip):
    part=rgba(mtn,mask,dark,light)
    if flip:part=ImageOps.mirror(part)
    part=part.resize((w,h),Image.Resampling.LANCZOS)
    xx=np.arange(w)
    t=np.minimum(1.,np.minimum(xx,w-xx)/(w*.14))
    pos=(mid-h*(.27+.73*t*t*(3.-2.*t))).astype('int32')
    data=np.array(part)
    target=np.zeros((H,w,4),'uint8')
    for i,y in enumerate(pos):target[y:mid,i]=data[:mid-y,i]
    place(Image.fromarray(target),x,0)
drawmount(-650,5280,405,(99,117,138),(193,191,180),True)
drawmount(-200,4570,295,(69,90,107),(172,177,178),False)
# Individually group the photographed high and mid-rise blocks to avoid repeating a skyline.
for layer in range(2):
    x=3620-94*layer
    while x<W+630:
        a,b=random.choice([(115,395),(215,554),(544,795),(787,981),(281,1120),(61,596),(938,1135)])
        block=rgba(c[:,a:b],cm[:,a:b],(97,118,140) if not layer else (63,77,93),(208,205,191) if not layer else (196,192,177))
        density=.53+.47*math.exp(-((x-6070)/1240)**2)
        s=rand(.32,.81)*density
        # Vary the stepped crowns and coupling of adjacent office wings.
        w,h=int(rand(.75,1.15)*s*(b-a)),int(s*block.height*rand(.81,1.11))
        if b==795 and (layer==1 or random.random()<.44):
            block=block.crop((0,112,block.width,block.height))
            h=int(h*.56)
        if random.random()<.46:block=ImageOps.mirror(block)
        place(block.resize((w,h)),x,mid-h)
        x+=int(w*rand(.59,.98))
# The downward view on the northern mountain approach sees below the
# urban horizon. Blend the skyline footing into a blue-grey band of haze.
pixels=np.array(pan)
t=np.clip((np.arange(H)-mid+27.)/28.,0.,1.)
t=(t*t*(3.-2.*t))[:,None,None]
pixels[:,:,:3]=pixels[:,:,:3]*(1.-t)+np.array([132,144,153])*t
pixels[mid:,:,3]=255
pan=Image.fromarray(pixels)
put('Horizon',pan)
