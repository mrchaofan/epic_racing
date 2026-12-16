"""Industrial brick, galvanized roof, independent exhibition and wayfinding artwork."""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont, ImageOps, ImageFilter
import numpy as np

root=Path(__file__).resolve().parents[1]/'Data'
out=root/'ArtDistrict'
out.mkdir(parents=True,exist_ok=True)
rng=np.random.default_rng(798)
def save(label,im):
    if not isinstance(im,Image.Image):im=Image.fromarray(np.uint8(np.clip(im,0,255)))
    im.save(out/('T_JD798'+label+'.png'))

# CC0 brick scan, matched DirectX normal and roughness. Build a wider variation
# by shifting and reversing complete repeats with subtle colour drift.
scan=Image.open(root/'CityReference/dark_brick_wall.jpg').convert('RGB').resize((768,768))
relief=Image.open(root/'Scenery/dark_brick_wall_nor_dx.jpg').convert('RGB').resize(scan.size)
rough=Image.open(root/'Scenery/dark_brick_wall_Rough.jpg').convert('L').resize(scan.size)
gray=np.asarray(ImageOps.grayscale(scan),dtype=np.float32)
y,x=np.indices(gray.shape)
noise=np.asarray(Image.fromarray(rng.integers(0,256,(18,12),dtype='uint8')).resize(scan.size,Image.Resampling.BICUBIC),dtype='float32')
mortar=np.clip((gray-81)/55,0,1)
brick=np.stack([92+.99*gray,42+.78*gray,27+.69*gray],axis=2)
grout=np.stack([.43*gray+54,.44*gray+48,.41*gray+44],axis=2)
rgb=(brick+(grout-brick)*mortar[...,None])*(.93+.00054*noise[...,None])
tile=np.zeros((1536,1536,4),np.float32)
for j in range(2):
    for i in range(2):
        shade=1.+np.sin(np.pi*y/768)*np.sin(np.pi*x/768)*(.025 if i==j else -.033)
        tile[j*768:j*768+768,i*768:i*768+768]=np.dstack([rgb*shade[...,None],np.clip(np.asarray(rough)*.41+125,145,239)])
save('Brick',Image.fromarray(np.uint8(np.clip(tile,0,255))).resize((2048,2048),Image.Resampling.LANCZOS))
save('BrickN',Image.fromarray(np.tile(np.array(relief),(2,2,1))).resize((2048,2048),Image.Resampling.LANCZOS))

# Weathered ribbed steel. Keep the sine and raised seam profiles periodic.
y,x=np.indices((1024,1024))
seam=np.exp(-((x%64-32.)/4.7)**2)
rib=.5+.5*np.cos(2*np.pi*x/32.)
dust=np.asarray(Image.fromarray(rng.integers(0,256,(11,185),dtype='uint8')).resize((1024,1024),Image.Resampling.BICUBIC),dtype='float32')
w=rng.normal(0,5,x.shape)+dust*.103+rib*9-seam*16
save('Metal',np.dstack([71+w,77+w,74+w,111+dust*.31]))
nx=(np.roll(seam+rib*.175,1,1)-np.roll(seam+rib*.175,-1,1))*.68
save('MetalN',np.dstack([127.5*(1+nx),127.5+rng.normal(0,1,x.shape),127.5*(1+np.sqrt(1-nx*nx))]))

# 2048 atlas. Upper half holds two columns of 4:1 signs. Lower half holds
# three large 2:1 wall paintings and two 1:1 print panels.
fontdir=Path('/System/Library/Fonts')
def font(sz,cn=False):
    return ImageFont.truetype(str(fontdir/('Hiragino Sans GB.ttc' if cn else 'Supplemental/DIN Alternate Bold.ttf')),sz,index=int(cn))
ink='#1e282a';paper='#eee6cf';red='#b63620';gold='#e2a342';blue='#245666'
atlas=Image.new('RGB',(2048,2048),paper)
def sign(i,bg,fg,cn,en):
    tile=Image.new('RGB',(1024,256),bg)
    d=ImageDraw.Draw(tile)
    d.text((44,85),cn,fill=fg,font=font(99,True),anchor='lm')
    d.text((49,196),en,fill=fg,font=font(43),anchor='lm')
    d.line((839,32,839,218),fill=fg,width=3)
    d.text((927,118),['01','02','03','05','06','07','08','09'][i],fill=fg,font=font(108),anchor='mm')
    for x in (12,1011):
        for y in (12,243): d.ellipse((x-4,y-4,x+4,y+4),fill='#8c8a81')
    atlas.paste(tile,(1024*(i%2),256*(i//2)))
sign(0,red,paper,'798 艺术区','798 ART DISTRICT   /   WEST GATE')
sign(1,ink,paper,'锯 齿 展 厅','NORTHLIGHT   /   EXHIBITIONS')
sign(2,paper,ink,'火车广场','LOCOMOTIVE SQUARE')
sign(3,blue,paper,'机 电 工 场','WORKSHOP   /   1957')
sign(4,paper,red,'折 线 画 廊','FOLD   /   CONTEMPORARY ART')
sign(5,ink,paper,'东区工作室','STUDIOS   /   EAST')
sign(6,red,paper,'摄影档案馆','PHOTOGRAPHY ARCHIVE')
sign(7,gold,ink,'动力车间','POWER HOUSE')
for i in range(3):
    art=Image.new('RGB',(1024,512),[paper,'#273740','#dfd9ca'][i])
    d=ImageDraw.Draw(art)
    if i==0:
        d.polygon([(23,441),(848,8),(1024,8),(1024,172),(275,512),(23,512)],fill=red)
        d.ellipse((570,13,1040,483),fill=ink)
        d.text((58,193),'798',font=font(338),anchor='lm',fill=ink)
        d.rectangle((29,348,486,481),fill=red)
        d.rectangle((636,373,1008,451),fill=ink)
        d.text((64,406),'艺 术 区',font=font(84,True),anchor='lm',fill=paper)
        d.text((1000,410),'FACTORY    /    1957',font=font(39),anchor='rm',fill=paper)
        for k in range(8):
            d.arc((594+k*19,46+k*19,986-k*19,438-k*19),175,412,fill=gold,width=6)
    if i==1:
        for k in range(8):
            for j in range(4):
                px,py=128*k,128*j
                d.pieslice((px,py,px+228,py+228),180,270,fill=[red,blue,gold,paper][(j+2*k+k//3)%4])
        d.rectangle((24,289,527,487),fill=ink)
        d.text((49,355),'光 的 边 界',font=font(73,True),anchor='lm',fill=paper)
        d.text((52,435),'BORDERS OF LIGHT    /    798',font=font(34),anchor='lm',fill=paper)
    if i==2:
        for k in range(16):
            y=80+16*k
            d.line([(x,y+int(44*np.sin(.016*x+.14*k))) for x in range(33,997,4)],fill=ink,width=6)
        d.ellipse((638,35,943,340),fill=red)
        d.text((38,411),'回   声',font=font(95,True),anchor='lm',fill=ink)
        d.text((988,420),'E C H O    /    SOUND INSTALLATION',font=font(33),anchor='rm',fill=ink)
    atlas.paste(art,(1024*(i%2),1024+512*(i//2)))
for i,fg,bg,caption in [(0,paper,red,'798'),(1,ink,gold,'07')]:
    art=Image.new('RGB',(512,512),bg);d=ImageDraw.Draw(art)
    d.text((255,203),caption,font=font(267),fill=fg,anchor='mm')
    d.line((38,346,476,346),fill=fg,width=6)
    d.text((256,418),'ART DISTRICT' if i==0 else 'STUDIOS',font=font(65),fill=fg,anchor='mm')
    atlas.paste(art,(1024+512*i,1536))
grain=rng.normal(0.,4.,(2048,2048,1))
save('Print',np.asarray(atlas)+grain)
