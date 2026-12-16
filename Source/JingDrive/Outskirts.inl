// Middle distance, outside the collision perimeter. The garden walls, mountain
// switchbacks and views into the distant skyline stay in their original places.
void outskirts(AActor* owner)
{
    FRandomStream stream(890214);
    auto rnd=[&](double low,double high){return low+(high-low)*stream.FRand();};
    const FVector up(0,0,1);
    constexpr double rad=UE_DOUBLE_PI/180.;
    auto direction=[](double a){return FVector(std::cos(a*rad),std::sin(a*rad),0);};
    auto skyline=[&](uint32 tint,FVector p,double width,double depth,double height,
                     double yaw=0.,double pitch=0.,double roll=0.){
        box(Skyline,tint,p.X,p.Y,p.Z,width,depth,height,yaw,pitch,roll);
    };
    // Ground behind the eastern yards is visible from above the 798 rooftops.
    for(double sign:{-1.,1.})
        skyline(Brick,{sign*1630,-275,-1.05},865,2260,1.);
    skyline(Brick,{0,742,-1.04},2410,378,1.);
    auto treeGroup=[&](double x,double y,double h,double ground){
        // Preserve the seeded sequence while moving roadside planting outside the apron.
        if(y>322. && y<jd::driftEnd+13. && std::abs(x-jd::driftPad.x)<jd::driftHalfWidth+10.)
            x+=x<jd::driftPad.x?-97.:97.;
        const double a=rnd(0,180);
        const double spread=h*rnd(.49,.86);
        // Mountain stands can be reached off the asphalt. Trunks on high
        // knolls and scenery behind the perimeter are visual dressing only.
        if(h>3.)box(y< -1400. && ground<jd::height(x,y)+1. ? SolidSkyline:Skyline,
                   Trunk,x,y,ground+h*.225,.024*h,.024*h,h*.51,a);
        for(int k=0;k<5;++k){
            const double angle=a+k*137.5;
            const double w=spread*rnd(.71,1.08);
            const double rise=h*rnd(.52,.79);
            const FVector p=FVector(x,y,ground+rise)+direction(angle)*(.22*w);
            // Upright and oblique cards use the same scanned branch as street trees.
            mesh(Leaves,Skyline,Foliage[stream.RandRange(0,2)],p.X,p.Y,p.Z,w,h*rnd(.53,.83),1.,
                 angle+90.,rnd(-19.,19.),rnd(64.,109.));
        }
    };
    // A single batch of continuous cast slabs. The paint has its own UVs, so
    // unpainted and tagged sections meet on the very same concrete surface.
    Elevation panels;
    TArray<FVector2D> concreteUV;
    FRandomStream paintStream(125437);
    int murals=0;
    auto perimeter=[&](FVector a,FVector b,bool industrial=false,bool extra=false,bool back=false){
        const double length=(b-a).Size();
        const FVector along=(b-a)/length,normal=along^(-up);
        const double yaw=along.Rotation().Yaw;
        const FVector front=(a+b)*.5+normal*.522;
        const bool southern=a.Y==328. && b.Y==328.;
        const bool mountain=a.Y==-1419. && b.Y==-1419.;
        const double top=mountain?3.27:2.36, bottom=mountain?1.51:.30;
        const double height=top-bottom;
        // Clip only the gate. The original 7.88 m bay spacing, the mural
        // centred at X=496 and every other artwork retain their positions.
        const bool gate=southern && a.X>jd::driftGate.x && b.X<jd::driftGate.x;
        const double east=jd::driftGate.x+jd::driftHalfGate, west=jd::driftGate.x-jd::driftHalfGate;
        if(gate){
            skyline(Roof,FVector((a.X+east)*.5,front.Y,bottom-.125),a.X-east,.117,.345);
            skyline(Roof,FVector((west+b.X)*.5,front.Y,bottom-.125),west-b.X,.117,.345);
        }else skyline(Roof,front+up*(bottom-.125),.01+length,.117,.345,yaw);
        const int segments=FMath::CeilToInt(length/7.9);
        const double pitch=length/segments;
        auto panel=[&](double first,double last,int id){
            if(gate){
                const double l=(a.X-east)/pitch,r=(a.X-west)/pitch;
                if(first<l)last=std::min(last,l);
                else first=std::max(first,r);
            }
            if(last<=first)return;
            // UV0 uses the clear outer gutter for untreated concrete.
            int x=0,y=0,w=0,h=0;
            if(id>=0){
                ++murals;
                const int row=id==0?0:id<=4?1+(id-1)/2:3;
                const int tile=id==0?4096:id<=4?2048:1024;
                const int column=id==0?0:id<=4?(id-1)%2:id-5;
                x=column*tile+12;y=row*512+7;w=tile-24;h=498;
            }
            const FVector centre=a+normal*.522+along*(.5*(first+last)*pitch)+up*(top-height*.5);
            panels.face(centre,along*((last-first)*pitch),-up*height,w/4096.,h/2048.,x/4096.,y/2048.);
            // Three slab widths per bay. A half-slab offset keeps the central
            // seam out of the dog's face on the wide south mural.
            for(int j=0;j<4;++j)
                concreteUV.Emplace(.125+.75*((j&1)?last:first),j/2);
        };
        int previous=-1;
        for(int i=0;i<segments;++i){
            const bool wide=southern && i==26;
            if(southern && i==27)continue;
            const double pickArt=paintStream.FRand();
            int id=-1;
            if(wide)id=0;
            else if(southern && (i==25 || i==28))id=i==25?5:6;
            else if(industrial && a.X==1030. && b.X==1030. && i==28)id=1;
            else if(previous<0 || industrial){
                if(pickArt<(industrial?.17:.052))
                    id=paintStream.RandRange(industrial?1:2,4);
                else if(pickArt<(industrial?.46:.205))id=paintStream.RandRange(5,8);
                if(id==previous)id=-1;
            }
            previous=id;
            if(id>=5){
                const double start=i+.05+.43*paintStream.FRand();
                panel(i,start,-1);
                panel(start,start+.5,id);
                panel(start+.5,i+1.,-1);
            }else panel(i,i+(wide?2:1),id);
            if(back)continue;
            FVector p=a+along*(i*pitch);
            if(!gate || p.X<west-.4 || p.X>east+.4){
                skyline(Brick,p+up*(.5*top+.11),.58,1.48,top+.22,yaw);
                skyline(Roof,p+up*(top+.28),.74,1.61,.16,yaw);
            }
            if(extra || i%4==1 || rnd(0.,1.)<.31)continue;
            p+=along*rnd(.1,5.4)-normal*rnd(4.2,15.);
            treeGroup(p.X,p.Y,rnd(5.4,11.8),0.);
        }
    };
    perimeter({709.,328.,0.},{-867.,328.,0.});
    perimeter({-867.,328.,0.},{-867.,-1419.,0.});
    perimeter({709.,-705.,0.},{709.,328.,0.});
    perimeter({709.,-1419.,0.},{709.,-1130.,0.});
    perimeter({1030.,-1130.,0.},{1030.,-705.,0.},true);
    // Return inside the yards without bridging any of the three art entrances.
    perimeter({709.,-1130.,0.},{1030.,-1130.,0.},true,true);
    perimeter({1030.,-705.,0.},{709.,-705.,0.},true,true);
    for(jd::Node span:{jd::Node{-1091.,-916.},jd::Node{-894.,-749.}}){
        perimeter({709.,span.x,0.},{709.,span.y,0.},true,true);
        perimeter({709.,span.y,0.},{709.,span.x,0.},true,true,true);
    }
    for(jd::Node span:{jd::Node{-868.,-130.},jd::Node{-110.,486.},jd::Node{504.,710.}})
        perimeter({span.x,-1419.,0.},{span.y,-1419.,0.},false,true);
    // The reverse faces are visible when exiting the practice area.
    perimeter({82.,328.,0.},{148.,328.,0.},false,true,true);
    perimeter({168.,328.,0.},{234.,328.,0.},false,true,true);
    auto* art=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/M_JDWallArt.M_JDWallArt"));
    if(art && !panels.vertices.IsEmpty()){
        auto* skin=NewObject<UProceduralMeshComponent>(owner);
        owner->AddInstanceComponent(skin);
        skin->SetupAttachment(owner->GetRootComponent());
        skin->SetMobility(EComponentMobility::Static);
        skin->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        skin->SetCanEverAffectNavigation(false);
        skin->SetCastShadow(false);
        skin->CreateMeshSection(0,panels.vertices,panels.tris,panels.normals,panels.uv,
                                concreteUV,{},{},{},panels.tangents,false);
        skin->SetMaterial(0,art);
        skin->RegisterComponent();
        UE_LOG(LogTemp,Display,TEXT("JD wall art: %d murals and paste-ups"),murals);
    }
    // Parametric neighbourhoods with different massing and floor rhythms. A
    // wing, lift core or roof monitor changes the silhouette at grazing angles.
    enum BlockType { Apartment,Office,Workshop,Cottage };
    int structures=0;
    auto blockProfile=[&](BlockType kind,double x,double y,double w,double d,int floors,double yaw){
        ++structures;
        const FVector u=direction(yaw),v=direction(yaw+90.);
        const FVector base(x,y,jd::height(x,y));
        auto at=[&](double i,double j,double h){return base+u*i+v*j+up*h;};
        auto element=[&](uint32 tint,double i,double j,double z,double width,double depth,double h){
            skyline(tint,at(i,j,z),width,depth,h,yaw);
        };
        const bool industrial=kind==Workshop, rural=kind==Cottage, tower=kind==Office;
        double storey=industrial?5.2:tower?3.85:3.16;
        double top=storey*floors;
        const uint32 wall=industrial?Brick:Render[stream.RandRange(0,4)];
        const uint32 roof=industrial?Metal:rural && rnd(0,1)<.35?Red:Roof;
        const double footing=base.Z>0.?2.:.26;
        box(rural?SolidSkyline:Skyline,wall,x,y,base.Z+(top-footing)*.5,w,d,top+footing,yaw);
        for(int k=0;k<4;++k){
            const bool across=(k%2)==0;
            const double span=across?w:d, thickness=across?d:w;
            const double sign=k<2?1.:-1.;
            const FVector acrossFace=(across?u:v)*sign;
            const FVector out=acrossFace^(-up);
            const FVector centre=base+out*(thickness*.5+.051);
            if(industrial || rural)
                fronts[Masonry].face(centre+up*(top*.5),acrossFace*span,-up*top,span/2.82,top/2.8);
            int cols=tower?1:std::max(1,int(span/(industrial?13.:rural?4.8:7.9)));
            double step=span/cols;
            for(int j=0;j<floors;++j){
                int row=stream.RandRange(0,7);
                const double width=step*(tower?.97:industrial?.87:rural?.6:.73);
                const double high=storey*(tower?.81:industrial?.53:.57);
                const double centreZ=(j+(industrial?.615:.55))*storey;
                for(int i=0;i<cols;++i){
                    auto middle=centre+acrossFace*((i+.5)*step-.5*span)+up*centreZ;
                    fronts[Reflect].face(middle+out*.049,acrossFace*width,-up*high,
                                       width/16.,.119,(i%3)*.25,row*.125+.003);
                    if(kind==Apartment && across && i%3==1)
                        skyline(Brick,middle-up*(high*.48)+out*.24,width+.535,.81,.27,yaw);
                }
            }
        }
        if(industrial||rural){
            const int gables=industrial?std::max(1,int(d/12.)):1;
            double bay=d/gables;
            double pitch=rural?23.:13.;
            for(int n=0;n<gables;++n){
                double centre=(n+.5)*bay-.5*d;
                double rise=std::tan(pitch*rad)*bay*.5;
                for(double s:{-1.,1.}){
                    skyline(roof,at(0,centre+s*bay*.25,top+rise*.5),w+.99,
                            .5*bay/std::cos(pitch*rad)+.62,.31,yaw,0.,s*pitch);
                    // Recessed horizontal cladding closes the stepped gable ends.
                    for(int layer=0;layer<5;layer++)
                        element(wall,s*(w*.5-.15),centre,top+rise*(layer+.5)/5.,
                                .32,bay*(1.-(layer+.4)/5.),rise*.202);
                }
                element(Roof,0,centre,top+rise+.14,w+1.,.35,.31);
            }
            if(industrial){
                for(double s:{-1.,1.})
                    element(Dark,s*w*.24,-d*.5-.32,2.33,4.6,.52,4.66);
                element(Metal,0,-d*.5-1.41,4.92,w*.83,3.7,.31);
                if(rnd(0,1)<.37){
                    double h=top+rnd(5.,12.);
                    FVector stack=at(-.47*w,.39*d,h*.5);
                    mesh(Tube,Skyline,Brick,stack.X,stack.Y,stack.Z,1.73,1.73,h);
                    mesh(Tube,Skyline,Roof,stack.X,stack.Y,stack.Z+h*.5,1.97,1.97,.51);
                }
            }
        }else{
            element(Metal,0,0,top,w+.75,d+.75,.61);
            element(Roof,rnd(-.2,.2)*w,0,top+1.44,w*.33,d*.42,2.75);
            element(wall,-w*.32,d*.5,top*.5+.96,w*.12,2.3,top+2.);
            if(tower){
                for(double s:{-1.,1.}){
                    element(Metal,w*.481*s,0,top*.5,w*.048,d+.39,top+1.64);
                    for(int i=-2;i<=2;++i)
                        element(Metal,w*i/5.,s*d*.5,top*.5,.29,.46,top+.77);
                }
                element(Glass,w*.17,0,top+2.38,w*.38,d*.77,4.46);
            }
        }
    };
    // Non-contiguous government housing, workshops and a few office clusters.
    // Preserve the long view down the southern avenue at X=495.
    struct Site {double x,y,w,d,yaw;int levels;BlockType kind;};
    for(auto site:{
        Site{415,403,59,31,-11,2,Workshop},Site{452,390,19,14,7,2,Apartment},
        Site{549,441,33,23,8,6,Apartment},Site{589,449,30,27,8,9,Office},
        Site{656,420,67,32,-15,2,Workshop},Site{297,395,85,20,3,6,Apartment},
        Site{38,416,43,38,-8,2,Workshop},Site{-106,404,52,19,9,7,Apartment},
        Site{-361,429,78,39,4,2,Workshop},Site{-524,405,42,32,-5,8,Office},
        Site{-782,423,78,18,7,6,Apartment},
        Site{824,115,27,73,11,5,Apartment},Site{777,-57,45,20,-81,2,Workshop},
        Site{818,-262,52,34,87,9,Office},Site{790,-470,65,27,93,4,Apartment},
        Site{835,-589,74,27,-88,2,Workshop},Site{803,-1255,66,26,82,7,Apartment},
        Site{1099,-798,75,48,85,2,Workshop},Site{1092,-929,92,39,90,2,Workshop},
        Site{1108,-1049,81,28,95,3,Workshop},Site{1171,-909,67,22,-6,7,Apartment},
        Site{-943,84,71,19,-9,5,Apartment},Site{-987,-86,66,42,89,2,Workshop},
        Site{-991,-299,63,27,86,6,Apartment},Site{-930,-543,41,19,5,7,Apartment},
        Site{-1012,-804,79,38,87,2,Workshop},Site{-965,-1182,28,33,-7,8,Office},
        Site{-632,-702,68,36,6,2,Workshop},Site{-785,-866,55,22,-14,4,Apartment},
        Site{-638,-1101,71,49,6,2,Workshop}}){
        blockProfile(site.kind,site.x,site.y,site.w,site.d,site.levels,site.yaw);
    }
    for(int side=0;side<3;++side){
        for(int group=0;group<6;++group){
            const double centre=-790.+group*307.+rnd(-59.,43.);
            const double along=-1220.+group*232.+rnd(-34.,44.);
            double turn=rnd(-13.,14.)+(side?90.:0.);
            for(int n=-1;n<=1;n++){
                if(rnd(0.,1.)<.17)continue;
                const double x=side?(side==1?-1.:1.)*rnd(1280.,1490.):centre+n*71.;
                const double y=side?along+n*71.:rnd(581.,709.);
                blockProfile(n==0?Office:Apartment,x,y,rnd(28.,53.),rnd(17.,28.),
                             stream.RandRange(4,11),turn);
            }
        }
    }
    // The folded edge of the slope and the factory lots seen from the air.
    for(int band=0;band<3;++band)for(int j=0;j<85;++j){
        double y=-1131.+j*5.2+rnd(-2.,2.);
        double x=1043.+band*53.+rnd(-5.,8.);
        if(band==1)x+=33.;
        if(band==2)x+=70.;
        if(rnd(0.,1.)<.71)treeGroup(x,y,rnd(6.2,15.),0.);
    }
    for(int i=0;i<175;++i){
        double x=rnd(-1100.,1140.), y=rnd(443.,546.);
        if(std::abs(x-497.)<32. && rnd(0.,1.)<.61)continue;
        treeGroup(x,y,rnd(6.,16.),0.);
    }

    // Reject a near-road prop by its full footprint, including the shoulder.
    auto clearance=[](double x,double y){
        double result=1e6;
        for(const auto& e:jd::roads()){
            auto a=jd::nodes()[e.a],b=jd::nodes()[e.b];
            if(a.y>-1400. && b.y>-1400.)continue;
            const double dx=b.x-a.x,dy=b.y-a.y;
            const double t=std::clamp(((x-a.x)*dx+(y-a.y)*dy)/(dx*dx+dy*dy),0.,1.);
            result=std::min(result,std::hypot(x-a.x-dx*t,y-a.y-dy*t)-.5*e.width);
        }
        return result;
    };
    // Low hummocks use the existing textured ridge sections. The carrier
    // surface still has its original 8 percent grade and collision.
    auto knoll=[&](double x,double y,double width,double height){
        double r=std::min(width,clearance(x,y)-4.);
        if(r<9.)return;
        auto& hill=hills[1];
        constexpr int n=14;
        auto z=[&](double a,double b){
            double q=std::max(0.,1.-a*a-b*b);
            return jd::height(x+a*r,y+b*r)-.51+height*q*q*
                    (.94+.126*std::sin(6.*a+3.*b)+.056*std::cos(11.*b));
        };
        for(int j=0;j<=n;++j)for(int i=0;i<=n;++i){
            double a=2.*i/n-1.,b=2.*j/n-1.;
            FVector p(x+a*r,y+b*r,z(a,b));
            FVector tangent(.02*r,0,z(a+.01,b)-z(a-.01,b));
            FVector vertical(0,.02*r,z(a,b+.01)-z(a,b-.01));
            hill.vertices.Add(p*100.);
            hill.uv.Emplace(p.X/11.,p.Y/11.);
            hill.tangents.Emplace(tangent.GetSafeNormal(),false);
            hill.normals.Add((tangent^vertical).GetSafeNormal());
            if(i&&j){
                int k=hill.vertices.Num()-1;
                hill.tris.Append({k-n-2,k-1,k,k-n-2,k,k-n-1});
            }
        }
        for(int j=0;j<25;++j){
            double a=rnd(-.94,.94),b=rnd(-.94,.94);
            if(a*a+b*b>.92)continue;
            treeGroup(x+a*r,y+b*r,rnd(2.,8.3),z(a,b));
        }
    };
    for(auto v:{FVector(766,-2576,48),FVector(584,-2650,63),FVector(648,-2460,40),
                FVector(873,-2261,112),FVector(409,-2353,95),FVector(615,-2153,99),
                FVector(253,-1622,85),FVector(-308,-1829,103),FVector(-450,-2445,126),
                FVector(859,-2812,84),FVector(482,-2885,51),FVector(914,-1613,81)})
        knoll(v.X,v.Y,v.Z,v.Z*.226);
    for(auto centre:{jd::Node{615,-2580},jd::Node{747,-2491},jd::Node{662,-2853},
                     jd::Node{285,-2296},jd::Node{73,-1679},jd::Node{-311,-2071},
                     jd::Node{776,-1884},jd::Node{537,-1639}}){
        const double turn=rnd(-24.,27.);
        for(int row=0;row<2;++row)for(int i=-2;i<=2;++i){
            if(rnd(0,1)<.21)continue;
            double x=centre.x+22.*i+rnd(-2.,2.), y=centre.y+21.*row+rnd(-2.,2.);
            if(clearance(x,y)<18.)continue;
            blockProfile(Cottage,x,y,rnd(11.,17.),rnd(7.,11.),stream.RandRange(1,2),turn+rnd(-5.,5.));
            treeGroup(x+10.,y+6.,rnd(4.,9.),jd::height(x+10.,y+6.));
        }
    }
    // Multi-scale stands flank the descent without forming continuous rows.
    for(int i=0;i<97;++i){
        double cx=rnd(-574.,1120.),cy=rnd(-2870.,-1454.);
        for(int j=0;j<8;++j){
            double x=cx+rnd(-31.,29.),y=cy+rnd(-20.,20.);
            if(clearance(x,y)<12. || (x>650. && x<730. && y<-2750. && y>-2825.))continue;
            treeGroup(x,y,rnd(6.,15.),jd::height(x,y));
        }
    }
    for(int side:{-1,1}){
        for(double y=-2660.;y<-2554.;y+=rnd(2.2,6.1)){
            double x=690.+side*rnd(9.,22.);
            if(clearance(x,y)<3.)continue;
            treeGroup(x,y,rnd(1.1,3.85),jd::height(x,y)-.48);
        }
    }
    UE_LOG(LogTemp,Display,TEXT("JD middle distance: %d structures"),structures);
}
