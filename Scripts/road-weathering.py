#!/usr/bin/env python3
"""Bake road dust, runoff and rubber from Data/Roads.csv. Requires NumPy and Pillow."""
import csv
import math
from pathlib import Path

import numpy as np
from PIL import Image


ROOT = Path(__file__).resolve().parents[1]
# Match the world-position projection in road-materials.py. Sample pixel centres.
X0, Y0, X1, Y1 = -1024., -2880., 1024., 576.
SIZE = 4096
DX, DY = (X1-X0)/SIZE, (Y1-Y0)/SIZE
RNG = np.random.default_rng(759033)


def smooth(d):
    t = np.clip(d, 0., 1.)
    return t*t*(3.-2.*t)


def bell(distance, spread):
    return np.exp(-np.square(distance/spread))


def field_patch(field, left, top, right, bottom):
    u, v = max(0, math.floor((left-X0)/DX)), max(0, math.floor((top-Y0)/DY))
    u2, v2 = min(SIZE, math.ceil((right-X0)/DX)), min(SIZE, math.ceil((bottom-Y0)/DY))
    x = X0+(np.arange(u,u2,dtype='f')[None,:]+.5)*DX
    y = Y0+(np.arange(v,v2,dtype='f')[:,None]+.5)*DY
    return field[v:v2,u:u2], x, y


def accumulate(target, channel, strength):
    out = target[:,:,channel]
    np.maximum(out, np.rint(np.clip(strength,0.,1.)*255.).astype('uint8'), out=out)


def stain(field, x, y, w, h, amount):
    target, xx, yy = field_patch(field,x-2.8*w,y-2.8*h,x+2.8*w,y+2.8*h)
    broad = bell(xx-x,w)*bell(yy-y,h)
    grains = .77+.23*np.sin(xx*5.17+yy*4.9)*np.cos(xx*3.4-yy*2.9)
    accumulate(target,1,amount*broad*grains)


def verge(field, edge, ends, meetings):
    ax, ay, bx, by, width = edge
    length = math.hypot(bx-ax, by-ay)
    dx, dy = (bx-ax)/length,(by-ay)/length
    mountain = (ay+by)*.5 < -1400.
    if min(ay,by) >= 308.:
        return  # Fence accumulation follows the real edges of the practice apron.
    radius = width*.5
    target,x,y = field_patch(field,min(ax,bx)-radius-3.,min(ay,by)-radius-3.,
                             max(ax,bx)+radius+3.,max(ay,by)+radius+3.)
    along = (x-ax)*dx+(y-ay)*dy
    cross = (y-ay)*dx-(x-ax)*dy
    inward = radius-np.abs(cross)
    if mountain:
        # Small overlaps keep the shoulder continuous across short curve chords.
        extent = smooth((along+1.34)/1.8)*smooth((length-along+1.34)/1.8)
        drift = .20*np.sin(.21*x+.27*y)+.11*np.cos(.67*x-.43*y)
        pockets = .57+.34*np.sin(x*.108+y*.19)+.09*np.sin(x*.63-y*.54)
        dust = bell(inward-.43-drift,1.19)*pockets*extent
        accumulate(target,0,.76*dust)
        return

    # Fade where each street meets a crossing or a parking court. Road widths
    # and endpoints come from the same graph for hutongs and the 798 lanes.
    a, b = (ax,ay),(bx,by)
    begin = 19. if a in meetings else ends[a]*.5+1.4
    end = 19. if b in meetings else ends[b]*.5+1.4
    extent = smooth((along-begin)/4.3)*smooth((length-end-along)/4.3)
    phase = RNG.uniform(0., 2.*math.pi)+1.7*(cross>0.)
    ribbons = .51+.24*np.sin(along*.19+phase)+.17*np.sin(along*.47+phase*1.9)+.08*np.cos(along*.93+phase)
    swerve = .27*np.sin(along*.42+phase)+.19*np.cos(along*.79+phase)
    # A wider silt fan around drains breaks the thin accumulation at the kerb.
    catchment = bell(np.remainder(along+phase*2.1, 26.4)-13.2, 2.2)
    shoulder = bell(inward-.55-swerve,.88+.56*catchment)
    thinner = bell(inward-1.48-swerve,.65)*np.maximum(0.,ribbons-.43)
    accumulate(target,0,extent*(.84*shoulder*ribbons+.38*thinner+.22*shoulder*catchment))
    accumulate(target,1,extent*.39*catchment*bell(inward-.25,.80)*(.66+.25*ribbons))

    # Sanlitun's authored drains already have a site layer. Add a sparse dark
    # catchment at the standard service covers on the rest of the city grid.
    start, finish = (25. if a in meetings else 13.), length-(25. if b in meetings else 13.)
    if width >= 8. and finish-start > 55.:
        s = start+.65*(finish-start)
        stain(field,ax+s*dx-2.1*dy,ay+s*dy+2.1*dx,1.02,.93,.31)


def parking_court(field, x, y):
    for side in (-1.,1.):
        for row in (-8.,-4.,0.,4.,8.):
            front = x+(12.6+RNG.uniform(-.86,.72))*side
            yy = y+row+RNG.uniform(-.54,.54)
            stain(field,front,yy,RNG.uniform(.62,1.19),RNG.uniform(.46,.85),RNG.uniform(.38,.76))
            stain(field,front+.98*side,yy+.10,.45,.38,.39)
        target,xx,yy=field_patch(field,x+side*20.-3.8,y-15.,x+side*20.+3.8,y+15.)
        strip=bell(xx-x-side*19.7,1.42)*smooth((14.5-np.abs(yy-y))/3.)
        accumulate(target,0,strip*(.49+.23*np.cos(yy*.74+side)))


def practice_apron(field, x, y, half):
    target,xx,yy=field_patch(field,x-half-2.,328.,x+half+2.,508.)
    boundary=np.minimum(half-np.abs(xx-x),506.-yy)
    wind=.31*np.cos(yy*.76+xx*.33)+.18*np.sin(xx*.81+yy*.31)
    dust=bell(boundary-.63-wind,1.31)*smooth((yy-329.)/7.)
    accumulate(target,0,dust*(.51+.24*np.sin(yy*.29+xx*.12)))
    for cx,radius,phase in ((x,52.15,1.7),(x-24.,23.2,.8),(x+24.,23.8,3.6)):
        angle=np.arctan2(yy-y,xx-cx)
        arc=bell(np.hypot(xx-cx,yy-y)-radius-.63*np.sin(angle*5.+phase),1.22)
        fade=smooth((np.sin(angle*3.+phase)+.24)/1.23)
        accumulate(target,2,.52*arc*fade)


def main():
    with (ROOT/'Data'/'Roads.csv').open() as source:
        rows=list(csv.DictReader(source))
    edges=[tuple(float(r[k]) for k in ('x','y','x2','y2','width')) for r in rows if r['type']=='road']
    meetings={(float(r['x']),float(r['y'])) for r in rows if r['type']=='meet'}
    ends={}
    for ax,ay,bx,by,width in edges:
        for point in ((ax,ay),(bx,by)):
            ends[point]=max(ends.get(point,0.),width)
    field=np.zeros((SIZE,SIZE,3),dtype='uint8')
    for edge in edges:
        verge(field,edge,ends,meetings)
    for x,y in sorted(meetings):
        parking_court(field,x,y)
    practice=next(r for r in rows if r['type']=='practice')
    practice_apron(field,float(practice['x']),float(practice['y']),float(practice['width'])*.5)
    # The UE texture uses Clamp. A zero border also keeps out-of-map samples neutral in mips.
    field[:8]=field[-8:]=field[:,:8]=field[:,-8:]=0
    Image.fromarray(field).save(ROOT/'Data'/'RoadTextures'/'T_JDRoadWeather.png',optimize=True)


if __name__=='__main__':
    main()
