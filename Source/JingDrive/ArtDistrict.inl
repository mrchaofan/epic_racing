// Included inside jd_city::Builder. Distances are world metres.
// The outer skin, collision wall and planters stop at the same two ramps.
static constexpr jd::Node eastWallSpans[]={
    {-1130.,jd::bridgeExit.y-jd::bridgeWallHalfGap},
    {jd::bridgeExit.y+jd::bridgeWallHalfGap,jd::bridgeEntrance.y-jd::bridgeWallHalfGap},
    {jd::bridgeEntrance.y+jd::bridgeWallHalfGap,-705.}
};
void artBoundary()
{
    // The original east wall now wraps around the factory with three gaps.
    auto wall=[&](double x,double y,double width,double depth){
        box(Solid,Brick,x,y,1.2,width,depth,2.4);
        box(Main,Roof,x,y,2.45,width+.25,depth+.25,.23);
    };
    for(jd::Node limits: {jd::Node{-1421.,-1109.},jd::Node{-1091.,-916.},
                          jd::Node{-894.,-749.},jd::Node{-731.,329.}}){
        wall(709.,(limits.x+limits.y)*.5,1.,limits.y-limits.x);
        for(double y=limits.x+12.;y<limits.y-8.;y+=27.)
            tree(713.,y,1.1);
    }
    wall(869.5,-1130.,321.,1.);
    wall(869.5,-705.,321.,1.);
    for(const auto span:eastWallSpans)
        wall(jd::bridgeWallX,(span.x+span.y)*.5,1.,span.y-span.x);
    for(double x=722.;x<1029.;x+=18.){
        tree(x,-1127.,1.4);tree(x,-709.,1.25);
    }
    for(double y=-1120.;y< -710.;y+=15.)
        if(jd::bridgeClearance({1027.,y})>4.)tree(1027.,y,1.38);
}
void artDistrict(AActor* owner)
{
    for(int i=0;i<3;++i)for(int j=0;j<4;++j){
        const auto paving=jd::artPavement(i,j);
        const FVector centre(paving.x,paving.y,paving.top);
        box(Main,Walk,paving.x,paving.y,.06,paving.width,paving.depth,.124);
        fronts[Paving].face(centre,FVector(paving.width,0.,0.),FVector(0.,paving.depth,0.),
                            paving.width/3.9,paving.depth/3.9);
    }
    constexpr uint32 Iron=0x303433,Oxide=0xa7442d,Rust=0x774a39,Ochre=0xcb8b34;
    const FVector east(1.,0.,0.),south(0.,1.,0.),up(0.,0.,1.);
    Elevation brick,steel,print,rings[2];
    auto rod=[&](Type layer,uint32 tint,FVector a,FVector b,double diameter){
        const auto angle=(b-a).Rotation();
        const FVector c=(a+b)*.5;
        mesh(Tube,layer,tint,c.X,c.Y,c.Z,diameter,diameter,(b-a).Size(),angle.Yaw,angle.Pitch-90.);
    };
    auto girder=[&](Type layer,uint32 tint,FVector a,FVector b,double w,double h){
        const auto angle=(b-a).Rotation();
        const FVector c=(a+b)*.5;
        box(layer,tint,c.X,c.Y,c.Z,(b-a).Size(),w,h,angle.Yaw,angle.Pitch);
    };
    auto clad=[&](FVector c,FVector tangent,double w,double h){
        brick.face(c,tangent*w,-up*h,w/2.62,h/2.22,0.,-.5*h/2.22);
    };
    // Each piece of print has an inset UV margin to protect the nearest
    // reduced mip levels. Tangents point right when viewed from outside.
    auto poster=[&](int index,FVector c,FVector tangent,double w,double h){
        double pw=index>=11?512.:1024.,ph=index<8?256.:512.;
        double px=index>=11?1024.+512.*(index-11):1024.*(index%2);
        double py=index<8?256.*(index/2):index<10?1024.:1536.;
        print.face(c,tangent*w,-up*h,(pw-11)/2048.,(ph-11)/2048.,(px+5.5)/2048.,(py+5.5)/2048.);
    };
    auto signboard=[&](int index,FVector c,FVector tangent,double w,double h){
        const FVector outside=tangent^(-up);
        box(Main,Iron,c.X,c.Y,c.Z,w+.13,.178,h+.13,tangent.Rotation().Yaw);
        poster(index,c+outside*.094,tangent,w,h);
    };
    auto toe=[&](FVector a,FVector b,FVector c,double sign){
        const int n=brick.vertices.Num();
        const FVector dir=south*sign;
        for(const FVector& p:{a,b,c}){
            brick.vertices.Add(p*100.);
            brick.normals.Add(dir);brick.tangents.Emplace(east,false);
            brick.uv.Emplace((p.X-a.X)/2.62,(a.Z-p.Z)/2.22);
        }
        if((((b-a)^(c-a))|dir)>0.)brick.tris.Append({n,n+2,n+1});
        else brick.tris.Append({n,n+1,n+2});
    };
    // Folded steel roof, north-light clerestory and solid brick gable ends.
    auto shedRoof=[&](double x,double y,double width,double depth,double z,int count){
        const double step=width/count;
        for(int i=0;i<count;++i){
            const double x0=x-width*.5+i*step;
            const double peak=std::min(4.75,.44*step);
            const FVector a(x0,y,z), b(x0+step*.81,y,z+peak), c(x0+step,y,z);
            steel.face((a+b)*.5,b-a,south*(depth+.24),step/3.,depth/3.);
            const int row=i%8;
            fronts[Reflect].face((b+c)*.5,c-b,south*depth,1.,.118,0.,row*.125+.003);
            girder(Main,Metal,b-south*(depth*.5+.19),b+south*(depth*.5+.19),.19,.16);
            for(double edge:{-1.,1.}){
                const FVector offset=south*edge*(depth*.5+.027);
                toe(a+offset,b+offset,c+offset,edge);
                girder(Main,Iron,a+offset,b+offset,.18,.19);
                girder(Main,Iron,b+offset,c+offset,.18,.19);
            }
            for(double t=-depth*.5;t<=depth*.5;t+=2.85)
                girder(Detail,Iron,b+south*t,c+south*t,.076,.083);
            for(int k=1;k<3;++k){
                FVector p=b+(c-b)*(k/3.);
                girder(Main,Iron,p-south*depth*.5,p+south*depth*.5,.075,.085);
            }
        }
    };
    auto hall=[&](double x,double y,double width,double depth,double ht,int bays,int sign,int mural){
        box(Solid,Brick,x,y,ht*.5,width,depth,ht);
        box(Main,Roof,x,y,ht,width+.37,depth+.37,.29);
        box(Main,Stone,x,y,.485,width+.22,depth+.22,.72);
        if(bays)shedRoof(x,y,width,depth,ht+.125,bays);
        else {
            steel.face({x,y,ht+.16},east*width,south*depth,width/3.,depth/3.);
            for(double k:{-.21,.19}){
                box(Main,Iron,x+width*k,y,ht+.88,4.2,3.1,1.55);
                for(int i=0;i<4;++i)box(Detail,Metal,x+width*k,y+.71*i-1.065,ht+1.67,4.48,.061,.08);
            }
            // Roof monitors retain their steel rebates and separate rain caps
            // from the elevated park view.
            for(double k:{-.28,0.,.28}){
                const double px=x+width*k,py=y-depth*(sign%2 ? .23:-.22);
                const double monitor=std::min(6.3,width*.18);
                box(Main,Iron,px,py,ht+.31,monitor,2.88,.36);
                steel.face({px,py,ht+.516},east*(monitor+.12),south*2.84,monitor/2.,1.4);
                fronts[Reflect].face({px,py,ht+.523},east*(monitor*.82),south*1.87,.56,.117,.17,.129);
                for(int i=-1;i<=1;++i)
                    box(Detail,Metal,px+i*monitor*.21,py,ht+.571,.062,2.18,.121);
            }
        }
        for(FVector tangent:{east,-east,south,-south}){
            const bool wide=std::abs(tangent.X)>.5;
            const double length=wide?width:depth;
            const FVector normal=tangent^(-up);
            const FVector centre=FVector(x,y,0.)+normal*((wide?depth:width)*.5+.025);
            auto at=[&](double u,double d,double z){return centre+tangent*u+normal*d+up*z;};
            auto trimBar=[&](Type t,uint32 tint,double u,double d,double z,double w,double thick,double h){
                const FVector pos=at(u,d,z);
                box(t,tint,pos.X,pos.Y,pos.Z,w,thick,h,tangent.Rotation().Yaw);
            };
            clad(at(0,0,.5*ht),tangent,length,ht);
            const int n=std::max(3,int(length/5.7));
            const double span=length/n;
            const int door=n/2;
            const bool north=normal.Y<-.5;
            const bool front=normal.Y>.5;
            const bool posterWall=mural>=0 && (normal.X<-.5 || (front && n>=8));
            const int painted=posterWall ? std::min(door-1,3):0;
            for(int k=0;k<=n;++k){
                const double u=-length*.5+span*k;
                trimBar(Main,Rust,u,.067,ht*.5,.416,.288,ht);
                clad(at(u,.216,ht*.5),tangent,.411,ht);
                trimBar(Main,Metal,u,.102,ht-.32,.55,.474,.26);
                if(k==n)continue;
                const double mid=u+span*.5;
                if(k<painted)continue;
                if(k==door && !north){
                    double doorH=std::min(5.4,ht-.64);
                    trimBar(Main,Iron,mid,.046,.5*doorH,span-.68,.15,doorH);
                    if(wide){
                        fronts[Shopfront].face(at(mid,.137,doorH*.48),tangent*(span-1.),-up*(doorH-.47),
                                               .34,.118,.29,.003+.125*(sign%8));
                        trimBar(Detail,Metal,mid,.17,doorH*.48,.082,.134,doorH-.34);
                        for(double d:{-.18,.18})trimBar(Detail,Metal,mid+d,.24,1.36,.045,.08,1.09);
                    }else steel.face(at(mid,.14,doorH*.48),tangent*(span-1.),-up*(doorH-.47),1.4,1.5);
                    trimBar(Main,Iron,mid,.91,doorH+.12,span+.23,2.17,.21);
                    trimBar(Detail,Warm,mid,1.61,doorH-.012,span*.68,.12,.048);
                    lighting.add(at(mid,1.62,doorH-.31),front?0xffc780:0xffdeb0,63.f,9.65f,.87f);
                    if(front)signboard(sign,at(mid,.195,std::min(ht-1.15,doorH+1.52)),tangent,6.98,1.73);
                    else if(std::abs(normal.X)>.5)poster(12,at(mid,.152,doorH*.53),tangent,1.31,1.31);
                    continue;
                }
                const double top=ht-1.14,sill=front?1.29:2.05;
                const double windowH=top-sill,windowW=span-1.21,midZ=(top+sill)*.5;
                trimBar(Main,Iron,mid,.043,midZ,windowW+.28,.196,windowH+.27);
                fronts[Reflect].face(at(mid,.158,midZ),tangent*windowW,-up*windowH,.27,.118,
                                     .22*(k%3),.125*((sign+k)%8)+.003);
                trimBar(Main,Stone,mid,.17,sill-.129,windowW+.46,.47,.185);
                for(int l=1;l<5;++l)
                    trimBar(Detail,Iron,mid+windowW*(l*.2-.5),.206,midZ,l==2?.089:.054,.102,windowH);
                const int rows=std::max(3,int(windowH/1.05));
                for(int l=1;l<rows;++l)
                    trimBar(Detail,Iron,mid,.192,sill+l*windowH/rows,windowW,.082,.064);
            }
            if(painted>0){
                const double w=painted*span-.82;
                const double h=std::min(ht-1.88,w*.5);
                signboard(mural,at((painted*span-length)*.5,.354,ht*.52),tangent,w,h);
            }
            for(int dir:{-1,1}){
                const double pos=dir*(length*.5-.56);
                rod(Main,Metal,at(pos,.33,.24),at(pos,.33,ht),.176);
                for(double z=1.18;z<ht;z+=3.14)trimBar(Detail,Iron,pos,.26,z,.226,.285,.096);
            }
        }
    };
    // The open rail yard and the cafe yard are independent of these halls.
    hall(795.,-957.,59.,75.,10.5,5,1,8);
    hall(793.,-1055.,54.,57.,8.69,0,3,-1);
    hall(885.,-1054.,67.,63.,12.2,6,7,9);
    hall(884.,-977.,72.,37.,9.62,4,6,-1);
    hall(902.,-934.,35.,35.,7.93,0,5,-1);
    hall(790.,-849.,48.,29.,8.6,0,6,10);
    hall(788.,-788.,44.,54.,10.,4,3,9);
    hall(881.,-781.,62.,55.,8.53,0,5,-1);
    hall(967.,-1052.,44.,62.,10.4,4,3,-1);
    hall(966.,-963.,43.,68.,8.72,0,5,10);
    hall(964.,-864.,40.,54.,11.7,3,1,9);
    hall(965.,-782.,44.,57.,8.41,0,6,-1);
    hall(732.,-1018.,23.,96.,10.4,0,7,10);
    hall(731.,-816.,23.,105.,8.42,0,5,-1);

    // The public gallery faces the tracks. Offset white volumes, deep reveal,
    // recessed glazing, a weathering-steel entrance frame and a kinetic piece.
    box(Solid,Stone,883.,-858.,4.6,70.,41.,9.2);
    box(Main,White,892.,-859.,10.93,55.,41.7,3.86);
    for(int edge:{-1,1}){
        fronts[Ceramic].face({883.,-858.+edge*20.527,4.64},east*(70.*edge),-up*9.1,13.,1.8);
        fronts[Ceramic].face({883.+edge*35.027,-858.,4.64},south*(-41.*edge),-up*9.1,7.8,1.8);
    }
    // Stepped gallery roof with a service deck and three raised lanterns.
    steel.face({892.,-859.,12.877},east*55.,south*41.7,18.4,13.9);
    steel.face({856.21,-858.,9.217},east*16.43,south*40.96,5.5,13.7);
    for(double side:{-1.,1.}){
        box(Main,Metal,892.,-859.+side*20.82,13.075,55.4,.27,.48);
        box(Main,Metal,892.+side*27.43,-859.,13.075,.24,41.5,.48);
        fronts[Concrete].face({892.,-859.+side*20.871,10.93},east*(55.*side),-up*3.86,12.,.84);
        fronts[Concrete].face({892.+side*27.518,-859.,10.93},south*(-41.7*side),-up*3.86,9.,.84);
        for(int k=-2;k<=2;k++){
            double py=-858.+k*7.4;
            box(Main,Iron,883.+side*35.1,py,4.89,.34,6.47,6.97);
            fronts[Reflect].face({883.+side*35.29,py,4.89},south*(-6.2*side),-up*6.71,.29,.115,.19,.253);
            for(int q=-2;q<=2;++q)
                box(Main,Metal,883.+side*35.4,py+q*1.285,4.89,.52,.105,7.2);
        }
        for(double u=867.;u<919.;u+=2.52)
            box(Main,Iron,u,-859.+side*20.98,10.93,.082,.23,3.79);
    }
    for(double px:{875.,890.,905.}){
        box(Main,Iron,px,-858.,13.34,7.33,30.,.94);
        fronts[Reflect].face({px,-858.,13.832},east*6.96,south*29.64,.79,.122,.039,.501);
        for(double t=-14.;t<=14.;t+=1.75)
            box(Main,Metal,px,-858.+t,13.87,7.25,.14,.162);
        box(Main,Metal,px,-858.,13.87,.138,29.9,.22);
    }
    for(double py:{-845.,-853.,-861.}){
        box(Main,Iron,855.,py,9.9,5.6,4.14,1.34);
        for(double dx:{-1.42,1.42}){
            mesh(Tube,Main,Metal,855.+dx,py,10.64,2.52,2.52,.21);
            mesh(Tube,Main,Iron,855.+dx,py,10.77,2.34,2.34,.13);
        }
    }
    signboard(4,{847.42,-859.,6.8},south,12.6,3.15);
    for(int k=0;k<6;++k){
        const double x=852.+k*5.4;
        fronts[Shopfront].face({x,-878.58,3.7},-east*5.35,-up*6.9,.28,.118,.30,.125*(k%5)+.003);
        box(Main,Iron,x+2.69,-878.72,3.7,.18,.51,7.24);
    }
    for(double x:{848.,883.})box(Main,Rust,x,-880.5,4.01,.47,5.31,8.02);
    box(Main,Rust,865.5,-880.5,8.1,35.46,5.31,.66);
    signboard(4,{865.5,-883.21,7.92},-east,9.2,2.29);
    for(double x:{855.,865.5,876.}){
        box(Detail,IceLED,x,-882.79,7.722,7.23,.16,.112);
        lighting.add({x,-882.05,7.39},0xd8efff,159.f,14.3f);
    }
    poster(10,{901.,-878.59,4.83},-east,15.9,7.95);
    for(int j=0;j<2;++j){
        const FVector hub(889.+j*6.2,-890.,3.94);
        mesh(Tube,Solid,Iron,hub.X,hub.Y,.41,3.2,3.2,.71);
        const FVector axis=FVector(1.,j?.53:-.43,0.).GetSafeNormal();
        const FVector crossAxis=up^axis;
        auto& ring=rings[j];
        constexpr int segments=56,profile=12;
        for(int i=0;i<=segments;++i){
            const double angle=2.*UE_DOUBLE_PI*i/segments;
            const FVector radial=axis*std::cos(angle)+up*std::sin(angle);
            const FVector tangent=-axis*std::sin(angle)+up*std::cos(angle);
            for(int k=0;k<=profile;++k){
                const double section=2.*UE_DOUBLE_PI*k/profile;
                const double a=std::cos(section),b=std::sin(section);
                const int n=ring.vertices.Num();
                ring.vertices.Add((hub+radial*(3.22+.34*a)+crossAxis*(.52*b))*100.);
                ring.normals.Add((radial*(a/.34)+crossAxis*(b/.52)).GetSafeNormal());
                ring.tangents.Emplace(tangent,false);
                ring.uv.Emplace(double(i)/segments,double(k)/profile);
                if(i && k){
                    constexpr int row=profile+1;
                    ring.tris.Append({n-row-1,n-1,n-row,n-row,n-1,n});
                }
            }
        }
    }

    // Tapering brick chimneys with metal inspection platforms and service ladders.
    auto chimney=[&](double x,double y,double h,double radius){
        const FVector base(x,y,0.);
        for(double sign:{-1.,1.}){
            mesh(Tube,Main,Iron,x+sign*radius*.548,y,h+.61,.145,.145,.54);
            mesh(Ball,Main,SignalRed,x+sign*radius*.548,y,h+.94,.278,.278,.282);
        }
        mesh(Tube,Solid,Rust,x,y,h*.5,1.05*radius,1.05*radius,h);
        auto stack=[&](int i,double v){
            double angle=UE_DOUBLE_PI*i/20.;
            return base+FVector(std::cos(angle),std::sin(angle),0.)*(radius*(1.-.39*v))+up*h*v;
        };
        for(int i=0;i<40;++i)for(int t=0;t<2;++t){
            const FVector p=stack(i,t);
            const FVector n=FVector(p.X-x,p.Y-y,.39*radius*radius/h).GetSafeNormal();
            const int k=brick.vertices.Num();
            brick.vertices.Add(p*100.);brick.normals.Add(n);
            brick.tangents.Emplace((up^n).GetSafeNormal(),false);
            brick.uv.Emplace(i/40.*std::round(radius*2.1),-t*h/2.22);
            if(i && t)brick.tris.Append({k-3,k-1,k,k-3,k,k-2});
        }
        // Last sector, wrapping the UVs rather than interpolating through zero.
        for(int t=0;t<2;++t){
            FVector p=stack(40,t);
            const int k=brick.vertices.Num();
            brick.vertices.Add(p*100.);brick.normals.Add(east);
            brick.tangents.Emplace(south,false);
            brick.uv.Emplace(std::round(radius*2.1),-t*h/2.22);
            if(t)brick.tris.Append({k-3,k-1,k,k-3,k,k-2});
        }
        for(double v:{.06,.29,.51,.72,.92,.97,.999}){
            const double d=radius*(1.-.39*v)*2.05;
            mesh(Tube,Main,v>.9?Stone:Iron,x,y,v*h,d,d,v>.9?.89:.18);
        }
        for(double v:{.48,.88}){
            const double d=radius*(1.-.39*v)*2.05+1.28;
            mesh(Tube,Main,Iron,x,y,v*h,d,d,.235);
            for(int k=0;k<18;++k){
                const double t=UE_DOUBLE_PI*k/9.;
                auto pt=[&](double a){return base+FVector(std::cos(a),std::sin(a),0.)*(d*.49)+up*(v*h+1.18);};
                rod(Detail,Metal,pt(t),pt(t)-up*1.18,.063);
                rod(Detail,Metal,pt(t),pt(t+UE_DOUBLE_PI/9.),.061);
            }
        }
        for(double dx:{-.29,.29})
            girder(Main,Iron,stack(10,0)+east*dx+south*.29,stack(10,.99)+east*dx+south*.29,.055,.062);
        for(double z=1.;z<h;z+=.511){
            FVector p=stack(10,z/h)+south*.29;
            girder(Detail,Metal,p-east*.29,p+east*.29,.033,.044);
        }
    };
    chimney(732.,-943.,46.,3.7);
    chimney(745.,-944.,33.,2.78);
    chimney(870.,-1016.,57.,3.21);
    chimney(887.,-1016.,48.,3.21);
    chimney(908.,-1016.,41.,3.21);

    // A pipe gantry is open below its crossarms. Keep the supports off every
    // drivable centreline, including turns and the three western entrances.
    auto pipes=[&](FVector a,FVector b,double h){
        const FVector axis=(b-a).GetSafeNormal(),lateral=up^axis;
        const double len=(b-a).Size();
        for(int k=-1;k<=1;++k){
            FVector delta=up*(h+.31)+lateral*(.71*k);
            rod(Main,k==0?Rust:Metal,a+delta,b+delta,k==0?.74:.52);
            for(double m=.59;m<len-.14;m+=4.03){
                const FVector p=a+delta+axis*m;
                rod(Detail,Iron,p-axis*.06,p+axis*.06,k==0?.806:.578);
            }
        }
        for(double m=.7;m<len;m+=11.4){
            const FVector p=a+axis*m;
            bool clear=true;
            for(double x:jd::artX)if(std::abs(x-p.X)<7.3)clear=false;
            for(double y:jd::artY)if(std::abs(y-p.Y)<7.3)clear=false;
            if(!clear)continue;
            box(Solid,Stone,p.X,p.Y,.51,1.08,1.08,1.06);
            girder(Main,Iron,p,p+up*h,.47,.48);
            girder(Main,Iron,p+up*h-lateral*1.4,p+up*h+lateral*1.4,.39,.19);
            for(double sign:{-1.,1.})
                girder(Main,Oxide,p+up*(h-1.49),p+up*h+lateral*sign*1.23,.146,.151);
        }
    };
    pipes({713.,-915.,0.},{827.7,-915.,0.},6.45);
    pipes({827.7,-1084.,0.},{827.7,-753.,0.},6.45);
    pipes({719.,-1091.,0.},{996.,-1091.,0.},7.23);
    pipes({939.7,-1079.,0.},{939.7,-754.,0.},6.45);
    for(int j=0;j<3;++j){
        const double y=jd::artY[j*2];
        const double gap=j==1?8.55:7.72;
        for(double side:{-1.,1.}){
            double py=y+side*gap;
            box(Solid,Rust,711.,py,3.56,2.63,1.71,7.12);
            clad({709.658,py,3.56},south,1.72,7.12);
            clad({712.341,py,3.56},-south,1.72,7.12);
            for(double dir:{-1.,1.})clad({711.,py+.876*dir,3.56},east*dir,2.66,7.12);
            box(Main,Iron,711.,py,.31,2.81,1.89,.62);
            box(Main,Metal,711.,py,6.71,2.78,1.905,.219);
            box(Main,Iron,711.,py,7.29,2.94,1.91,.42);
            for(int k=0;k<3;++k)box(Detail,Ochre,709.631,py,1.19+k*.45,.061,1.76,.137);
        }
        girder(Main,Iron,{711.,y-gap,6.5},{711.,y+gap,6.5},1.41,1.22);
        signboard(j==1?0:j==0?7:2,{710.15,y,6.53},south,9.4,2.35);
        signboard(0,{711.85,y,6.53},-south,9.4,2.35);
        for(double side:{-1.,1.}){
            const double py=y+side*gap;
            box(Main,Metal,710.32,y+side*6.13,6.99,1.27,2.83,.143);
            for(int k=0;k<2;++k)
                girder(Main,Iron,{710.49,py-side*.76,4.42+k*.38},{710.49,py-side*2.325,6.21+k*.38},.173,.16);
            for(double a:{1.15,1.49,3.26,4.89,5.79})
                rod(Detail,Metal,{709.653,py+.58,a},{709.501,py+.58,a},.102);
        }
        for(double t:{-5.,0.,5.})box(Detail,Warm,711.,y+t,5.856,.49,1.55,.089);
        lighting.add({711.,y,5.62},0xffc47b,151.f,12.5f);
    }
    // Stationary steam locomotive on the original goods siding.
    const double trainY=-887.4;
    box(Solid,Stone,794.,trainY,.378,53.,4.92,.585);
    for(double side:{-1.,1.})
        box(Main,Iron,794.,trainY+side*.756,.878,52.,.134,.241);
    for(double x=768.;x<821.;x+=.65)
        box(Detail,Wood,x,trainY,.716,.244,2.48,.132);
    auto loco=[&](Type layer,uint32 tint,double x,double z,double w,double d,double ht){
        box(layer,tint,x,trainY,z,w,d,ht);
    };
    loco(Main,Iron,810.,2.593,18.2,3.,.39);
    loco(Main,Oxide,810.,2.42,18.43,3.12,.173);
    rod(Main,Iron,{804.,trainY,3.84},{818.,trainY,3.84},2.33);
    for(double x:{805.,808.,811.,814.,817.})
        rod(Detail,Metal,{x-.081,trainY,3.84},{x+.081,trainY,3.84},2.41);
    for(double x:{807.,811.,816.}){
        mesh(Tube,Main,Iron,x,trainY,5.11,.86,.86,x==816.?1.43:.817);
        mesh(Tube,Detail,Metal,x,trainY,x==816.?5.78:5.55,1.,1.,.163);
    }
    rod(Main,Iron,{817.95,trainY,3.84},{818.48,trainY,3.84},1.98);
    rod(Detail,Warm,{818.12,trainY,4.814},{818.62,trainY,4.814},.38);

    loco(Main,Iron,802.7,4.07,3.7,3.31,2.99);
    loco(Main,Roof,802.7,5.64,4.28,3.77,.23);
    loco(Main,Iron,796.,3.06,8.83,3.13,2.83);
    loco(Main,Wood,781.,3.4,19.07,3.09,3.63);
    loco(Main,Roof,781.,5.26,19.34,3.41,.24);
    loco(Main,Iron,781.,1.617,19.4,2.86,.436);
    for(double side:{-1.,1.}){
        const double py=trainY+side*1.68;
        const FVector tangent=east*side;
        for(double x=772.9;x<790.;x+=1.855){
            box(Main,Iron,x,py-side*.085,3.814,1.53,.13,1.49);
            fronts[Shopfront].face({x,py,3.817},tangent*1.37,-up*1.34,.18,.114,.037,.129);
        }
        fronts[Reflect].face({802.78,py,4.372},tangent*2.81,-up*1.52,.294,.115,.035,.384);
        box(Detail,Metal,802.7,py,4.372,.071,.059,1.54);
        poster(11,{796.,py-side*.09,3.17},tangent,1.8,1.8);
        for(double x:{773.2,775.25,786.69,788.74,793.6,798.4,803.6,805.87,808.14,810.41,812.68,815.7,817.5}){
            const bool driver=x>803 && x<814;
            const double radius=driver?1.044:.613;
            const FVector q(x,trainY,1.+radius);
            rod(Main,Iron,q+south*side*.688,q+south*side*1.179,radius*2.);
            rod(Detail,driver?Oxide:Metal,q+south*side*1.167,q+south*side*1.21,radius*1.714);
            if(driver)for(int j=0;j<8;++j){
                const FVector c=q+south*side*1.25;
                double angle=UE_DOUBLE_PI*j*.25;
                rod(Detail,Iron,c,c+east*std::cos(angle)*.922+up*std::sin(angle)*.922,.11);
            }
        }
        girder(Main,Metal,{803.8,py,1.821},{813.1,py,1.821},.093,.174);
        girder(Main,Iron,{812.72,py,1.821},{815.84,py,2.35},.111,.159);
        rod(Detail,Metal,{804.,py,4.026},{817.,py,4.026},.089);
    }
    // Front smokebox door, latch, retaining dogs, steam lines and buffers.
    const FVector doorHub(818.554,trainY,3.84);
    for(int i=0;i<20;++i){
        const double angle=UE_DOUBLE_PI*i/10.;
        const FVector p=doorHub+(south*std::cos(angle)+up*std::sin(angle))*.894;
        rod(Detail,Metal,p-east*.141,p,.081);
        if(i%4==0)rod(Detail,Iron,p-east*.02,doorHub+(p-doorHub)*.78,.096);
    }
    rod(Main,Iron,doorHub-east*.12,doorHub,.92);
    poster(11,doorHub+east*.022,-south,.63,.63);
    for(double side:{-1.,1.}){
        const double py=trainY+side*1.33;
        // Service platform rail, brass valves and running boards.
        for(double px=805.;px<818.;px+=2.11)rod(Detail,Metal,{px,py,2.77},{px,py,3.81},.056);
        rod(Main,Metal,{804.9,py,3.81},{818.26,py,3.81},.056);
        for(double z:{3.03,3.22,3.376}){
            rod(Detail,Rust,{805.,py,z},{814.3,py,z},.077);
            rod(Detail,Ochre,{814.3,py,z},{815.6,py,z+.364},.082);
            rod(Detail,Rust,{815.6,py,z+.364},{817.16,py,z+.364},.084);
        }
        for(double px:{806.,811.4,814.27}){
            rod(Detail,Ochre,{px,py,2.89},{px,py,3.63},.167);
            rod(Detail,Metal,{px,py,3.55},{px,py+side*.213,3.55},.196);
        }
        for(double px:{803.6,805.87,808.14,810.41,812.68}){
            rod(Detail,Metal,{px,py,2.04},{px,py+side*.43,2.04},.38);
            rod(Detail,Iron,{px,py+side*.414,2.04},{px,py+side*.454,2.04},.184);
            rod(Detail,Metal,{px,py+side*.42,2.04},{px+.21,py+side*.42,1.82},.122);
        }
        for(double px:{791.,800.66}){
            for(int k=0;k<5;++k)box(Detail,Metal,px,py,1.35+.293*k,.94,.14,.076);
            for(int dir:{-1,1})
                rod(Main,Metal,{px+.439*dir,py,1.13},{px+.439*dir,py,3.75},.061);
        }
        for(double px:{790.98,800.72,819.38}){
            rod(Main,Iron,{px-.48,py,2.14},{px+.47,py,2.14},.246);
            rod(Main,Metal,{px+.44,py,2.14},{px+.55,py,2.14},.435);
        }
        for(int k=0;k<7;++k)
            girder(Main,Iron,{819.1,trainY+side*(.19+.212*k),2.3},
                              {819.76,trainY+side*(.12+.205*k),1.32},.098,.137);
        for(int k=0;k<10;++k)
            box(Detail,Iron,772.5+k*1.81,trainY+side*1.574,2.74,.076,.122,1.21);
        for(double z:{2.2,3.97})box(Main,Metal,796.,trainY+side*1.59,z,8.74,.079,.093);
        for(double px=792.;px<800.;px+=1.31)
            box(Main,Iron,px,trainY+side*1.627,3.05,.121,.089,2.73);
    }
    for(double px:{791.,800.7,819.41}){
        loco(Main,Iron,px,2.06,1.93,.58,.34);
        loco(Detail,Metal,px+.47,2.275,.17,.41,.15);
    }
    for(int i=0;i<3;++i)
        mesh(Tube,Main,Iron,816.,trainY,5.87+.157*i,.96+.22*i,.96+.22*i,.182);
    mesh(Tube,Main,Metal,816.,trainY,6.21,1.53,1.53,.081);
    mesh(Tube,Main,Iron,816.,trainY,6.25,1.37,1.37,.079);
    for(double px:{805.41,809.12,812.9}){
        mesh(Tube,Detail,Ochre,px,trainY,5.03,.235,.235,.612);
        mesh(Tube,Detail,Metal,px,trainY,5.36,.322,.322,.079);
    }
    for(double x:{777.,786.}){
        box(Solid,Iron,x,-893.,1.62,.186,.19,3.26);
        box(Detail,Oxide,x,-893.,2.37,.21,.216,.16);
    }
    signboard(2,{781.5,-893.1,3.41},-east,9.55,2.38);

    // Street furniture and edge trees, leaving the cafe terrace unobstructed.
    for(double x:{722.,742.,764.,805.,821.,882.,918.,949.,983.}){
        for(double y:{-912.7,-897.58,-813.8,-751.3}){
            if(y== -897.58 && x>800. && x<835.)continue;
            if(y== -813.8 && x>=764.)continue;
            tree(x,y,.802+randRange(0.,.33));
        }
    }
    for(double x:{765.,817.,881.,920.,950.,991.}){
        for(double y:{-913.3,-896.59}){
            if(y== -896.59 && x==817.)continue;
            {
                const auto post=fixture({x,y,.097},5.62,34.);
                rod(PropMain,Iron,{x,y,.11},{x,y,5.62},.133);
                mesh(Tube,PropDetail,Iron,x,y,.445,.303,.303,.697);
                mesh(Tube,Main,Iron,x,y,5.63,.732,.732,.18);
                mesh(Tube,Detail,Warm,x,y,5.423,.49,.49,.291);
                lighting.add({x,y,5.17},0xffd09b,112.f,13.1f);
                fixtureLight();
            }
            box(Main,Iron,x+3.,y,.452,2.73,.704,.289);
            for(int k=-2;k<=2;++k)box(Detail,Wood,x+3.,y+.128*k,.635,2.73,.116,.086);
        }
    }
    // Planted yards along the boundary and in the service courts.
    auto gardenBed=[&](double x,double y,double w,double d){
        box(SolidMain,Brick,x,y,.223,w,d,.326);
        box(Main,Foliage[2],x,y,.395,w-.26,d-.26,.108);
        for(double t=4.;t<std::max(w,d);t+=11.6)
            tree(x+(w>d?t-.5*w:0.),y+(d>w?t-.5*d:0.),.98+randRange(0.,.31));
    };
    gardenBed(883.,-1116.,253.,10.);
    for(const auto span:eastWallSpans){
        const double first=std::max(span.x,-1108.5),last=std::min(span.y,-723.5);
        gardenBed(1017.,(first+last)*.5,10.,last-first);
    }
    gardenBed(875.,-721.,268.,16.);
    gardenBed(802.,-872.,49.,4.);
    gardenBed(863.,-946.,36.,5.);
    gardenBed(922.,-861.,4.,55.);
    gardenBed(763.,-857.,4.,43.);

    // Use distinct concrete pads, dark perimeter courses and drainage joints
    // around the exhibits and loading yards. The west gate sits on street
    // grade, while the inner terraces follow the raised factory paving.
    auto court=[&](double x,double y,double w,double d,double z){
        fronts[Concrete].face({x,y,z},east*w,south*d,w/4.85,d/4.85);
        for(double side:{-1.,1.}){
            box(Detail,Brick,x,y+side*(d*.5-.24),z+.009,w,.48,.016);
            box(Detail,Brick,x+side*(w*.5-.24),y,z+.009,.48,d-.96,.016);
        }
        for(int k=1;k<=int(w/4.);++k)
            box(Detail,Roof,x-w*.5+k*3.85,y,z+.004,.023,d-.98,.008);
    };
    auto seatBed=[&](double x,double y,double w,double d,double z,int toward){
        box(SolidMain,Brick,x,y,z+.218,w,d,.436);
        box(Main,Dark,x,y,z+.44,w-.27,d-.26,.07);
        box(Main,Stone,x,y-toward*(d*.5-.083),z+.468,w,.182,.105);
        for(int end:{-1,1})
            box(Main,Stone,x+end*(w*.5-.083),y,z+.468,.18,d,.105);
        for(int i=-1;i<=1;++i)
            box(Main,Wood,x,y+toward*(d*.5-.02+i*.113),z+.489,w-.51,.099,.09);
        for(double a:{-.38,0.,.38})
            box(Detail,Iron,x+w*a,y+toward*(d*.5+.1),z+.265,.083,.13,.443);
        for(int i=0;i<=int(w);++i){
            const double px=x+(i-int(w)*.5)*.82;
            const double h=.31+.16*std::abs(std::sin(i*1.91+x));
            leafSpray({px,y+.13*std::sin(i*2.7+x),z+.58+h*.42},
                      {std::cos(i*2.77),std::sin(i*2.77),0.},1.05,.96*h+.27,.79,.49);
            mesh(Leaves,Detail,Foliage[i%4],px,y,z+.61+h*.38,.99,.71,.13,i*153.,31.,25.);
        }
    };
    {
        const FRandomStream original=Random;
        Random.Initialize(798217);
        for(double side:{-1.,1.}){
            // Leave the gate opening and the lamp/tree bases on the road edge
            // clear. The planted pads frame the view towards the old works.
            const double y=-905.+side*14.65;
            court(730.,y,25.,7.5,.021);
            seatBed(723.3,y+side*.42,7.4,2.37,.023,-int(side));
            seatBed(736.4,y+side*.42,9.5,2.24,.023,-int(side));
            tree(735.9,y+side*.45,.66);
            for(double x:{720.1,739.2}){
                mesh(Tube,Detail,Iron,x,y+side*2.69,.18,.52,.52,.32);
                for(int slat=0;slat<4;++slat)
                    box(Detail,Metal,x+(slat-1.5)*.075,y+side*2.69,.344,.039,.31,.018);
            }
        }
        // Preserve a continuous path along the engine while breaking up
        // the large paved apron with seating and a small interpretation stand.
        court(795.,-894.23,53.,3.7,.139);
        court(796.,-879.9,46.,7.3,.14);
        seatBed(770.7,-895.04,4.2,1.68,.141,-1);
        seatBed(799.2,-895.04,6.7,1.67,.141,-1);
        seatBed(817.,-895.04,3.96,1.68,.141,-1);
        seatBed(786.6,-878.98,12.4,2.61,.142,1);
        seatBed(810.1,-878.88,11.5,2.75,.142,1);
        tree(789.5,-878.98,.71);tree(814.1,-878.87,.66);
        for(double x:{796.,804.2,813.1}){
            box(SolidMain,Iron,x,-891.47,.56,1.61,.19,.86);
            box(Main,Roof,x,-891.645,1.104,1.84,.481,.095,0.,0.,-18.);
            poster(12,{x,-891.85,1.162},-east,1.55,.34);
        }
        for(int k=-1;k<=1;++k){
            const double x=797.45+k*1.14;
            const double z=k==0?1.09:.633;
            box(SolidMain,Wood,x,-880.76,.42,.99,.88,.556);
            if(k==0)box(Main,Wood,x+.043,-880.74,.884,.97,.864,.411);
            for(double s:{-1.,1.}){
                box(Detail,Iron,x+s*.36,-881.207,.415,.087,.019,.57);
                box(Detail,Iron,x+s*.36,-880.76,z,.088,.89,.047);
            }
        }

        // An open steel shelter and planting define the gallery plaza at
        // driving height. The main gallery door and the sculpture keep their
        // direct approaches from the crosswalk.
        court(881.6,-891.7,69.8,11.95,.143);
        seatBed(861.,-895.94,10.8,2.31,.144,-1);
        seatBed(911.7,-895.91,11.1,2.19,.144,-1);
        seatBed(912.3,-885.15,10.8,2.52,.144,1);
        tree(915.4,-885.15,.69);
        constexpr double pavilionX=854.8,pavilionY=-889.4,halfWidth=4.62,halfDepth=1.96;
        for(double side:{-1.,1.}){
            const double y=pavilionY+side*halfDepth;
            for(double x:{pavilionX-halfWidth,pavilionX+halfWidth}){
                box(SolidMain,Stone,x,y,.336,.394,.394,.389);
                box(Main,Iron,x,y,1.784,.134,.134,2.968);
                girder(Detail,Iron,{x,y,2.69},{x+(x<pavilionX?.81:-.81),y,3.159},.081,.092);
            }
            girder(Main,Iron,{pavilionX-halfWidth-.36,y,3.185},{pavilionX+halfWidth+.36,y,3.185},.11,.194);
        }
        steel.face({pavilionX,pavilionY,3.369},east*(2.*halfWidth+.81),{0.,2.*halfDepth+.52,.28},5.5,2.6);
        for(int k=-3;k<=3;++k)
            girder(Detail,Metal,{pavilionX+k*1.35,pavilionY-halfDepth-.26,3.199},
                   {pavilionX+k*1.35,pavilionY+halfDepth+.26,3.487},.049,.071);
        box(Detail,Warm,pavilionX,pavilionY,3.239,4.88,.071,.039);
        lighting.add({pavilionX,pavilionY,3.1},0xffd0a0,42.f,7.1f,.55f);
        for(double x:{852.9,857.1}){
            box(SolidMain,Iron,x,pavilionY+.82,1.409,3.29,.155,2.51);
            poster(8,{x,pavilionY+.688,1.627},-east,2.98,1.76);
            for(double z:{.487,2.207})box(Detail,Metal,x,pavilionY+.709,z,3.3,.061,.059);
        }
        Random=original;
    }

    for(double px:{740.,787.,879.,965.,1014.}){
        const double rise=13.+.03*(px-740.);
        const double width=px>940.?40.:43.;
        const double py=-1170.-(int(px)%3)*2.7;
        const double face=py+19.64;
        box(Skyline,Brick,px,py,rise*.5,width,39.2,rise);
        box(Skyline,Roof,px,py,rise,width+.73,39.8,.61);
        clad({px,face,rise*.5},east,width,rise);
        for(double side:{-1.,1.}){
            const double wallX=px+side*width*.5;
            clad({wallX+side*.036,py,rise*.5},-south*side,39.2,rise);
            box(Skyline,Dark,wallX,py,rise+.32,.29,39.66,.58);
            box(Skyline,Metal,px,py+side*19.67,rise+.319,width+.48,.282,.57);
        }
        for(int bay=-2;bay<=2;++bay){
            const double x=px+bay*width*.186;
            box(Skyline,Roof,x,face+.03,rise*.5,.487,.528,rise-.24);
            box(Skyline,Dark,x,face+.044,1.72,4.75,.17,3.07);
            steel.face({x,face+.142,1.72},east*4.57,-up*2.85,2.,1.5);
            for(double z=5.1;z<rise-1.23;z+=3.37){
                fronts[Reflect].face({x,face+.128,z},east*5.92,-up*1.68,.48,.115,.119,.262);
                box(Skyline,Metal,x,face+.199,z-.858,6.15,.397,.12);
                box(Skyline,Dark,x,face+.191,z,.097,.197,1.71);
            }
        }
        box(Skyline,Stone,px-width*.27,py+7.33,rise+1.17,7.9,6.04,2.04);
        box(Skyline,Roof,px-width*.27,py+7.33,rise+2.19,8.09,6.27,.3);
        for(double side:{-1.,1.}){
            const double x=px+side*width*.21;
            box(Skyline,Iron,x,py-7.02,rise+.91,6.6,4.93,1.51);
            mesh(Tube,Skyline,Metal,x,py-7.02,rise+1.71,2.9,2.9,.241);
        }
    }
    auto* surfaces=NewObject<UProceduralMeshComponent>(owner);
    surfaces->SetupAttachment(owner->GetRootComponent());
    surfaces->SetMobility(EComponentMobility::Static);
    surfaces->SetCanEverAffectNavigation(false);
    surfaces->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    surfaces->SetGenerateOverlapEvents(false);
    int32 part=0;
    auto attach=[&](const Elevation& data,const TCHAR* label){
        auto path=FString::Printf(TEXT("/Game/Art/M_JD798%s.M_JD798%s"),label,label);
        if(auto* surface=LoadObject<UMaterialInterface>(nullptr,*path)){
            surfaces->CreateMeshSection(part,data.vertices,data.tris,data.normals,data.uv,{},data.tangents,false);
            surfaces->SetMaterial(part++,surface);
        }
    };
    attach(brick,TEXT("Brick"));attach(steel,TEXT("Metal"));attach(print,TEXT("Print"));
    if(auto* surface=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/M_JDCar.M_JDCar"))){
        for(int j=0;j<2;++j){
            const auto& ring=rings[j];
            const uint32 tint=j?Oxide:Ochre;
            auto* material=UMaterialInstanceDynamic::Create(surface,owner);
            material->SetVectorParameterValue(TEXT("Color"),FLinearColor::FromSRGBColor(FColor(
                uint8(tint>>16),uint8(tint>>8),uint8(tint),255)));
            material->SetScalarParameterValue(TEXT("Roughness"),.43f);
            material->SetScalarParameterValue(TEXT("Metallic"),.28f);
            surfaces->CreateMeshSection(part,ring.vertices,ring.tris,ring.normals,ring.uv,{},ring.tangents,false);
            surfaces->SetMaterial(part++,material);
        }
    }
    owner->AddInstanceComponent(surfaces);
    surfaces->RegisterComponent();
}
