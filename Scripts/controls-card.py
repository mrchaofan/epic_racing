"""Render the Capital Racing keyboard reference from two input-test captures."""
from argparse import ArgumentParser
from functools import lru_cache
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont, ImageOps


ROOT = Path(__file__).resolve().parents[1] / 'Captures'
parser = ArgumentParser(description=__doc__)
parser.add_argument('--preview', action='store_true', help='Read editor captures instead of packaged captures')
source = ROOT if parser.parse_args().preview else ROOT / 'Packaged'
output = ROOT / 'Sanlitun' / 'Controls.jpg'

# Layout in final pixels. Render type, arrows and the checker flag at 2x.
W, H, S = 1920, 1440, 2
paper, ink, grey, rule = '#f7f8f6', '#13212c', '#475a67', '#c5d0d3'
gold, chalk = '#ffc449', '#fcfcfc'
canvas = Image.new('RGB', (W*S, H*S), paper)
pen = ImageDraw.Draw(canvas)


@lru_cache(None)
def font(face, size):
    file, idx = {
        'body': ('Hiragino Sans GB.ttc', 0), 'bold': ('Hiragino Sans GB.ttc', 2),
        'key': ('Avenir Next.ttc', 0), 'logo': ('Avenir Next.ttc', 9),
        'number': ('Supplemental/DIN Alternate Bold.ttf', 0),
    }[face]
    return ImageFont.truetype('/System/Library/Fonts/'+file, size*S, index=idx)


def label(x, y, value, size, face='bold', fill=ink, *, align='left', maxwidth=None):
    f = font(face, size)
    l, t, r, b = pen.textbbox((0, 0), value, font=f)
    if maxwidth is not None and r-l > maxwidth*S:
        raise ValueError(f'{value}: {(r-l)/S} px exceeds {maxwidth} px')
    px = x*S-l-{'left': 0, 'center': .5, 'right': 1}[align]*(r-l)
    pen.text((round(px), round(y*S-(b+t)/2)), value, fill=fill, font=f)


def rect(x, y, w, h, fill, radius=0):
    pen.rounded_rectangle((x*S, y*S, (x+w)*S-1, (y+h)*S-1), radius*S, fill)


def poly(points, color):
    pen.polygon([(x*S, y*S) for x, y in points], fill=color)


def cap(x, y, key, w=72, h=62, *, bright=False, arrow=False):
    color = ink if bright else chalk
    rect(x, y-h/2+5, w, h, '#ac791d' if bright else '#9eabb1', 9)
    rect(x, y-h/2, w, h, gold if bright else ink, 9)
    if arrow:
        # Simple arrow keycaps, independent of the system's symbol fonts.
        dx, dy = {'L': (-1,0), 'R': (1,0), 'U': (0,-1), 'B': (0,1)}[key]
        points = [(-14,-2), (5,-2), (-2,-10), (1,-13), (15,0),
                  (1,13), (-2,10), (5,2), (-14,2)]
        poly([(x+w/2+a*dx-b*dy, y+b*dx+a*dy) for a, b in points], color)
    else:
        size = min(int(h*.60), 29 if len(key)>1 else 52)
        label(x+w/2, y-1, key, size, 'key', color, align='center', maxwidth=w-10)


def heading(x, title):
    rect(x, 164, 10, 41, gold)
    label(x+28, 185, title, 42)


def binding(x, row, keys, title, note=None):
    y = 294+127*row
    if row:
        rect(x, y-63, 540, 2, rule)
    if keys == 'arrows':
        for dx, dy, key in [(0,0,'U'),(-50,47,'L'),(0,47,'B'),(50,47,'R')]:
            cap(x+50+dx, y-25+dy, key, 44, 38, arrow=True)
    elif keys in ('AD', 'JKL'):
        width, pitch = (67, 77) if len(keys) == 2 else (45, 51)
        for i, key in enumerate(keys):
            cap(x+pitch*i, y, key, width)
    elif keys == 'map':
        cap(x, y, 'M', 60)
        cap(x+70, y, 'Tab', 78)
    else:
        cap(x, y, keys, {'Space': 144, 'Esc': 92}.get(keys,72))
    label(x+172, y-21 if note else y, title, 35, maxwidth=368)
    if note:
        label(x+172, y+27, note, 27, 'body', grey, maxwidth=368)


def example(y, name, keys, caption):
    x = 1288
    path = source / (name+'.png')
    with Image.open(path) as shot:
        image = ImageOps.fit(shot.convert('RGB'), (560*S, 315*S), Image.Resampling.LANCZOS)
    canvas.paste(image, (x*S, y*S))
    for i, key in enumerate(keys):
        if i:
            label(x+74, y+358, '+', 31, 'key', align='center')
        cap(x+i*93, y+358, key, 55, 46, arrow=True)
    label(x+76+(len(keys)-1)*93, y+358, caption, 30)


# Header echoes the flag and amber highlights on the in-game race display.
for col in range(5):
    for row in range(4):
        if (row+col)%2 == 0:
            x, y = 85+15*col-4*row, 42+15*row
            poly([(x,y), (x+15,y), (x+11,y+15), (x-4,y+15)], ink)
label(186, 71, '键盘操作速查', 61)
label(1848, 71, 'Capital Racing', 51, 'logo', align='right')
label(1420, 72, '皇城竞速', 40, 'bold', align='right')
poly([(1452,51), (1462,51), (1451,92), (1441,92)], gold)
rect(72, 128, 1776, 3, ink)

heading(72, '驾驶')
heading(680, '导航、赛事与车库')
heading(1288, '镜头')
for i, entry in enumerate([
    ('W', '加速', '倒车时按住，逐渐刹停再前进'),
    ('S', '刹车  /  倒车', '前进时按住，刹停后自动倒车'),
    ('AD', '左转  /  右转', '高速时点按微调，长按过弯'),
    ('Space', '手刹'),
    ('H', '按住鸣笛'),
    ('JKL', '切换 TC/ESC/ABS', '默认 TC、ABS 开，ESC 关'),
]):
    binding(72, i, *entry)
for i, entry in enumerate([
    ('map', '打开或关闭地图', '按 M 或 Tab，游戏继续运行'),
    ('arrows', '菜单中选择', '车库内上下选项目，左右调整'),
    ('F', '集结点停车报名', '菜单中确认导航或保存改装'),
    ('G', '集结点停车进车库', '追逐中无法报名或改车'),
    ('X', '取消或返回', '比赛中按住 1 秒弃赛'),
    ('Esc', '暂停菜单与退出游戏', '菜单内按 Home 回集结中心'),
]):
    binding(680, i, *entry)

rect(72, 1005, 1148, 2, rule)
for x, key, title in [(72, 'N', '昼夜快进'), (277, 'P', '锁定时间'), (482, 'T', '遥测'),
                      (650, 'F9', '界面'), (818, 'V', '震动'), (986, 'F2', '辅助菜单')]:
    cap(x, 1080, key, 62, 52)
    label(x+76, 1064 if key == 'F2' else 1080, title, 30)
    if key == 'F2':
        label(x+76, 1097, '选中 ABS', 24, 'body', grey)

cap(1288, 263, 'C', 64, 55)
label(1372, 263, '切换视角', 32)
cap(1585, 263, 'Q', 64, 55)
label(1669, 263, '按住回看', 32)
label(1288, 330, '按住方向键绕车观察，松开复位', 29, 'body', grey)
example(369, 'LookLeft', 'L', '从车身左侧看')
example(768, 'LookDiagonal', 'BR', '从右前方看')

# With both keys held, throttle and brake each keep their normal input.
rect(0, 1172, W, H-1172, ink)
label(72, 1248, '双踏板操作', 46, 'bold', chalk)
cap(72, 1342, 'W', 96, 81, bright=True)
label(205, 1342, '+', 50, 'key', chalk, align='center')
cap(242, 1342, 'S', 96, 81, bright=True)
rect(425, 1227, 2, 158, '#475968')
label(506, 1274, '同时按住 W 和 S', 34, 'bold', chalk)
label(506, 1342, '油门和前后轮制动同时生效', 32, 'bold', gold)
rect(1250, 1227, 2, 158, '#475968')
for y, key, keep, result in [(1261, 'S', 'W', '前进'), (1348, 'W', 'S', '倒车')]:
    label(1320, y, '松开 '+key+'，按住 '+keep, 33, 'bold', chalk)
    poly([(1642,y-3), (1683,y-3), (1673,y-13), (1677,y-17), (1695,y),
          (1677,y+17), (1673,y+13), (1683,y+3), (1642,y+3)], gold)
    label(1740, y, result, 42, 'bold', gold)

output.parent.mkdir(exist_ok=True)
canvas.resize((W,H), Image.Resampling.LANCZOS).save(output, quality=95, subsampling=0, optimize=True)
print(output)
