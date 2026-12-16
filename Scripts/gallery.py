"""Contact sheet from actual UMG-free in-engine test frames, no color edits."""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
root=Path(__file__).resolve().parent.parent
import sys
source=root/'Captures'/('Packaged' if '--packaged' in sys.argv else '')
sheet=Image.new('RGB',(1800,4*377),'#101418')
names=['BMW M3 GTR E46','Nissan Skyline GT-R R34','Porsche 911 Turbo 930','Mazda RX-7 FD','Toyota Supra A80','Honda NSX NA1','Mazda MX-5 NA','Ford Mustang GT 1967','Audi R8 V10 quattro','Honda Civic Type R FK8','Dodge Challenger SRT Demon','Lotus Elise S2']
draw=ImageDraw.Draw(sheet)
font=ImageFont.truetype(str(root/'Content/Type/BarlowCondensed-SemiBold.ttf'),25)
for i,n in enumerate(names):
 # The controller test burns out immediately before the E46 launch. Its steady
 # garage-angle shot from the drive pass avoids smoke from the previous case.
 name='E46.png' if i==0 and (source/'E46.png').exists() else f'Fleet{i:02d}.png'
 im=Image.open(source/name).convert('RGB')
 x=i%3*600;y=i//3*377
 sheet.paste(im.resize((596,335),Image.Resampling.LANCZOS),(x,y))
 draw.text((x+15,y+338),f'{i+1:02}',fill='#FFBC55',font=font)
 draw.text((x+56,y+338),n,fill='#F2F1EB',font=font)
sheet.save(root/'Captures/Fleet.jpg',quality=94)
sheet.thumbnail((1080,910))
sheet.save(root/'Saved/QA/fleet-preview.jpg',quality=92)
