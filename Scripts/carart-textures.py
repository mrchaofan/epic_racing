"""Original texture sources, rendered into static raster assets. Fonts stay on the host."""
import runpy
import numpy as np
from PIL import Image,ImageDraw,ImageFont
from pathlib import Path
target=Path(__file__).resolve().parents[1]/'Data'/'CarArt'
target.mkdir(exist_ok=True,parents=True)
rng=np.random.default_rng(46)
def save(img,name):
    arr=np.asarray(img).astype(float)
    arr+=rng.normal(0,2,arr.shape[:2])[:,:,None]
    Image.fromarray(np.clip(arr,0,255).astype('uint8')).save(target/('T_JD'+name+'.png'))
def gray(data): return Image.fromarray(np.clip(data,0,255).astype('uint8')).convert('RGB')
def font(name,size):
    return ImageFont.truetype('/System/Library/Fonts/Supplemental/'+name+'.ttf',size)
grain=rng.normal(0,16,(512,512))
save(gray(grain+220),'Flake')
i,j=np.indices((256,256))
save(gray(158+27*np.sin((i+j)*np.pi/8)**2+30*((i//8-j//8)%4>1)),'Weave')
# Same source as standalone plate refreshes. Keep the existing noise stream
# aligned for the unrelated sidewall, badges and lens maps below.
runpy.run_path(str(Path(__file__).with_name('white-plates.py')))['generate'](target)
for _ in range(12):
    rng.standard_normal((256,1024))
rubber=gray(rng.normal(0,7,(256,2048))+165)
d=ImageDraw.Draw(rubber)
for y in [6,10,30,34,43,206,220,226,244]:
    d.line((0,y,2048,y),(93,93,93),3); d.line((0,y+2,2048,y+2),(193,193,193),2)
for x in range(0,2048,24): d.line((x,4,x+14,30),(80,80,80),3)
for k,text in enumerate(['JINGDRIVE','265/35 R18','SPORT   R','RADIAL  98Y']):
    d.text((256+k*512,115),text,(55,55,55),font=font('Arial Narrow Bold Italic',78),anchor='mm',stroke_width=3)
    d.text((256+k*512,111),text,(208,209,209),font=font('Arial Narrow Bold Italic',78),anchor='mm')
    d.text((256+k*512,185),'HIGH PERFORMANCE     TUBELESS     /    046',(196,194,193),font=font('Arial Narrow Bold',19),anchor='mm')
save(rubber,'Sidewall')
tread=gray(rng.normal(0,10,(256,1024))+154)
d=ImageDraw.Draw(tread)
for y in [44,88,168,212]:
    d.line((0,y,1024,y),(41,41,41),9)
    d.line((0,y+5,1024,y+5),(194,194,194),2)
for x in range(-64,1088,64):
    for y in [0,256]:
        d.line([(x,y),(x+25,abs(y-46)),(x+31,abs(y-83))],(58,58,58),6)
        d.line([(x+40,y),(x+49,abs(y-38))],(84,84,84),4)
save(tread,'Tread')
save(Image.new('RGB',(8,8),'white'),'Plain')

# Project-specific roundels and the GTR model designation.
symbol=Image.new('RGB',(256,256),(9,11,16)); d=ImageDraw.Draw(symbol)
for j,color in enumerate([(46,121,203),(233,238,242)]*2):
    d.pieslice((46,46,210,210),90*j,90*(j+1),color,(172,182,201),4)
for i in (5,44): d.ellipse((i,i,255-i,255-i),outline=(184,186,190),width=4)
for j,c in enumerate('BMW'):
    a=(j-1)*.53
    tile=Image.new('RGBA',(60,60))
    ImageDraw.Draw(tile).text((30,30),c,(240,240,241,255),font=font('Arial Bold',35),anchor='mm')
    tile=tile.rotate(-a*57.296,Image.Resampling.BICUBIC)
    symbol.paste(tile,(int(98+100*np.sin(a)),int(98-100*np.cos(a))),tile)
save(symbol,'Roundel')
words=Image.new('RGB',(512,128),(17,18,21));d=ImageDraw.Draw(words)
for i,rgb in enumerate([(64,145,240),(22,47,126),(194,28,39)]):
    x=7+i*24
    d.polygon([(x+38,12),(x+59,12),(x+21,115),(x,115)],rgb)
d.text((309,63),'M3 GTR',(205,213,222),font=font('Arial Narrow Bold Italic',117),anchor='mm')
save(words,'Signature')
i,j=np.indices((256,256))
dots=np.exp(-((j%32-16)**2+(i%32-16)**2)/72)
save(gray(153+92*dots+18*np.sin((i+3*j)*np.pi/8)),'Lens')
