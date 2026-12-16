"""Original spray stencils, paste-ups and distressed concrete. Pillow + NumPy."""
from pathlib import Path
from PIL import Image,ImageDraw,ImageFilter,ImageFont
import numpy as np, random as R, math

ROOT=Path(__file__).resolve().parents[1]/'Data'
OUT=ROOT/'CityTextures'
R.seed(32794)
rng=np.random.default_rng(7321)

def noise(w,h,n,m):
    a=rng.normal(0,1,(m,n)).astype('f')
    return np.asarray(Image.fromarray(a).resize((w,h),Image.Resampling.BICUBIC))

def save(arr,name):
    Image.fromarray(np.clip(arr,0,255).astype('uint8')).save(OUT/('T_JDWall'+name+'.png'),compress_level=2)

def concrete():
    def load(kind):
        return np.asarray(Image.open(ROOT/'Scenery'/('concrete_wall_009_1k_'+kind+'.jpg')),dtype='f')
    rgb=load('BaseColor')
    rough=load('Roughness')
    if rough.ndim==3:rough=rough[:,:,0]
    normal=load('Normal')
    row,col=np.indices((1024,1024),dtype='f')
    slabs=[];bumps=[]
    for panel in range(4):
        cloud=noise(1024,1024,11,7)
        sand=noise(1024,1024,153,138)
        dust=noise(1024,1024,662,609)
        cap=np.exp(-row/79)
        toe=np.exp(-np.abs(row-901)/123)
        runoff=np.maximum(0,1+noise(1024,1024,72,4)*.57+noise(1024,1024,341,7)*.22)
        grime=(cap*.39+toe*.57)*runoff
        stains=Image.new('L',(1024,1024))
        d=ImageDraw.Draw(stains)
        for i in range(23):
            x=R.randint(2,1022)
            y=R.choice([0,0,0,342,684])
            width=R.randint(1,9)
            length=R.randint(61,580)
            d.polygon([(x-width,y),(x+width,y),(x+R.uniform(-8,8),y+length)],R.randint(75,239))
        oxides=np.asarray(stains.filter(ImageFilter.GaussianBlur(3)),dtype='f')/255
        oxides*=np.clip(1+.34*sand+.25*dust,0,1.25)
        spall=np.maximum(0,(sand*.18+dust*.18+cloud*.22+.34*grime-.43))
        joint=np.minimum(col,1023-col)
        edge=np.exp(-joint/8.4)
        tone=[.87,.98,.82,.945][panel]+.048*cloud+.03*sand+.019*dust
        # Soft water tracks sit behind sharp pock marks and brown oxide blooms.
        walls=rgb*tone[:,:,None]*[.97,.995,1.056]
        walls-=np.clip(grime,0,1.1)[:,:,None]*[69,64,59]
        walls-=oxides[:,:,None]*[33,68,87]
        walls-=spall[:,:,None]*[103,94,85]
        walls-=edge[:,:,None]*[114,106,102]
        walls=np.maximum(walls,24)
        ao=rough*.84+22+spall*74-oxides*17
        slabs.append(np.dstack((walls,ao)))
        dy,dx=np.gradient(-spall*.25-edge*.82)
        n=normal/127.5-1.
        n[:,:,0]=n[:,:,0]*1.73-dx
        n[:,:,1]=n[:,:,1]*1.73+dy
        n/=np.maximum(.01,np.linalg.norm(n,axis=2,keepdims=True))
        bumps.append(127.5*(1.+n))
    save(np.concatenate(slabs,axis=1),'Slab')
    save(np.concatenate(bumps,axis=1),'SlabN')

if __name__=='__main__':concrete()

INK='#141a25';CREAM='#f5ddb1';CHALK='#faf3dd';ORANGE='#e4572b';BLUE='#1e888d';GOLD='#efaa36'

def panel(w):
    return Image.new('RGBA',(w,512))

def curve(points,steps=30):
    a,b,c,d=np.array(points)
    t=np.linspace(0,1,steps)[:,None]
    return list(map(tuple,((1-t)**3*a+3*t*(1-t)**2*b+3*t*t*(1-t)*c+t**3*d).astype(int)))

def splat(img,x,y,r,colour):
    d=ImageDraw.Draw(img)
    for _ in range(int(3*r)):
        a=R.uniform(0,6.283)
        l=R.random()**1.7*r
        q=R.uniform(.55,4.4)*(1-l/r)+.5
        dx=x+math.sin(a)*l;dy=y+math.cos(a)*l
        d.ellipse((dx-q,dy-q,dx+q,dy+q),colour)
    for _ in range(3):
        dx=x+R.uniform(-.3,.3)*r
        dy=y+R.uniform(-.12,.12)*r
        end=dy+R.uniform(12.,101.)
        size=R.randint(2,4)
        d.line((dx,dy,dx+1,end),fill=colour,width=size)
        d.ellipse((dx-size+1,end-size,dx+size+1,end+size),colour)

def star(d,x,y,s,c):
    d.polygon([(x,y-s),(x+s*.19,y-s*.22),(x+s*.78,y),(x+s*.19,y+s*.16),
               (x,y+s),(x-s*.15,y+s*.19),(x-s*.78,y),(x-s*.15,y-s*.19)],c)

def dog():
    im=panel(564);d=ImageDraw.Draw(im)
    def poly(colour,points):
        d.polygon([(x+282,y) for x,y in points],colour)
    def side(s,colour,points):
        poly(colour,[(s*x,y) for x,y in points])
    burnt='#9f4028';tan='#db813e'
    for s in (-1,1):
        # Asymmetric, cropped ears and two sweeping contours down to the ruff.
        side(s,INK,[(-3,95),(43,101),(78,115),(126,61),(205,20+12*s),(204,54),
          (197,89),(178,143),(140,181),(174,209),(164,209),(198,244),(184,247),
          (202,274),(218,320),(184,305),(196,330),(168,326),(192,367),(154,354),
          (149,385),(116,384),(147,430),(117,421),(138,458),(44,458),(-3,465)])
        side(s,tan if s==-1 else burnt,[(0,117),(40,118),(78,131),(132,77),(186,46+10*s),
          (176,108),(143,162),(127,179),(155,212),(143,208),(179,247),(153,237),
          (185,283),(148,269),(177,307),(146,304),(163,335),(131,323),(121,367),(0,368)])
        side(s,INK,[(99,143),(130,103),(169,71+6*s),(151,135),(133,153),(122,174)])
        side(s,'#bb5841',[(116,143),(135,113),(159,94),(129,146),(134,129)])
        side(s,CREAM,[(99,128),(130,86),(169,57+12*s),(118,112)])
        side(s,INK,[(0,128),(45,135),(94,163),(116,187),(81,177),(53,174),(93,191),
          (43,187),(68,206),(51,235),(32,285),(0,273)])
        side(s,CREAM,[(0,126),(34,143),(49,162),(26,160),(32,181),(16,205),(4,247),(0,248)])
        side(s,INK,[(35,223),(69,202),(112,209),(147,197),(129,222),(125,240),
          (107,263),(82,267),(49,250),(23,267)])
        side(s,GOLD,[(48,228),(67,219),(115,225),(98,245),(79,248),(60,239)])
        ex=282+s*81
        d.ellipse((ex-13,218,ex+13,245),INK)
        d.ellipse((ex-9,221,ex-2,228),CHALK)
        side(s,CREAM,[(48,203),(75,182),(102,186),(112,194),(82,192)])
        side(s,INK,[(106,266),(138,233),(129,262),(157,251),(132,283),(156,281),
                    (142,307),(105,330),(134,324),(113,356),(75,378),(109,398),
                    (82,413),(42,402),(0,430),(0,270)])
        side(s,CREAM if s<0 else '#d8ae80',[(0,272),(38,257),(68,253),(100,271),(129,276),
              (112,288),(142,285),(125,308),(145,301),(116,334),(97,343),(80,371),
              (62,387),(43,391),(0,380)])
        side(s,INK,[(0,311),(15,337),(44,348),(78,347),(94,336),(106,314),(109,342),
                    (84,368),(48,395),(0,402)])
        side(s,CHALK,[(0,342),(26,357),(71,355),(62,369),(41,371),(31,365),(0,362)])
        side(s,CHALK,[(76,352),(94,343),(83,372)])
        for j in range(6):
            xx=282+s*(57+21*math.sin(2.4*j))
            yy=314+j*4
            d.ellipse((xx-3,yy-2,xx+2,yy+2),INK)
        side(s,INK,[(0,256),(32,256),(52,266),(52,293),(35,318),(0,339)])
        side(s,'#485262',[(0,263),(31,264),(43,274),(11,278),(0,285)])
        side(s,INK,[(0,373),(55,379),(106,367),(152,404),(119,405),(154,440),(92,429),(71,477),(0,472)])
        side(s,ORANGE,[(0,402),(66,391),(101,380),(115,395),(82,398),(105,403),(41,427),(0,434)])
        side(s,CREAM,[(64,411),(80,404),(88,407),(78,415)])
        side(s,tan,[(20,456),(81,423),(63,455),(85,439),(60,463)])
    d.polygon([(255,372),(282,377),(312,371),(311,395),(297,412),(273,414),(256,397)],'#df675c')
    d.line((282,381,281,401),fill=burnt,width=4)
    d.polygon([(265,427),(283,420),(299,428),(297,453),(282,464),(266,455)],fill=GOLD,outline=INK,width=4)
    star(d,282,442,11,INK)
    return im

LETTERS={
'J':[(5,8),(120,4),(104,35),(90,34),(76,129),(43,169),(-4,141),(-14,91),(27,107),(31,124),(42,110),(54,40),(-9,45)],
'I':[(16,3),(111,12),(92,38),(79,40),(60,124),(93,116),(76,159),(-13,169),(4,131),(22,128),(43,43),(4,49)],
'N':[(3,24),(-13,8),(47,5),(70,86),(88,14),(129,-8),(98,154),(67,170),(45,90),(26,159),(-8,161),(16,47)],
'G':[(131,1),(104,49),(97,34),(57,45),(33,110),(66,122),(77,98),(55,101),(67,72),(138,52),(113,153),(87,169),(85,150),(45,165),(-4,132),(6,58),(45,17)],
'7':[(7,11),(134,1),(104,48),(65,124),(69,150),(-1,173),(38,105),(5,111),(15,87),(52,80),(78,41),(16,52),(-6,76)],
'9':[(27,7),(105,3),(121,41),(81,158),(30,174),(58,107),(6,116),(-4,64)],
'8':[(21,10),(96,0),(119,33),(97,76),(113,91),(93,149),(26,172),(-6,145),(3,93),(23,79),(5,62)]}
HOLES={'8':[[(44,42),(80,34),(68,56),(45,67)],[(34,110),(73,93),(64,122),(29,133)]],
       '9':[[(48,42),(80,34),(67,70),(32,79)]]}

def lettering(word,pal):
    im=panel(1810);d=ImageDraw.Draw(im)
    fill,shade,edge,glint=pal
    layout=[]
    for i,c in enumerate(word):
        x=190+i*1480/len(word)
        def pts(shape):
            return [(x+(u-v*.13)*(13/len(word)),61+v*2+math.sin(i*2.)*8) for u,v in shape]
        layout.append((pts(LETTERS[c]),[pts(p) for p in HOLES.get(c,[])]))
    for n,colour in [(71,edge),(57,INK),(38,shade),(20,INK)]:
        for p,_ in layout:
            q=[(x+21,y+25) for x,y in p]
            d.line(q+q[:1],fill=colour,width=n,joint='curve')
            d.polygon(q,colour)
    for p,holes in layout:
        mask=Image.new('L',im.size);m=ImageDraw.Draw(mask)
        m.polygon(p,255)
        for h in holes:m.polygon(h,0)
        tile=panel(1810);t=ImageDraw.Draw(tile)
        t.rectangle((0,0,1810,512),fill)
        t.polygon([(0,341),(650,233),(916,258),(1600,127),(1810,184),(1810,512),(0,512)],shade)
        for j in range(97):
            x=R.randrange(1800); y=R.randrange(96,450); r=R.randrange(2,7)
            t.ellipse((x-r,y-r,x+r,y+r),fill=glint if y<220 else fill)
        im.paste(tile,(0,0),mask)
        for q in [p]+holes:
            d.line(q+q[:1],fill=INK,width=15,joint='curve')
            for (a,b),(c,e) in zip(q,q[1:]+q[:1]):
                if c-a>47:
                    d.line((a+8,b+11,c-13,e+11),fill=glint,width=7)
    for i in range(9):star(d,R.randint(173,1670),R.randint(121,331),R.randint(8,37),CHALK)
    return im

def aerosol(im,centre,width,colors):
    d=ImageDraw.Draw(im)
    for i in range(42):
        x=centre+R.uniform(-.5,.5)*width;y=R.uniform(124,366)
        r=R.uniform(36.,106.);c=R.choice(colors)
        if i%3==0:splat(im,x,y,1.27*r,c)
        if i%2:d.ellipse((x-r,y-r,x+r,y+r),c)
        else:d.polygon([(x-r,y+r*.6),(x+r*1.37,y-r*.88),(x+r*.89,y+.15*r)],c)
    for _ in range(29):
        u=centre+R.uniform(-.51,.51)*width;y=R.uniform(76,439)
        d.polygon([(u,y),(u+R.uniform(-211.,279.),y-41),(u,y+R.uniform(1.,8.))],R.choice(colors))

def tag(im,x,y,scale,col,variant):
    d=ImageDraw.Draw(im)
    for j in range(10):
        a=x+j*50*scale
        h=R.uniform(-61,19)
        pts=[(a+scale*u,y+v*scale) for u,v in
             [(0,64),(R.uniform(30,110),h-70),(R.uniform(-51,27),h),(56,54)]]
        d.line(curve(pts),fill=col,width=max(3,int(R.uniform(5,13)*scale)))
        d.line((a,y+56*scale,a+R.uniform(44,146)*scale,y-76*scale),fill=col,width=max(3,int(5*scale)))
    d.line(curve([(x-79*scale,y+76*scale),(x+413*scale,y+45*scale),
                  (x+748*scale,y+29*scale),(x+342*scale,y+124*scale)]),fill=col,width=int(8*scale))
    if variant:
        d.line([(x+i*28*scale,y+(R.uniform(-125,-93) if i%2 else -160)*scale)
                for i in range(5)],fill=col,width=int(8*scale))

def poster(im,x,y,deg,title,c,n):
    p=Image.new('RGBA',(193,253),CREAM);d=ImageDraw.Draw(p)
    face=ImageFont.truetype('/System/Library/Fonts/Supplemental/DIN Alternate Bold.ttf',61)
    d.rectangle((10,10,182,243),c)
    d.text((96,47),title,CREAM,font=face,anchor='mm',stroke_width=1)
    if n%3==0:
        p.alpha_composite(dog().resize((156,128)),(19,77))
    elif n%3==1:
        for a in range(1,12):
            d.ellipse((34+a*5,83+a*5,159-a*5,208-a*5),outline=CREAM,width=3)
    else:
        for a in range(4):
            d.polygon([(19,94+a*26),(90,124+a*26),(172,77+a*26),(91,103+a*26)],CREAM)
    for i in range(3):
        for j in range(8):
            a=25+j*18
            d.line((a,219+i*7,a+R.randint(8,17),219+i*7),CREAM,3)
    for _ in range(61):
        k=R.randint(-5,198);h=R.randint(231,272)
        d.polygon([(k-5,253),(k,h),(k+7,252)],(0,0,0,0))
    p=p.rotate(deg,resample=Image.Resampling.BICUBIC,expand=True)
    im.alpha_composite(p,(x,y))

def murals():
    atlas=Image.new('RGBA',(4096,2048))
    def paste(im,x,y):
        w,h=im.size
        a=np.asarray(im).copy()
        # Variable coverage, crumbling edges and gouges through older paste-ups.
        erode=Image.fromarray(a[:,:,3]).filter(ImageFilter.MinFilter(5))
        edge=(a[:,:,3].astype('f')-np.asarray(erode))/255.
        flecks=noise(w,h,w//4,h//4)
        chalk=noise(w,h,w//16,h//16)
        sand=noise(w,h,w//2,h//2)
        fade=np.clip(.945-.07*chalk-.18*edge-.046*sand-.08*flecks,0.,1.)
        fade*=1-np.clip((sand+.68*flecks+.57*chalk-1.58)*1.65,0,1)
        t=np.arange(h)[:,None];s=np.arange(w)[None,:]
        fade*=np.clip((np.minimum(t,h-1-t)-16)/29,0,1)
        fade*=np.clip((np.minimum(s,w-1-s)-37)/28,0,1)
        a[:,:,3]=(a[:,:,3]*fade).astype('uint8')
        a[:,:,:3]=np.clip(a[:,:,:3].astype('f')+(6*sand+4*chalk)[:,:,None],0,255)
        atlas.paste(Image.fromarray(a),(x,y))
    hero=panel(4096)
    aerosol(hero,1950,3350,[INK,BLUE,ORANGE,INK,CREAM])
    d=ImageDraw.Draw(hero)
    for i in range(9):
        y=155+i*29
        d.polygon([(558,y),(2050,125+i*19),(3566,y-35),(2840,y+83),(1234,y+36)],(INK,BLUE,ORANGE)[i%3])
    d.ellipse((1754,32,2309,486),GOLD,outline=INK,width=16)
    for i in (-1,1):
        for j in range(6):
            a=2033+i*151
            b=95+44*j
            d.polygon([(a,b),(a+i*(627-24*j),b-36),(a+i*419,b+15),(a,b+49)],INK)
            d.polygon([(a,b+13),(a+i*(560-30*j),b-21),(a+i*408,b+9),(a,b+32)],CREAM)
    hero.alpha_composite(lettering('JING',('#96e1cc','#2487a5','#ff6a3a',CHALK)).resize((1550,444)),(268,40))
    hero.alpha_composite(dog().resize((612,469)),(1720,18))
    # Hand-cut slanted ink stencils, with an offset shadow and broken fills.
    for x,c in [(2760,'夜'),(3170,'行')]:
        f=ImageFont.truetype('/System/Library/Fonts/STHeiti Medium.ttc',340)
        a=panel(520)
        p=ImageDraw.Draw(a)
        for dx,dy,fc,outline,w in [(21,22,ORANGE,INK,19),(0,0,CREAM,INK,14),(0,0,CREAM,CREAM,3)]:
            p.text((245+dx,249+dy),c,fc,f,anchor='mm',stroke_width=w,stroke_fill=outline)
        a=a.transform(a.size,Image.Transform.AFFINE,(1,.25,-64,.035,1,-31),Image.Resampling.BICUBIC)
        hero.alpha_composite(a,(x-249,0))
    for x,y in [(276,318),(1577,115),(2324,120),(3491,329),(2413,350)]:
        star(d,x,y,34,CHALK)
    tag(hero,3488,293,.71,CHALK,1)
    paste(hero,0,0)
    for i,word in enumerate(['798','JING']):
        art=panel(2048)
        aerosol(art,946,1380,[BLUE,INK,INK,ORANGE] if not i else [GOLD,INK,CREAM])
        colours=(('#ffc56d','#d24c31','#59bdbb',CHALK),('#d6d5d7','#9472bf','#e55037',CHALK))
        art.alpha_composite(lettering(word,colours[i]),(86,0))
        tag(art,1558,315,.61,CHALK,0)
        paste(art,i*2048,512)
    art=panel(2048)
    aerosol(art,1174,876,[BLUE,INK,ORANGE])
    tag(art,790,301,1.32,CHALK,1)
    art.alpha_composite(dog().resize((472,420)),(352,47))
    splat(art,1864,241,52,CREAM)
    paste(art,0,1024)
    art=panel(2048)
    tag(art,571,294,1.63,INK,1)
    tag(art,569,287,1.63,'#b5a391',1)
    splat(art,619,326,55,INK)
    splat(art,1477,189,53,INK)
    poster(art,201,147,-9,'HELIX',INK,1)
    poster(art,367,83,6,'DRFT',ORANGE,0)
    paste(art,2048,1024)
    for i in range(4):
        art=panel(1024)
        if i%2:tag(art,149,254,1.17,INK,1)
        if i==2:tag(art,336,323,.84,ORANGE,0)
        if i==1:splat(art,301,279,42,INK)
        if i!=1:
            for j in range(1 if i==3 else (4 if i==0 else 2)):
                poster(art,98+j*149,R.randint(80,145),R.randint(-9,8),
                   ['ECHO','PIT','RUSH','798'][(i+j)%4],[INK,ORANGE,BLUE,INK][(i+j)%4],i+j)
        paste(art,i*1024,1536)
    atlas.save(OUT/'T_JDWallArt.png',compress_level=2)

if __name__=='__main__':murals()
