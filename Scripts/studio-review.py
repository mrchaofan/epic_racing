"""Publish review boards using the verified independent app's frames, without grading."""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
root=Path(__file__).resolve().parents[1]
src=root/'Captures/Packaged'
out=root/'Captures/Sanlitun'
out.mkdir(exist_ok=True)
old=out/'Before'
zh=ImageFont.truetype('/System/Library/Fonts/STHeiti Medium.ttc',30)
en=ImageFont.truetype(str(root/'Content/Type/BarlowCondensed-SemiBold.ttf'),32)
def board(key,shots):
    width,height=1280,720
    stride=height+66
    board=Image.new('RGB',(width*2+8,stride*(len(shots)//2)),'#10151a')
    ink=ImageDraw.Draw(board)
    for i,(folder,name,title) in enumerate(shots):
        x=i%2*(width+8)
        y=i//2*stride
        image=Image.open(folder/(name+'.png')).convert('RGB')
        assert image.size==(width,height),name
        board.paste(image,(x,y))
        ink.text((x+24,y+height+31),f'{i+1:02}',font=en,fill='#ffbc55',anchor='lm')
        ink.text((x+88,y+height+33),title,font=zh,fill='#f4f4ee',anchor='lm')
    board.save(out/(key+'.jpg'),quality=96,subsampling=0)
    board.thumbnail((1280,1350),Image.Resampling.LANCZOS)
    board.save(out/(key+'-preview.jpg'),quality=92,subsampling=0)
board('BeforeAfter',[(folder,name,title+'    /    '+version) for name,title in [
    ('Nose','前灯与车漆'),('E46','车身与轮胎'),('Arrival','三里屯驾驶视角')]
    for folder,version in [(old,'调整前'),(src,'当前独立包')]])
def current(key,items):
    board(key,[(src,name,title) for name,title in items])
current('Driving',[
    ('PowerSlide','E46   /   动力漂移'),('Burnout','起步胎烟'),
    ('BrakeMarks','双踏板制动痕迹'),('Dirt','山路外侧的扬尘')])
current('Places',[
    ('Wangjing','望京 SOHO 与阿里园区'),('Cafe','798 艺术区 · 刺猬咖啡'),
    ('Siren','巡逻车追逐'),('Wall','南侧围墙')])
current('Scenery',[
    ('Street','三里屯商业街'),('ArtPark','798 入口'),
    ('North','山路北望'),('South','山路南望')])
