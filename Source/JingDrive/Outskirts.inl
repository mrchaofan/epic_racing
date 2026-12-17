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
        if(x>990. && y> -940. && y< -705. && jd::bridgeClearance({x,y})<h*.6+1.5)
            y=y< -822.5 ? jd::bridgeExit.y-18.-.15*(y-jd::bridgeExit.y) :
                            jd::bridgeEntrance.y+18.-.15*(y-jd::bridgeEntrance.y);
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
            else if(industrial && a.X==jd::bridgeWallX && b.X==jd::bridgeWallX && a.Y==eastWallSpans[1].x && i==1)id=1;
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
    for(const auto span:eastWallSpans)
        perimeter({jd::bridgeWallX,span.x,0.},{jd::bridgeWallX,span.y,0.},true);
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
        // Buildings in the western yards are on the accessible side of
        // the perimeter. Their masonry blocks the car and casts a shadow.
        const bool westYard=x> -867. && x< -452. && y> -1400. && y<328.;
        box(westYard?SolidMain:rural?SolidSkyline:Skyline,wall,x,y,base.Z+(top-footing)*.5,w,d,top+footing,yaw);
        for(int k=0;k<4;++k){
            const bool across=(k%2)==0;
            const double span=across?w:d, thickness=across?d:w;
            const double sign=k<2?1.:-1.;
            const FVector acrossFace=(across?u:v)*sign;
            const FVector out=acrossFace^(-up);
            const FVector centre=base+out*(thickness*.5+.051);
            const double faceYaw=acrossFace.Rotation().Yaw;
            auto trim=[&](uint32 tint,double run,double z,double size,double projection,double ht){
                const FVector p=centre+acrossFace*run+out*(projection*.31)+up*z;
                skyline(tint,p,size,projection,ht,faceYaw);
            };
            if(industrial || rural)
                fronts[Masonry].face(centre+up*(top*.5),acrossFace*span,-up*top,span/2.82,top/2.8);
            int cols=tower?1:std::max(1,int(span/(industrial?13.:rural?4.8:7.9)));
            double step=span/cols;
            const uint32 sill=industrial?Brick:rural?Roof:Stone;
            for(double side:{-1.,1.})
                trim(sill,side*(span*.5-.25),.5*top,.45,.37,top);
            trim(sill,0.,.35,span,.38,.65);
            if(across && !tower){
                // The entrance is recessed between brick returns, under a
                // shallow metal or timber canopy at pedestrian scale.
                const double door=industrial?3.8:rural?1.13:2.43,ht=industrial?3.38:2.52;
                const double run=span*.19;
                trim(Dark,run,.5*ht,door,.17,ht);
                for(double side:{-1.,1.})
                    trim(sill,run+side*(door*.5+.086),.5*ht,.17,.39,ht+.13);
                trim(Stone,run,.13,door+.66,.79,.23);
                trim(Metal,run,ht+.16,door+.61,industrial?2.1:1.18,.16);
            }
            for(int j=0;j<floors;++j){
                int row=stream.RandRange(0,7);
                const double width=step*(tower?.97:industrial?.87:rural?.6:.73);
                const double high=storey*(tower?.81:industrial?.53:.57);
                const double centreZ=(j+(industrial?.615:.55))*storey;
                for(int i=0;i<cols;++i){
                    const double run=(i+.5)*step-.5*span;
                    const auto middle=centre+acrossFace*run+up*centreZ;
                    fronts[Reflect].face(middle+out*.049,acrossFace*width,-up*high,
                                       width/16.,.119,(i%3)*.25,row*.125+.003);
                    if(!tower){
                        trim(sill,run,centreZ-high*.5,width+.26,.25,.105);
                        trim(Dark,run,centreZ,.059,.19,high);
                    }
                    if(kind==Apartment && across && i%3==1)
                        skyline(Brick,middle-up*(high*.48)+out*.24,width+.535,.81,.27,yaw);
                }
            }
            if(tower){
                for(int i=1;i<int(span/4.3);++i)
                    trim(Metal,i*4.3-span*.5,top*.5,.13,.19,top-.8);
            }else if(kind==Apartment){
                for(int i=1;i<cols;++i)
                    trim(sill,i*step-span*.5,top*.5,.21,.32,top-.5);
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
            // Roof parapets, screened vents, stair overrun and maintenance walk.
            for(double s:{-1.,1.}){
                element(Roof,s*(w*.5-.47),0,top+.63,.23,d-.44,.68);
                element(Roof,0,s*(d*.5-.47),top+.63,w-.79,.23,.68);
                element(Metal,w*.245,s*d*.288,top+.59,w*.22,1.17,.49);
                element(Dark,w*.245,s*d*.288,top+.856,w*.185,1.02,.076);
                for(int slot=-2;slot<=2;++slot)
                    element(Roof,w*(.245+slot*.034),s*d*.288,top+.911,.073,.93,.038);
            }
            element(Stone,-w*.21,d*.225,top+.48,w*.44,1.2,.19);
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
        Site{1099,-798,75,48,85,2,Workshop},Site{1092,-971,92,39,90,2,Workshop},
        Site{1108,-1049,81,28,95,3,Workshop},Site{1171,-946,67,22,-6,7,Apartment},
        Site{-943,84,71,19,-9,5,Apartment},Site{-987,-86,66,42,89,2,Workshop},
        Site{-991,-299,63,27,86,6,Apartment},Site{-930,-543,41,19,5,7,Apartment},
        Site{-1012,-804,79,38,87,2,Workshop},Site{-965,-1182,28,33,-7,8,Office},
        Site{-560,-641,68,36,6,2,Workshop},Site{-785,-866,55,22,-14,4,Apartment},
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
                const double x=side?(side==1?-1.:1.)*rnd(side==2?1300.:1280.,1490.):centre+n*71.;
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
    struct Shoulder {jd::Node a; double dx,dy,inverseLengthSquared,halfWidth;};
    TArray<Shoulder> shoulders;
    for(const auto& e:jd::roads()){
        const auto a=jd::nodes()[e.a],b=jd::nodes()[e.b];
        if(a.y>-1400. && b.y>-1400.)continue;
        const double dx=b.x-a.x,dy=b.y-a.y;
        shoulders.Add({a,dx,dy,1./(dx*dx+dy*dy),.5*e.width});
    }
    auto clearance=[&](double x,double y){
        double result=1e6;
        for(const auto& edge:shoulders){
            const double x0=x-edge.a.x,y0=y-edge.a.y;
            const double t=std::clamp((x0*edge.dx+y0*edge.dy)*edge.inverseLengthSquared,0.,1.);
            const double dx=x0-edge.dx*t,dy=y0-edge.dy*t;
            result=std::min(result,std::sqrt(dx*dx+dy*dy)-edge.halfWidth);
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

    // Weathered stones share one textured mesh section with the ridge.
    // Irregular rings and vertex normals carry the shape into the middle distance.
    int stones=0, planting=0;
    auto stone=[&](FVector base,FVector size){
        auto& surface=hills[1];
        constexpr int sides=11,rings=6;
        const int first=surface.vertices.Num();
        const double phase=rnd(0.,2.*UE_DOUBLE_PI);
        for(int row=0;row<=rings;++row)for(int side=0;side<=sides;++side){
            const double azimuth=side*2.*UE_DOUBLE_PI/sides;
            const double elevation=(double(row)/rings-.5)*UE_DOUBLE_PI;
            const FVector normal(std::cos(azimuth)*std::cos(elevation),
                                 std::sin(azimuth)*std::cos(elevation),std::sin(elevation));
            const double facets=1.+.15*std::cos(3.*azimuth+phase)+.078*std::sin(5.*azimuth+2.*phase+elevation);
            const FVector offset(normal.X*size.X*facets,normal.Y*size.Y*facets,normal.Z*size.Z*facets);
            const FVector point=base+FVector(0.,0.,size.Z*.48)+offset;
            surface.vertices.Add(point*100.);
            surface.normals.Add(FVector(normal.X/size.X,normal.Y/size.Y,normal.Z/size.Z).GetSafeNormal());
            surface.tangents.Emplace(FVector(-std::sin(azimuth),std::cos(azimuth),0.),false);
            surface.uv.Emplace(side*size.X*.41/sides, row*size.Z*.42/rings);
            if(row && side){
                const int k=first+row*(sides+1)+side;
                surface.tris.Append({k-sides-2,k-1,k,k-sides-2,k,k-sides-1});
            }
        }
        ++stones;
    };
    // Blended shoulders are laid into the slope in front of the distant ridge.
    // The margin includes the longest tessellated edge before rising above ground.
    auto bank=[&](double x,double y,double width,double depth,double rise){
        auto& surface=hills[1];
        constexpr int cells=20;
        const double margin=std::hypot(2.*width/cells,2.*depth/cells)+5.8;
        auto surfaceHeight=[&](double a,double b){
            const double px=x+a*width,py=y+b*depth;
            const double clear=std::clamp((clearance(px,py)-margin)/13.,0.,1.);
            const double taper=clear*clear*(3.-2.*clear);
            const double oval=std::max(0.,1.-a*a-b*b);
            const double folds=.89+.14*std::sin(5.4*a+2.8*b)+.10*std::cos(8.2*b-3.1*a);
            return jd::height(px,py)-.18+rise*taper*oval*oval*folds;
        };
        double heights[cells+1][cells+1];
        for(int row=0;row<=cells;++row)for(int col=0;col<=cells;++col)
            heights[row][col]=surfaceHeight(2.*col/cells-1.,2.*row/cells-1.);
        for(int row=0;row<=cells;++row)for(int col=0;col<=cells;++col){
            const double a=2.*col/cells-1.,b=2.*row/cells-1.;
            const int left=std::max(0,col-1),right=std::min(cells,col+1);
            const int top=std::max(0,row-1),bottom=std::min(cells,row+1);
            const FVector point(x+a*width,y+b*depth,heights[row][col]);
            const FVector tangent(2.*(right-left)*width/cells,0.,heights[row][right]-heights[row][left]);
            const FVector sideways(0.,2.*(bottom-top)*depth/cells,heights[bottom][col]-heights[top][col]);
            surface.vertices.Add(point*100.);
            surface.uv.Emplace(point.X/12.5,point.Y/12.5);
            surface.tangents.Emplace(tangent.GetSafeNormal(),false);
            surface.normals.Add((tangent^sideways).GetSafeNormal());
            if(row && col){
                const int k=surface.vertices.Num()-1;
                surface.tris.Append({k-cells-2,k-1,k,k-cells-2,k,k-cells-1});
            }
        }
        // Lower scrub fills the space between the established trees, with
        // occasional rock clusters showing through rather than a uniform carpet.
        for(int i=0;i<38;++i){
            const double a=rnd(-.94,.94),b=rnd(-.94,.94);
            const double px=x+a*width,py=y+b*depth;
            if(a*a+b*b>.92 || clearance(px,py)<margin)continue;
            const double z=std::max(jd::height(px,py),surfaceHeight(a,b));
            if(i%8==0){
                for(int j=0;j<3;++j){
                    const double spread=j*.89;
                    const double da=spread/width,db=-spread/depth;
                    const double rz=std::max(jd::height(px+spread,py-spread),surfaceHeight(a+da,b+db));
                    stone({px+spread,py-spread,rz},{rnd(.74,1.64),rnd(.53,1.44),rnd(.35,.83)});
                }
            }else{
                const double h=i%7==0?rnd(3.3,5.8):rnd(.77,2.38);
                treeGroup(px,py,h,z);
                ++planting;
            }
        }
    };
    // Foreground folds at the foothills approach and lower slopes below the
    // lookout. Both carriageways and the panorama platform remain usable.
    const double banks[][5]={
        {441.,-1555.,37.,57.,7.4},{541.,-1568.,43.,62.,7.8},
        {368.,-1647.,66.,83.,11.5},{572.,-1661.,61.,99.,8.},
        {729.,-1686.,77.,119.,11.6},{-21.,-1801.,52.,82.,7.4},
        {-204.,-2160.,83.,105.,13.},{70.,-2244.,63.,88.,9.3},
        {572.,-2475.,51.,83.,7.7},{729.,-2533.,42.,69.,7.8},
        {781.,-2629.,62.,84.,10.2},{619.,-2697.,44.,35.,4.8},
        {572.,-2868.,35.,38.,6.6},{663.,-2896.,46.,64.,9.1},
        {537.,-2995.,84.,96.,13.7},{749.,-3022.,72.,122.,18.},
        {493.,-1518.,11.,18.,.82},{502.,-1543.,17.,26.,1.25},
    };
    for(const auto& strip:banks)bank(strip[0],strip[1],strip[2],strip[3],strip[4]);

    // Service courts and planted strips read above the city wall. Planting
    // fills the verges in groups while keeping the southern avenue axial view.
    auto edgeGarden=[&](double x,double y,double span,double depth,bool sideways){
        const FVector along=sideways?FVector(0.,1.,0.):FVector(1.,0.,0.);
        const FVector inward=sideways?FVector(-1.,0.,0.):FVector(0.,1.,0.);
        const FVector centre(x,y,.01);
        const double yaw=sideways?90.:0.;
        skyline(Stone,centre+up*.065,span,depth,.15,yaw);
        skyline(Foliage[2],centre+up*.14,span-.28,depth-1.04,.12,yaw);
        const FVector walk=centre-inward*(depth*.49)+up*.145;
        fronts[Paving].face(walk,along*span,inward*(.18*depth),span/4.6,depth/5.4);
        for(double i=-span*.5+3.3;i<span*.5-3.3;i+=rnd(2.85,4.8)){
            const FVector plant=centre+along*i+inward*rnd(-.36*depth,.37*depth);
            treeGroup(plant.X,plant.Y,rnd(.92,2.54),.17);
            ++planting;
        }
        for(double i=-span*.5+6.5;i<span*.5-4.8;i+=rnd(11.5,15.7)){
            const FVector plant=centre+along*i+inward*rnd(-.17*depth,.24*depth);
            treeGroup(plant.X,plant.Y,rnd(5.6,10.8),.165);
            ++planting;
        }
        for(double i=-span*.5+5.;i<span*.5-2.;i+=14.6)
            skyline(Stone,walk+along*i+inward*.65+up*.24,1.96,.54,.52,yaw);
    };
    for(auto site:{FVector(-700.,351.,58.),FVector(-485.,347.,48.),FVector(-258.,351.,62.),
                   FVector(-95.,349.,53.),FVector(29.,352.,60.),FVector(295.,352.,70.),
                   FVector(419.,347.,61.),FVector(568.,347.,57.),FVector(660.,362.,68.)})
        edgeGarden(site.X,site.Y,site.Z,8.8,false);
    for(double y:{-1088.,-1024.,-954.,-863.,-803.,-697.})
        edgeGarden(1051.,y,49.,8.6,true);
    for(double y:{-624.,-498.,-352.,-247.,-106.,36.,194.})
        edgeGarden(729.,y,57.,9.3,true);

    for(auto p:{jd::Node{491.,-1498.},jd::Node{497.,-1502.},jd::Node{480.,-1506.},
                jd::Node{508.,-1508.},jd::Node{484.,-1523.},jd::Node{511.,-1527.}}){
        if(clearance(p.x,p.y)<8.)continue;
        const double z=jd::height(p.x,p.y);
        stone({p.x,p.y,z},{rnd(.38,.78),rnd(.32,.57),rnd(.28,.54)});
        treeGroup(p.x+1.1,p.y-1.2,rnd(.75,1.55),jd::height(p.x+1.1,p.y-1.2));
        ++planting;
    }

    // Beyond the 798 perimeter the flyover looks into the original backdrop.
    // Finish those yards after the main city so their seed cannot move props
    // on the existing roads. The service streets below are scenery only.
    #include "EastYards.inl"
    #include "WestYards.inl"
    UE_LOG(LogTemp,Display,TEXT("JD foreground landscape: %d terrain banks, %d rocks, %d planted groups"),
        int(UE_ARRAY_COUNT(banks)),stones,planting);
    UE_LOG(LogTemp,Display,TEXT("JD middle distance: %d structures"),structures);
}
