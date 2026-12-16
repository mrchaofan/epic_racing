"""Build review boards from the in-game snapshots and verify the NA's optics.
Run after check-package.sh. No colour correction, generative fill or overlays on car pixels.
"""
from pathlib import Path
from PIL import Image,ImageDraw,ImageFont
import numpy as np
root=Path(__file__).resolve().parents[1]
output=root/'Captures/Repair'
src=root/'Captures/Packaged'
old=output/'Before'
face='/System/Library/Fonts/STHeiti Medium.ttc'
latin=str(root/'Content/Type/BarlowCondensed-SemiBold.ttf')
def font(size,english=False):return ImageFont.truetype(latin if english else face,size)
def shot(folder,name):
    im=Image.open(folder/(name+'.png')).convert('RGB')
    assert im.size==(1280,720)
    return im
def board(w,h):return Image.new('RGB',(w,h),'#101419')
def label(im,x,y,text,size=25,gold=False,english=False):
    ImageDraw.Draw(im).text((x,y),text,font=font(size,english),fill='#FFBC55' if gold else '#F4F3EF',anchor='lm')
def save(im,name): im.save(output/(name+'.jpg'),quality=96,subsampling=0)
def pairs(name,labels,views,crop):
    w=crop[2]-crop[0];h=crop[3]-crop[1]
    im=board(w*2+6,len(views)*(h+42)+60)
    label(im,18,32,labels[0])
    label(im,w+24,32,labels[1],gold=True)
    for i,(file,title) in enumerate(views):
        y=60+i*(h+42)
        im.paste(shot(old,file).crop(crop),(0,y))
        im.paste(shot(src,file).crop(crop),(w+6,y))
        label(im,16,y+h+20,title,23,english=True)
    save(im,name)
pairs('MX5',('修复前  /  宽体硬顶','修复后  /  MX-5 NA 敞篷'),[
    ('Fleet06','01    REAR'),('Front06','02    FRONT'),('Side06','03    PROFILE')],(160,193,1120,664))
pairs('Bodywork',('修复前','修复后  /  独立包'),[
    ('Fleet09','01    HONDA CIVIC TYPE R'),('Front08','02    AUDI R8'),('Fleet07','03    FORD MUSTANG'),('Fleet11','04    LOTUS ELISE')],(95,142,1145,675))
# Use the same crop for all captures. The body pitches under braking.
states=['MiataLens','MiataBrake','MiataReverse']
images=[shot(src,n) for n in states]
im=board(1252,838)
label(im,22,35,'MAZDA   /   MX-5   NA',36,True,True)
label(im,950,35,'独立包实机画面',24)
im.paste(shot(src,'Fleet06').crop((14,151,1266,646)),(0,66))
for i,(frame,title) in enumerate(zip(images,['正常行驶','制动','倒车'])):
    x=i*420
    im.paste(frame.crop((651,235,1063,457)),(x,567))
    label(im,x+12,813,title,23,gold=i==1)
save(im,'MX5-Lamps')
im=board(1376,429)
for j,(folder,caption) in enumerate([(output/'FirstPass','首次装配'),(src,'灯组修正后')]):
    label(im,j*692+16,26,caption,23,gold=j==1)
    im.paste(shot(folder,'Fleet06').crop((142,246,826,623)),(j*692,52))
save(im,'MX5-Lens-Comparison')
# Sample both lamps separately. Screenshots include TAA, ambient light, pitch
# and moving reflections. Count bright red / white pixels in each physical ROI.
lines=[]
for side,(x0,x1) in [('left',(364,429)),('right',(775,858))]:
    reds=[];whites=[]
    for frame in images:
        r,g,b=np.asarray(frame.crop((x0,298,x1,430)),dtype=float).transpose(2,0,1)
        reds.append(int(((r>202)&(r-g>97)&(r-b>90)).sum()))
        whites.append(int(((r>182)&(g>176)&(b>163)&(np.abs(r-g)<30)).sum()))
    lines.append(f'{side} [drive, brake, reverse] bright red pixels {reds}  white pixels {whites}')
    assert reds[1]>max(reds[0],reds[2])+85,lines
    assert whites[2]>max(whites[0],whites[1])+85,lines
print(*lines,sep='\n')
(root/'Docs/OpticCheck.txt').write_text('\n'.join(lines)+'\n')
