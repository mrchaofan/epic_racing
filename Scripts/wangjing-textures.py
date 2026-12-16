"""Original fictional stop, area signage and pedestrian wayfinding for Wangjing."""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
import math
directory=Path(__file__).resolve().parents[1]/'Data'/'CityTextures'
page=Image.new('RGB',(2048,2048),'#eee9d9')
d=ImageDraw.Draw(page)
blue='#153b48'
paper='#f1eddb'
brown='#ad5435'
teal='#167468'
orange='#eb6521'
def write(x,y,line,size,col,cn=False,anchor='lm'):
    name='/System/Library/Fonts/'+('Hiragino Sans GB.ttc' if cn else 'Supplemental/DIN Alternate Bold.ttf')
    d.text((x,y),line,fill=col,anchor=anchor,font=ImageFont.truetype(name,size,index=1 if cn else 0))
for j,(name,english,num) in enumerate([('望 京 西 路','WANGJING   WEST   ROAD','16'),('望 京 东 路','WANGJING   EAST   ROAD','72')]):
    y=256*j
    d.rectangle((0,y,2048,y+255),fill=blue if j else teal)
    d.rectangle((25,y+24,244,y+230),fill=paper)
    write(134,y+128,num,146,blue,anchor='mm')
    write(323,y+94,name,103,paper,True)
    write(329,y+195,english,47,paper)
    write(1970,y+88,'北京公交',72,paper,True,'rm')
    write(1970,y+185,'BEIJING   PUBLIC   TRANSIT',39,paper,anchor='rm')
# Schematic transfer guide, drawn specifically for the compressed game map.
d.rectangle((0,512,799,665),fill=teal)
write(48,594,'望京导览',64,paper,True)
write(756,601,'WANGJING',39,paper,anchor='rm')
for x in [30,177,382,618]:
    for y in [706,865,1028,1238]:
        d.rectangle((x,y,x+120,y+97),'#d1cbb5')
d.line([(46,820),(331,820),(331,993),(499,993),(499,1342)],fill=teal,width=19)
d.line([(62,1289),(230,1289),(230,1090),(490,1090),(724,868)],fill=brown,width=18)
for x,y in [(62,1289),(230,1289),(230,1090),(490,1090),(724,868),(331,993),(499,993),(499,1342)]:
    d.ellipse((x-15,y-15,x+15,y+15),fill=paper,outline=blue,width=7)
write(43,1434,'北上观景台',43,blue,True)
write(741,1434,'东至艺术区',43,brown,True,'rm')
# An abstract evening concert poster beside the map.
d.rectangle((800,512,1599,1535),fill='#252633')
for i in range(11):
    extent=i*19
    d.ellipse((857+extent,560+extent,1532-extent,1235-extent),fill=(179+6*i,60+9*i,45+6*i))
for i in range(11):
    x=882+i*61
    y=850+100*math.sin(i*.79)
    d.line((x,y,x,1243),fill=paper,width=8)
write(863,1338,'夏夜音乐会',80,paper,True)
write(870,1453,'SUMMER   CONCERT    /    20:30',43,paper)
d.rectangle((1600,512,2047,1535),fill=blue)
write(1820,648,'望京',104,paper,True,'mm')
write(1820,769,'WANGJING',58,paper,anchor='mm')
for i,num in enumerate(['16','72','109']):
    cy=938+192*i
    d.rectangle((1656,cy-79,1995,cy+79),fill=paper)
    write(1822,cy,num,98,blue,anchor='mm')
for k,(label,en) in enumerate([('望京广场','WANGJING  PLAZA'),('阿里巴巴北京朝阳科技园','ALIBABA  BEIJING  CAMPUS')]):
    y=1536+k*256
    d.rectangle((0,y,2047,y+255),fill='#202a2c' if not k else '#f2ebdd')
    d.rectangle((32,y+35,65,y+221),fill=teal if not k else orange)
    write(108,y+129,label,141 if not k else 102,paper if not k else blue,True)
    write(1980,y+152,en,72 if not k else 57,paper if not k else brown,anchor='rm')
page.save(directory/'T_JDWangjing.png')
