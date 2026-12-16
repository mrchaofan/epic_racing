"""Create 8 original shopfront variations with layered CC0 photo references."""
from PIL import Image, ImageOps, ImageDraw, ImageFont, ImageEnhance, ImageFilter
from pathlib import Path
import random
random.seed(4801)
base=Path(__file__).resolve().parents[1]/'Data'
out=base/'CityTextures'
def source(n):
 im=Image.open(base/'CityReference'/(n+'.jpg'))
 im.draft('RGB',(3200,1600))
 return im.convert('RGB')
def pano(n):
 im=source(n)
 return im.resize((4096,2048),Image.Resampling.LANCZOS)
for name,s in [('Stone','concrete_tile_facade'),('Tile','rectangular_facade_tiles'),('Brick','dark_brick_wall'),('Walk','pavement_05')]:
 im=source(s).resize((1024,1024))
 im=ImageEnhance.Color(im).enhance(.5)
 im=ImageEnhance.Brightness(im).enhance(.84)
 im.save(out/('T_JDC'+name+'.jpg'),quality=95)
glass=Image.new('RGB',(2048,4096))
stores=Image.new('RGB',(2048,4096))
signs=Image.new('RGB',(2048,2048))
streets=[pano(n) for n in ('modern_buildings','modern_evening_street')]
places=[pano(n) for n in ('decor_shop','newman_lobby','warm_restaurant','comfy_cafe')]
zh=ImageFont.truetype('/System/Library/Fonts/Hiragino Sans GB.ttc',108)
latin=ImageFont.truetype('/System/Library/Fonts/Supplemental/DIN Alternate Bold.ttf',48)
names=[('松 风 茶 社','S O N G   F E N G'),('原 色','G A L L E R Y   0 7'),('方 寸','S T U D I O   F A N G'),('三 里 咖 啡','S A N L I   C O F F E E'),('青 禾','Q I N G H E'),('曦 光 书 店','D A W N   B O O K S'),('十 一 巷','L A N E   1 1'),('溪 岸','X I A N   D I N I N G')]
for i,(txt,eng) in enumerate(names):
 bg=('#302d26','#cfc3b0','#7c482f','#193032','#273023','#232327','#6c2e1e','#34393a')[i]
 fg='#fff0ca' if i!=1 else '#3c3431'
 label=Image.new('RGB',(2048,256),bg)
 d=ImageDraw.Draw(label)
 d.text((1024,93),txt,font=zh,anchor='mm',fill=fg)
 d.text((1024,195),eng,font=latin,anchor='mm',fill=fg)
 for n in [8,247]: d.line((15,n,2032,n),fill='#998b75',width=3)
 signs.paste(label,(0,i*256))
 x=(i%4)*650
 sky=streets[i//4].crop((x,415,x+2048,927)).filter(ImageFilter.GaussianBlur(2))
 sky=ImageOps.colorize(ImageOps.grayscale(sky),'#172228','#97b1bc')
 interior=places[i%4].crop(((i//4)*2048,775,(i//4+1)*2048,1287))
 interior=ImageEnhance.Color(interior).enhance(.55)
 store=Image.blend(interior,sky,.28)
 store=ImageEnhance.Brightness(store).enhance(.76)
 stores.paste(store,(0,i*512))
 upper=Image.blend(sky,interior,.12)
 d=ImageDraw.Draw(upper,'RGBA')
 for j in range(8):
  x=j*256
  if random.random()<.54:
   for yy in range(0,random.choice([120,270,400]),8):
    d.rectangle((x,yy,x+254,yy+6),fill=(195,190,166,43))
  d.rectangle((x,0,x+4,511),fill=(28,29,30,190))
  d.rectangle((x+6,0,x+7,511),fill=(204,210,190,134))
 d.rectangle((0,0,2047,75),fill=(23,28,32,88))
 glass.paste(upper,(0,i*512))
for n,im in [('Sign',signs),('Glass',glass),('Store',stores)]:
 im.save(out/('T_JDC'+n+'.jpg'),quality=94)
