"""Fit replacement wheel housings around an Ackermann suspension envelope (cm)."""
from math import hypot,sqrt,cos,sin,pi

# Intersect each donor face with supporting half-spaces of the swept tire.
# The 27.2 cm square-shouldered tire includes the full +/- 7.2 cm travel.
# For a unit support normal d, its component t along the axle lies in
# [0, abs(dx)*sin(max steering angle)]. The maximum support is attained
# when t = half_width / hypot(radius,half_width), clipped to this interval.
def envelope(front,radius,track,roadster=False):
    sides=36
    planes=[(0.,-1.,0.,-track+(36. if front else 15.))]
    for i in range(sides+1):
        dx,dz=cos(pi*i/sides),sin(pi*i/sides)
        t=min(abs(dx)*.70,13.6/hypot(radius,13.6)) if front else 0.
        distance=radius*sqrt(1.-t*t)+13.6*t+7.2*dz+.27
        if roadster and front:
            # The NA hub is narrower than the other cars. A circular upper
            # lip enclosing the 10.67 cm half-width prevents a flat crown.
            distance=hypot(radius,10.7)+7.2*dz+.29
        planes.append((dx,0.,dz,distance))
    return planes

def carve(vertices,indices,centre,side,radius,track,planes,outer=None):
    result=[]
    for j in range(0,len(indices),3):
        tri=indices[j:j+3]
        a,b,c=(vertices[k] for k in tri)
        if (min(a[2],b[2],c[2])>radius*2+8 or
            min(a[0],b[0],c[0])>centre+radius+4 or max(a[0],b[0],c[0])<centre-radius-4 or
            max(a[1]*side,b[1]*side,c[1]*side)<track-36):
            result.extend(tri)
            continue
        kept=[]
        split=[]
        for nx,ny,nz,h in planes[centre>0]:
            ny*=side
            h+=centre*nx+radius*nz
            da=a[0]*nx+a[1]*ny+a[2]*nz-h
            db=b[0]*nx+b[1]*ny+b[2]*nz-h
            dc=c[0]*nx+c[1]*ny+c[2]*nz-h
            if da>=0 and db>=0 and dc>=0:
                result.extend(tri)
                break
            if da>0 or db>0 or dc>0:
                split.append((nx,ny,nz,h))
        else:
            # Only append split vertices if the triangle intersects a clipping plane.
            rem=tri
            for nx,ny,nz,h in split:
                if not rem:break
                inside=[];outside=[]
                last=rem[-1]
                p=vertices[last]
                dp=p[0]*nx+p[1]*ny+p[2]*nz-h
                for k in rem:
                    q=vertices[k]
                    dq=q[0]*nx+q[1]*ny+q[2]*nz-h
                    if (dp>0)!=(dq>0):
                        t=dp/(dp-dq)
                        v=tuple(x+(y-x)*t for x,y in zip(p,q))
                        length=hypot(*v[3:])
                        v=v[:3]+(tuple(t/length for t in v[3:]) if length>1e-8 else p[3:])
                        inside.append(len(vertices));outside.append(len(vertices))
                        vertices.append(v)
                    (outside if dq>0 else inside).append(k)
                    p,dp=q,dq
                for pos in range(2,len(outside)):
                    kept.extend((outside[0],outside[pos-1],outside[pos]))
                rem=inside
            # The remaining polygon is the excised piece. Save the outer
            # crossing on each plane so the replacement liner can follow
            # each vehicle's actual fender width, including asymmetric lips.
            if outer is not None:
                for k in rem:
                    x,y,z=vertices[k][:3]
                    if side*y<track+4. or z<15.:continue
                    for i,(nx,ny,nz,h) in enumerate(planes[centre>0][1:]):
                        if abs((x-centre)*nx+(z-radius)*nz-h)<1e-4:
                            outer[i]=max(outer[i],side*y)
            result.extend(kept)
    # Remove any superseded vertices so validation sees only the final surfaces.
    table=dict.fromkeys(result)
    original=vertices[:]
    vertices.clear()
    for key in table:
        table[key]=len(vertices)
        vertices.append(original[key])
    indices[:]=[table[k] for k in result]

def fit_wells(body,index,base,radius):
    track=[160,149,144.8,146,152,152.1,142.5,148.6,161.9,159,167.2,148][index]*.5
    planes=[envelope(front,radius,track,index==6) for front in (False,True)]
    fitted=index in range(1,12)
    contours={(front,side):([track+5.]*(len(planes[front])-1) if fitted else None)
              for front in (False,True) for side in (-1.,1.)}
    # Preserve the source curvature and the corresponding shading normals.
    # Clip only triangles intersecting the swept volume. Pushing vertices of
    # sparse fenders radially also displaced doors, vents and hood corners.
    for part in body.parts.values():
        for vertices,indices in part.values():
            # Long floor triangles can intersect both wheels.
            for centre in (.5*base,-.5*base):
                for side in (-1.,1.):
                    carve(vertices,indices,centre,side,radius,track,planes,contours[centre>0,side])
    # Add a dark backing panel behind each wheel. The front pair is further
    # inboard to accommodate the swept inside shoulder at full steering lock.
    for front in (True,False):
        axle=base*(.5 if front else -.5)
        for side in (-1,1):
            y=side*(track-(36.6 if front else 15.6))
            outside=side*(track+5.)
            width=hypot(radius,13.6) + .65 if front else radius+.65
            arc=[(width,17)]
            for i in range(41):
                theta=i*pi/40
                arc.append((cos(theta)*width,radius+7.6+sin(theta)*width))
            arc.append((-width,17))
            depths=[outside]*len(arc)
            backing=arc
            if fitted:
                # Adjacent support planes intersect along the real cut.
                # A generic semicircle would miss the crown on steered
                # axles by several cm. Recess the lip slightly under paint.
                crown=planes[front][1:]
                profile=contours[front,side]
                arc=[];depths=[]
                for i,((x,_,z,d),(X,_,Z,D)) in enumerate(zip(crown,crown[1:])):
                    det=x*Z-X*z
                    dx=(d*Z-D*z)/det
                    dz=(D*x-d*X)/det
                    arc.append((dx,radius+dz))
                    depths.append(side*(min(profile[i],profile[i+1])-.32))
                arc=[(arc[0][0],15.)]+arc+[(arc[-1][0],15.)]
                depths=[side*(profile[0]-.32)]+depths+[side*(profile[-1]-.32)]
                # Hide the underbody even when the source arch sits higher
                # than the tire's travel. This panel stays inboard of lock.
                backing=[(x*1.04,z) for x,z in arc]
            pts=[(axle,y,radius)]+[(axle+dx,y,z) for dx,z in backing]
            end=len(pts)-1
            body.add('Arch_Liners',2,pts,[(0,side,0)]*len(pts),
                     [(0,i,i+1) for i in range(1,end)]+[(0,end,1)])
            points=[];normals=[];faces=[]
            for (dx,z),outside in zip(arc,depths):
                first=len(points)
                points.extend([(axle+dx,y,z),(axle+dx,outside,z)])
                normals.extend([(-dx,0,-max(0,z-radius-7.6))]*2)
                if first:faces.extend([(first-2,first-1,first),(first-1,first,first+1)])
            body.add('Arch_Liners',2,points,normals,faces)

def blend_body_normals(body):
    """Smooth split paint normals between nearby facets but retain hard panel edges."""
    for part in body.parts.values():
        if 0 not in part: continue
        vertices,_=part[0]
        groups={}
        for i,v in enumerate(vertices):
            groups.setdefault(tuple(round(x,3) for x in v[:3]),[]).append(i)
        for group in groups.values():
            if len(group)<2:continue
            neighbors=[vertices[j][3:] for j in group]
            for i,(nx,ny,nz) in zip(group,neighbors):
                a=b=c=0.
                for x,y,z in neighbors:
                    if nx*x+ny*y+nz*z>.86:
                        a+=x;b+=y;c+=z
                norm=hypot(a,b,c)
                if norm>0:vertices[i]=vertices[i][:3]+(a/norm,b/norm,c/norm)
