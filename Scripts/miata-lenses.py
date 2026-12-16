"""NA lamps, in physical centimetres from the car centreline.
Only the inner red ring and the clear reverse cells emit. The patterned
outside indicator remains a reflector. This texture is authored from scratch.
"""
from pathlib import Path
import numpy as np
from PIL import Image
out=Path(__file__).resolve().parents[1]/'Data/CarArt'
y,x=np.mgrid[0:512,0:1024]
x=33.25+38*(x+.5)/1024
z=75.25-17*(y+.5)/512
def ramp(a,b,t):
    v=np.clip((t-a)/(b-a),0.,1.)
    return v*v*(3.-2.*v)
def blend(src,dest,q):return src+(np.array(dest)-src)*q[...,None]
def save(name,data):
    Image.fromarray(np.uint8(np.clip(data,0,255))).save(out/('T_JDNA'+name+'.png'))
def tone(rgb,scale):return np.array(rgb)*scale[...,None]
# A shallow curved perimeter follows the original pressed shell.
u=(x-52.18)/17.92
v=(z-66.92+u*.44)/7.31
r=(abs(u)**3.3+abs(v)**3.3)**(1/3.3)
scale=.66+.24*(1-r)+.22*np.exp(-((v-.38)/.37)**2)
rgb=tone([125,13,21],scale)
rgb=blend(rgb,[46,6,11],ramp(.77,1,r))
rgb=blend(rgb,[18,10,13],ramp(.9,.975,r))
# Linear refractor ridges, corner reflector and fluted outer turn signal.
fx,fy=x*15,z*21
f=.56+.21*np.cos(fx)+.13*np.sin(fy)+.1*np.cos(fx+fy)
tc=np.maximum(abs((x-50.7)/3.52)+.58*(z-63.54)/3.17,(63.54-z)/2.12)
rgb=blend(rgb,tone([164,16,19],.46+.67*f),ramp(1.05,.79,tc))
amber=np.hypot((x-60.5)/6.75,(z-66.68)/4.35)
rgb=blend(rgb,[56,12,11],ramp(1.22,.96,amber))
bowl=(.49+.23*f+.23*np.exp(-((z-65.2)/1.2)**2))*(1-.33*amber)
rgb=blend(rgb,tone([217,85,12],bowl),ramp(1.04,.74,amber))
rgb+=tone([51,30,6],np.exp(-((x-60.4)/2.8)**2-((z-66.2)/1.7)**2))
# Concentric brake annulus with a small frosted clear centre, inboard.
rx=x-41.25
rz=(z-66.82)*.99
dist=np.hypot(rx,rz)
a=np.arctan2(rz,rx)
ridges=.44+.22*np.cos(56*a)+.19*np.cos(dist*21)+.15*np.cos(48*a-13*dist)
rgb=blend(rgb,[34,7,10],ramp(6.,5.5,dist))
rgb=blend(rgb,tone([197,16,24],.65+.6*ridges),ramp(5.46,5.18,dist))
rgb=blend(rgb,[68,6,10],ramp(3.78,3.57,dist))
rgb=blend(rgb,tone([160,156,150],.68+.29*f+.12*np.cos(rz*5)),ramp(3.52,3.23,dist))
rgb+=tone([14,11,12],ramp(.94,.76,r)*np.exp(-((v-.57)/.16)**2))
rgb*=1+.023*np.sin(z*36)[...,None]
save('Lens',rgb)
brake=ramp(5.48,5.06,dist)*ramp(3.48,3.97,dist)*(.62+.38*ridges)
reverse=ramp(3.43,3.09,dist)*(.61+.39*f)
save('Mask',np.stack([brake,reverse,reverse*0],axis=-1)*255)
