#!/usr/bin/env python3
"""Generate the print map directly from the same graph used by the game."""
import csv, math
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
with open(ROOT/'Data/Roads.csv',encoding='utf-8') as f:
    records=list(csv.DictReader(f))
S=.286
def X(x): return round(300+float(x)*S,2)
def Y(y): return round(1032+float(y)*S,2)
def point(p): return (X(p['x']), Y(p['y']))
def select(t): return [p for p in records if p['type']==t]
ink='#243e43'
slate='#537175'
muted='#738685'
rust='#be482b'
teal='#007d78'
indigo='#5053a2'
paper='#f6f4ee'
out=['''<svg xmlns="http://www.w3.org/2000/svg" width="1024" height="1344" viewBox="0 0 1024 1344">
<title>皇城竞速 · Capital Racing 北京路网实测图</title>
<desc>原型路网向北朝上。三里屯至望京含两条不共用中途路口的路径，望京以北有两条山路，798 东侧保留独立高架冲刺，西侧两条环赛经南北匝道升至四合院上方。</desc>
<style>text{font-family:"PingFang SC","Noto Sans CJK SC",sans-serif} .num{font-family:"Helvetica Neue",Arial,sans-serif;font-variant-numeric:tabular-nums}</style>
<rect width="1024" height="1344" fill="#f6f4ee"/>
<defs><clipPath id="map"><rect x="34" y="110" width="640" height="1145" rx="6"/></clipPath></defs>''']
def rect(x,y,w,h,c):
    out.append(f'<rect x="{x}" y="{y}" width="{w:.2f}" height="{h:.2f}" fill="{c}"/>')
def line(x,y,a,b,c,w=1,dash=''):
    out.append(f'<path d="M{x} {y} L{a} {b}" fill="none" stroke="{c}" stroke-width="{w}" stroke-linecap="round" stroke-dasharray="{dash or "none"}"/>')
def text(x,y,s,size=15,c=ink,b=400,anchor='start',num=False):
    out.append(f'<text x="{x}" y="{y}" font-size="{size}" fill="{c}" font-weight="{b}" text-anchor="{anchor}" class="{"num" if num else "cn"}">{s}</text>')
def badge(x,y,s,c=ink):
    out.append(f'<circle cx="{x}" cy="{y}" r="12" fill="{c}" stroke="{paper}" stroke-width="2.5"/>')
    text(x,y+5,s,14,paper,700,'middle',True)
def wrench(x,y):
    out.append(f'<g transform="translate({x} {y})"><circle r="9.5" fill="{teal}" stroke="{paper}" stroke-width="2"/>'
               f'<path d="M1 -5 Q2 -6.4 4 -6 L1.6 -3.5 L3.5 -1.6 L6 -4 Q6.5 1.7 1 .9 L-3.2 5.3 Q-5.8 6.1 -5.3 3.2 L-.9 -1 Q-1.6 -3.5 1 -5" fill="{paper}"/></g>')
def length(route): return sum(math.hypot(float(a['x'])-float(b['x']),float(a['y'])-float(b['y'])) for a,b in zip(route,route[1:]))
text(34,44,'皇城竞速     /     Capital Racing',15,teal,700)
text(34,86,'连续路网与试驾路线',32,ink,700)
text(989,47,'01    /    ROAD  NETWORK',14,slate,600,'end',True)
text(989,83,'路网原型图     ·     非实地导航',17,slate,500,'end')
out.append('<g clip-path="url(#map)">')
rect(34,110,640,1145,'#e9e9e1')
rect(34,110,640,Y(-1400)-110,'#d5e1d6')
for x in range(-800,1301,200):
    line(X(x),110,X(x),1255,'#eef0eb',.8)
for y in range(-3200,701,200):
    line(34,Y(y),674,Y(y),'#eef0eb',.8)
for r in select('plot')+select('hutong'):
    x,y=point(r)
    rect(x,y,X(r['x2'])-x,Y(r['y2'])-y,'#c6bbb0' if r['type']=='hutong' else '#d5d6d0')
for r in select('garden'):
    x,y=point(r)
    a,b=X(r['x2']),Y(r['y2'])
    vx,vy=(a-x)/math.hypot(a-x,b-y),(b-y)/math.hypot(a-x,b-y)
    line(x+vx*28*S,y+vy*28*S,a-vx*28*S,b-vy*28*S,'#729457',3.2)
for r in select('road'):
    x,y=point(r)
    width=float(r['width'])
    line(x,y,X(r['x2']),Y(r['y2']),slate if width>=14 else '#82918d',round(width*S*.82,2))
for t in ('northaccess','southaccess'):
    pts=' '.join('%s,%s'%point(r) for r in select(t))
    for color,wd in [(paper,6.5),(indigo,3)]:
        out.append(f'<polyline points="{pts}" fill="none" stroke="{color}" stroke-linecap="round" stroke-linejoin="round" stroke-width="{wd}"/>')
for t,c in [('east',rust),('west',teal),('bridge',indigo),('northloop',indigo),('southloop',indigo)]:
    pts=' '.join('%s,%s'%point(r) for r in select(t))
    for color,wd in [(paper,8),(c,4.7)]:
        out.append(f'<polyline points="{pts}" fill="none" stroke="{color}" stroke-linecap="round" stroke-linejoin="round" stroke-width="{wd}"/>')
for r in select('practice'):
    x,y=point(r)
    rect(x-23,y-18,46,36,slate)
    badge(x,y,'E',teal)
    text(x+32,y+4,'漂移练习场',14,ink,600)
for r in select('gallery'):
    x,y=point(r)
    rect(x-6,y-6,12,12,rust)
    text(x,y+4,'D',11,paper,700,'middle',True)
    line(x,y+5,x,900,rust,1.5)
    rect(x-33,898,120,26,paper)
    text(x+27,916,'798 · 刺猬咖啡',14,ink,600,'middle')
if select('bridge'):
    x,y=point(select('bridge')[0])
    line(x,y,x+36,y+30,indigo,1.5)
    line(x+36,y+30,x+36,940,indigo,1.5)
    badge(x,y,'F',indigo)
    rect(x-55,939,110,26,paper)
    text(x,957,'东环高架冲刺',14,ink,600,'middle')
for route,letter,label in [('northloop','G','北环'),('southloop','H','南环')]:
    x,y=point(select(route)[0])
    badge(x,y,letter,indigo)
    rect(x+27,y-12,42,24,paper)
    text(x+48,y+5,label,15,indigo,600,'middle')
    step=1 if letter=='G' else -1
    for color,wd in [(paper,4.5),(indigo,2)]:
        for side in (-1,1):
            line(x+side*4,y+step*20,x,y+step*25,color,wd)
for r in select('meet'): badge(*point(r),'ABC'[int(r['id'])])
for r in select('repair'):
    x,y=point(r)
    if float(r['x']) < -600:
        # The hutong repair gate sits only fourteen metres from the upper
        # ring in plan. A leader keeps the icon off the raceway.
        line(47,y-8,x,y,paper,3.5)
        line(47,y-8,x,y,teal,1.5)
        out.append(f'<circle cx="{x}" cy="{y}" r="3.3" fill="{teal}" stroke="{paper}" stroke-width="1"/>')
        wrench(47,y-8)
    else:
        wrench(x,y)
for x,y,s in [(160,430,'西线'), (596,514,'东线'),(271,145,'燕 山 山 脊'),(500,166,'长城沿线')]:
    text(x,y,s,15,ink,600,'middle')
for x,y,s in [(130,1152,'胡同 · 四合院'),(298,1083,'三里屯'),(421,658,'望京')]:
    width=len(s)*14+12
    rect(x-width/2,y-16,width,20,paper)
    text(x,y,s,14,ink,500,'middle')
text(76,151,'N',16,ink,700,'middle',True)
out.append('<path d="M76 160 L65 198 L76 190 L87 198 Z" fill="#243e43"/>')
out.append('</g>')
left=709
def section(y,heading):
    line(left,y,989,y,'#b9c3bd')
    text(left,y+33,heading,17,ink,600)
section(111,'赛事入口')
for i,(title,sub) in enumerate([('三里屯','商业街停车场   ·   出生点'),('望京','商务区停车场'),('长城山脚','北坡观景台   ·   +100 m'),('东环高架','798 东口   ·   15 个检查点'),
        ('西城立交 · 北环','两圈   ·   每圈 1.11 km'),
        ('西城立交 · 南环','两圈   ·   每圈 1.14 km')]):
    y=180+i*58
    badge(left+13,y-4,'ABCFGH'[i],indigo if i>=3 else ink); text(left+40,y,title,18,ink,600)
    text(left+40,y+24,sub,15,slate)
section(523,'三里屯 → 望京')
for i,(t,color,label,sub) in enumerate([('east',rust,'东线','第二个街口右转，沿主路向北。'),('west',teal,'西线','穿过有顶车道，沿西侧辅路北行。')]):
    y=595+i*74
    line(left,y-5,left+35,y-5,color,5)
    text(left+50,y,label,16,ink,500)
    text(989,y,f'{length(select(t))/1000:.2f} km',20,color,600,'end',True)
    text(left,y+28,sub,15,slate)
text(left,738,'两线仅在起点与终点相交。',15,slate)
section(770,'道路层级')
for i,(name,color,stroke) in enumerate([('城市主路    15–21 m',slate,5.9),('支路与山路    10–13 m','#82918d',3.2),('胡同与厂巷    6–9 m','#82918d',1.7),('绿带    步行段','#729457',3.2)]):
    y=839+i*33
    line(left,y-5,left+35,y-5,color,stroke)
    text(left+50,y,name,15,ink)
section(975,'地图标记')
wrench(left+13,1039)
text(left+50,1044,'驶过自动维修区或集结点修车',15,slate)
line(left,1070,left+35,1070,indigo,4.7)
text(left+50,1075,'高架冲刺与两条立交环道',15,slate)
text(left+50,1096,'西城桥面高 18 m，桥下可通行',14,slate)
section(1110,'图上量距')
bar=500*S
for i in range(5): rect(left+i*bar/5,1166,bar/5,8,ink if i%2==0 else '#bac5c1')
for i in [0,2,5]:
    text(left+i*bar/5,1198,f'{i*100}'+(' m' if i==5 else ''),14,ink,500,'start' if i==0 else 'middle',True)
text(left,1244,'网格间距 200 m     ·     上北下南',15,slate)
line(34,1284,989,1284,'#b9c3bd')
text(34,1316,'依据运行时路网生成    /    Roads.cpp',14,slate)
text(989,1316,f'{len(select("road"))} 段双向道路    ·    2026 / 12 / 17',14,slate,400,'end')
out.append('</svg>')
(ROOT/'Docs/CityMap.svg').write_text('\n'.join(out),encoding='utf-8')
