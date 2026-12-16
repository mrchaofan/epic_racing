"""Make the 798 corner shop's print sheet, masonry and relief map."""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont, ImageEnhance, ImageFilter, ImageOps
from math import sin,cos,pi
import numpy as np

base=Path(__file__).resolve().parents[1]/'Data'
src=base/'CityReference'
out=base/'Cafe'
out.mkdir(exist_ok=True)

# The small joint dimensions matter at eye level. Mask out the old pale
# mortar, tint the bricks and derive a low-amplitude bevel at every joint.
raw=Image.open(src/'dark_brick_wall.jpg').convert('RGB')
light=np.asarray(ImageOps.grayscale(raw),dtype='float32')
mortar=np.clip((light-82.)/50.,0.,1.)
brick=np.dstack((89.+1.10*light,34.+.97*light,17.+.95*light))
grout=np.dstack((.56*light+38,.53*light+34,.46*light+31))
result=brick*(1-mortar[...,None])+grout*mortar[...,None]
Image.fromarray(np.clip(result,0,255).astype('uint8')).save(out/'T_JDCafeBrick.png')
fillet=Image.fromarray((mortar*255).astype('uint8')).filter(ImageFilter.GaussianBlur(2.6))
depth=light*.0026-np.asarray(fillet)*.011
def derivative(x,axis):
    return (np.roll(x,1,axis=axis)-np.roll(x,-1,axis=axis))*.5
normal=np.stack([derivative(depth,1),-derivative(depth,0),np.ones_like(light)],axis=-1)
normal/=np.linalg.norm(normal,axis=-1,keepdims=True)
Image.fromarray((127.5+127.5*normal).astype('uint8')).save(out/'T_JDCafeBrickN.png')

# Coordinates in the C++ panels are pixel rectangles on this 2048 sheet.
ink='#17262a'
cream='#f4ebd6'
gold='#d5a261'
clay='#a24832'
page=Image.new('RGB',(2048,2048),ink)
d=ImageDraw.Draw(page)
fonts=Path('/System/Library/Fonts')
def font(size,cn=False,title=False):
    if cn:return ImageFont.truetype(str(fonts/'Hiragino Sans GB.ttc'),size,index=1)
    if title:return ImageFont.truetype(str(fonts/'Supplemental/Baskerville.ttc'),size,index=0)
    return ImageFont.truetype(str(fonts/'Supplemental/DIN Alternate Bold.ttf'),size)
def typeat(x,y,s,size,color=cream,cn=False,anchor='mm',title=False):
    d.text((x,y),s,fill=color,font=font(size,cn,title),anchor=anchor)
def hedgehog(x,y,r,bg,body):
    def pts(a):return [(x+r*p,y+r*q) for p,q in a]
    def oval(a,c):d.ellipse((x+r*a[0],y+r*a[1],x+r*a[2],y+r*a[3]),fill=c)
    def line(a,w,color):d.line(pts(a),width=int(w*r),fill=color,joint='curve')
    # Front-facing coffee bean and profile of a curled hedgehog.
    spikes=[]
    for i in range(25):
        a=pi*1.12+i*pi*1.265/24
        s=.77 if i%2 else .965
        spikes.append((s*cos(a)-.086,s*sin(a)))
    spikes+= [(-.82,.38),(-.744,.096)]
    d.polygon(pts(spikes),fill=body)
    oval((-.755,-.625,.635,.688),body)
    oval((-.22,-.21,.61,.572),bg)
    d.polygon(pts([(.182,-.16),(.887,.223),(.355,.538),(.234,.499)]),fill=bg)
    line([(.164,-.208),(.866,.185),(.768,.33),(.462,.518),(.261,.593)],.062,body)
    oval((.756,.123,.928,.295),body)
    oval((.236,.071,.338,.173),body)
    oval((-.195,-.298,.104,.022),body)
    oval((-.122,-.227,.034,-.055),bg)
    oval((-.651,.505,-.312,.73),body)
    oval((.002,.485,.354,.721),body)
    for a in [(-.645,-.082),(-.489,-.364),(-.239,-.525),(.053,-.523),(-.56,.222)]:
        u,v=a
        line([(u,v),(u+.095,v+.109)],.045,bg)

# 2048 x 512 fascia, two-line 4:1 lock-up.
hedgehog(285,277,207,ink,cream)
d.line((541,90,541,426),fill=gold,width=3)
typeat(1276,199,'刺 猬 咖 啡',204,cn=True)
typeat(1276,381,'H E D G E H O G    C O F F E E',78,gold)
# 512-square hanging sign and a paper bag label.
d.rectangle((0,512,511,1023),fill=cream)
hedgehog(263,761,194,cream,ink)
typeat(255,955,'7  9  8   /   C O F F E E',24,ink)
d.rectangle((0,1024,511,1279),fill=clay)
typeat(256,1110,'H E D G E H O G',39)
typeat(255,1194,'SMALL   BATCH   •   798',27)
# Pavement menu. The price list and poster share a baseline with the lobby.
d.rectangle((512,512,1023,1279),fill='#242727')
typeat(768,605,'COFFEE',62,title=True)
d.line((554,673,982,673),fill=gold,width=2)
for j,(zh,en,price) in enumerate([('美式','AMERICANO',24),('拿铁','LATTE',29),('澳白','FLAT WHITE',28),('手冲','POUR OVER',36),('冰滴','COLD DRIP',32)]):
    y=730+j*85
    typeat(558,y,zh,30,cn=True,anchor='lm')
    typeat(664,y,en,24,gold,anchor='lm')
    typeat(978,y,str(price),31,anchor='rm')
d.line((554,1138,982,1138),fill=gold,width=2)
typeat(768,1201,'08:00   —   20:00',28)
# Block-printed coffee branch poster.
d.rectangle((1024,512,1535,1279),fill=clay)
typeat(1280,607,'新 季 手 冲',54,cn=True)
typeat(1280,680,'S I N G L E   O R I G I N',26)
for x,y,a in [(1160,860,-.51),(1330,948,.66),(1248,1045,.84)]:
    def ellipse(t,w=65):
        p,q=w*cos(t),92*sin(t)
        return x+p*cos(a)-q*sin(a),y+p*sin(a)+q*cos(a)
    d.polygon([ellipse(i*pi/60) for i in range(120)],fill=cream)
    d.line([(x+12*sin(v/28)*cos(a)-v*sin(a),y+12*sin(v/28)*sin(a)+v*cos(a)) for v in range(-100,101)],fill=clay,width=9)
typeat(1280,1211,'W A S H E D     /     7 9 8',23)
# Wall graphic for the roasting gallery.
d.rectangle((1536,512,2047,1279),fill=cream)
typeat(1792,669,'798',169,ink,title=True)
typeat(1792,829,'ROASTERY',66,ink,title=True)
typeat(1792,933,'北 京  ·  酒 仙 桥',36,clay,cn=True)
d.line((1600,1013,1984,1013),fill=clay,width=3)
typeat(1792,1139,'2 F    /    S E A T I N G',30,ink)
# A distant view through the back of the dining room, beyond the 3D bar,
# table settings and stairs. Two independent crops avoid a mirrored corner.
for k,name in enumerate(['warm_restaurant','comfy_cafe']):
    image=Image.open(src/(name+'.jpg')).convert('RGB')
    image=image.crop((5460 if k==0 else 1970,1392,7780 if k==0 else 4290,3132))
    image=ImageEnhance.Color(image).enhance(.69)
    image=ImageEnhance.Brightness(image).enhance(.893)
    page.paste(image.resize((1024,768),Image.Resampling.LANCZOS),(k*1024,1280))
# Subtle fibre/weather variation in the printed albedo.
rng=np.random.default_rng(798)
noise=rng.normal(0.,.012,(2048,2048,1))
paper=np.asarray(page)*(1.+noise)
Image.fromarray(np.clip(paper,0,255).astype('uint8')).save(out/'T_JDCafePrint.png')
