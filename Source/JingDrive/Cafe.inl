// Part of jd_city::Builder. Local +X follows the south frontage, +Y faces
// the cross street. The clipped southwest corner faces the bridge approach.
void cafe(AActor* owner) {
    const FVector origin(846.,-915.,.125);
    const FVector east(1,0,0),south(0,1,0),up(0,0,1);
    constexpr uint32 steel=0x29302f, oak=0x9d6741, linen=0xdbcfb0, copper=0xb77344;
    Elevation print,brick,glass;
    auto piece=[&](Type type,uint32 colour,FVector p,double w,double d,double h,
                   double yaw=0.,double pitch=0.,double roll=0.) {
        p+=origin;
        box(type,colour,p.X,p.Y,p.Z,w,d,h,yaw,pitch,roll);
    };
    auto cylinder=[&](Type type,uint32 colour,FVector p,double diameter,double h) {
        p+=origin;
        mesh(Tube,type,colour,p.X,p.Y,p.Z,diameter,diameter,h);
    };
    auto picture=[&](FVector c,FVector tangent,double w,double h,int px,int py,int pw,int ph){
        print.face(origin+c,tangent*w,-up*h,(pw-8.)/2048.,(ph-8.)/2048.,
                   (px+4.)/2048.,(py+4.)/2048.);
    };
    auto tile=[&](FVector c,FVector tangent,double w,double h){
        brick.face(origin+c,tangent*w,-up*h,w/1.22,h/1.17,c.X+tangent.Y*c.Y,-c.Z/1.17);
    };
    auto triangle=[&](Elevation& target,FVector a,FVector b,FVector c,FVector2D ta,FVector2D tb,FVector2D tc) {
        int index=target.vertices.Num();
        const FVector axis=(b-a).GetSafeNormal(),normal=(axis^(c-a)).GetSafeNormal();
        for(const auto& p:{a,b,c}){
            target.vertices.Add((origin+p)*100.);
            target.tangents.Emplace(axis,false);
            target.normals.Add(normal);
        }
        target.uv.Append({ta,tb,tc});
        target.tris.Append({index,index+2,index+1});
    };
    auto beam=[&](FVector a,FVector b,double width,uint32 colour){
        auto dir=(b-a).Rotation();
        piece(Detail,colour,(a+b)*.5,(b-a).Size()+.015,width,width,dir.Yaw,dir.Pitch);
    };

    // Two storeys with an open corner and an upper gallery. The two solids
    // face the service yard. All street-facing glazing has depth behind it.
    piece(Solid,Brick,{14.,-19.79,3.93},28.,.42,7.86);
    piece(Solid,Brick,{27.79,-9.99,3.93},.42,20.,7.86);
    tile({14.,-20.018,3.93},-east,28.,7.86);
    tile({28.018,-10.,3.93},-south,20.,7.86);
    tile({14.,-19.56,3.93},east,28.,7.86);
    tile({27.56,-10.,3.93},south,20.,7.86);
    for(double z:{.031,3.89,7.66}) {
        const uint32 finish=z<1 ? Wood:steel;
        double ht=z<1 ? .055:.176;
        // The corner canopy/front is diagonal, so the floor never projects
        // a square through it. Avoid coplanar overlaps at the stair opening.
        piece(Main,finish,{17.,-10.,z},22.,20.,ht);
        if(z==3.89){
            piece(Main,finish,{1.95,-13.,z},3.9,14.,ht);
            piece(Main,finish,{5.85,-13.,z},.30,14.,ht);
            piece(Main,finish,{4.8,-8.275,z},1.8,4.55,ht);
            piece(Main,finish,{4.8,-18.45,z},1.8,3.10,ht);
        } else piece(Main,finish,{3.,-13.,z},6.,14.,ht);
        triangle(print,{0,-6,z+ht*.5},{6,-6,z+ht*.5},{6,0,z+ht*.5},
                 {.012,.032},{.013,.032},{.013,.033});
    }
    // The south and west facades meet at a glazed diagonal entrance.
    auto front=[&](FVector start,double angle,double span,int bays,bool entry){
        const double t=angle*UE_DOUBLE_PI/180.;
        const FVector u(std::cos(t),std::sin(t),0.),v(-u.Y,u.X,0.);
        auto at=[&](double a,double b,double z){return start+u*a+v*b+up*z;};
        auto part=[&](Type type,uint32 colour,double a,double b,double z,double w,double d,double h){
            piece(type,colour,at(a,b,z),w,d,h,angle);
        };
        const double mid=span*.5,step=span/bays;
        const double lower=entry ? 3.155:3.57;
        const double upper=entry ? 5.21:4.34;
        for(int j=0;j<=bays;++j) {
            double a=j*step;
            part(Solid,Brick,a,-.16,3.87,.461,.571,7.74);
            tile(at(a,.14,3.87),u,.46,7.74);
            if(j==bays) continue;
            a+=.5*step;
            const double pane=step-.45;
            const bool door=entry && j==1;
            const double sill=door ? .044:.633;
            // Match the closed glass at the chamfered entrance. The other
            // first-floor bays already have a solid masonry sill below.
            if(door){
                part(GlassProxy,Glass,a,-.12,(sill+lower)*.5,pane,.084,lower-sill);
            }else{
                part(Solid,Brick,a,-.16,.32,pane,.42,.64);
                tile(at(a,.066,.32),u,pane,.64);
                part(Main,steel,a,.026,.658,pane,.383,.088);
            }
            for(int floor=0;floor<2;++floor){
                const double lo=floor ? upper:sill,hi=floor ? 7.216:lower;
                glass.face(origin+at(a,-.12,(lo+hi)*.5),u*pane,-up*(hi-lo),1.,1.);
                const int divisions=door ? 2:std::max(2,int(pane/.98));
                for(int k=0;k<=divisions;++k){
                    double pos=a+pane*(double(k)/divisions-.5);
                    part(Main,steel,pos,-.056,(lo+hi)*.5,.071,.151,hi-lo);
                    part(Detail,Metal,pos+.024,.027,(lo+hi)*.5,.014,.016,hi-lo);
                }
                for(double z:{lo,hi-.582,hi})
                    part(Detail,steel,a,-.057,z,pane,.142,.073);
                if(!entry && floor==1 && j%3!=0){
                    for(int k=0;k<5+3*(j%3);++k)
                        part(Detail,Stone,a,-.248,hi-.046-k*.093,pane,.125,.057);
                }
            }
            if(door) for(int s:{-1,1}) {
                part(Main,copper,a+s*.141,.096,1.26,.045,.082,1.14);
                for(double z:{.765,1.755})
                    part(Detail,copper,a+s*.141,.034,z,.054,.132,.048);
            }
        }
        part(Main,Brick,mid,-.139,(lower+upper)*.5,span,.482,upper-lower);
        tile(at(mid,.131,(lower+upper)*.5),u,span,upper-lower);
        part(Main,Brick,mid,-.126,7.478,span,.482,.531);
        tile(at(mid,.137,7.478),u,span,.531);
        part(Main,steel,mid,.025,7.784,span+.12,.62,.162);
        part(Detail,Metal,mid,.334,7.839,span+.16,.072,.055);
        part(Main,steel,mid,.117,upper-.022,span,.44,.095);
        if(entry) {
            // Deep enamel sign, small brass reveal and suspended awning.
            part(Main,steel,mid,.245,4.175,8.16,.344,2.026);
            picture(at(mid,.43,4.175),u,8.,1.966,0,0,2048,512);
            for(double z:{3.184,5.165})part(Detail,copper,mid,.42,z,8.13,.047,.024);
            part(Main,steel,mid,1.165,3.089,8.35,2.55,.135);
            part(Main,oak,mid,1.205,3.,8.19,2.417,.044);
            for(int s:{-1,1}) {
                beam(at(mid+3.77*s,.29,5.181),at(mid+3.77*s,2.33,3.154),.038,steel);
                part(Detail,Warm,mid+2.51*s,2.26,2.954,1.91,.07,.055);
                lighting.add(origin+at(mid+2.51*s,2.07,2.72),0xffb273,22.f,5.84f,.7f);
            }
            part(Detail,Dark,mid,.856,.046,2.41,1.63,.085);
        } else {
            // Industrial steel lintels and canvas awnings over alternate bays.
            for(int j=0;j<bays;++j){
                const double a=(j+.5)*step;
                part(Main,steel,a,.08,3.604,step-.24,.445,.104);
                if(j%2==0) {
                    piece(Main,linen,at(a,.917,3.324),step-.62,2.104,.053,angle,0.,12.7);
                    part(Main,linen,a,1.929,3.002,step-.62,.059,.222);
                    part(Detail,steel,a,1.967,2.951,step-.657,.016,.022);
                    for(int s:{-1,1})
                        beam(at(a+s*(step*.5-.395),.063,2.77),at(a+s*(step*.5-.395),1.903,3.08),.039,steel);
                }
            }
            // Both faces of the projecting lightbox can be seen from the road.
            double a=angle==0. ? 1.07:span-1.07;
            for(double z:{3.773,4.873})part(Main,steel,a,.949,z,.128,1.91,.074);
            part(Main,steel,a,1.334,4.323,.196,1.198,1.199);
            for(int s:{-1,1})
                picture(at(a+s*.111,1.334,4.323),-s*v,1.127,1.127,0,512,512,512);
            // Cast-iron drainpipe with bands and a small angled shoe.
            double end=angle==0. ? span-.184:.20;
            cylinder(Main,steel,at(end,.216,3.985),.133,7.65);
            for(double z:{.404,2.81,5.12,7.36})cylinder(Detail,Metal,at(end,.216,z),.16,.054);
        }
    };
    front({0,-20,0},90.,14.,3,false);
    front({6,0,0},0.,22.,5,false);
    front({0,-6,0},45.,std::sqrt(72.),3,true);
    for(double h:{2.64,6.62}){
        lighting.add(origin+FVector(2.42,-10.41,h),0xffbd75,27.f,5.97f,.87f);
        for(double x:{12.95,22.41})
            lighting.add(origin+FVector(x,-2.42,h),0xffc47a,33.f,6.55f,.87f);
    }
    // Warm, downward-facing lamps behind the canvas terrace awnings.
    for(double x:{8.2,17.,25.8}){
        piece(Detail,Warm,{x,1.2,3.011},2.68,.081,.048);
        lighting.add(origin+FVector(x,1.2,2.83),0xffca87,15.f,5.25f,.74f);
    }

    // North-light roof monitors with exposed brick gables and standing seams.
    for(int j=0;j<3;++j){
        const double a=6.25+7.035*j,b=a+7.015,h=2.287;
        const double pitch=std::atan2(h,b-a)*57.295779513;
        const double width=std::hypot(h,b-a);
        const FVector centre((a+b)*.5,-10.,7.797+h*.5);
        piece(Main,Roof,centre,width+.083,19.47,.148,0,pitch);
        for(int k=0;k<=20;++k)
            piece(Detail,Metal,{centre.X,-.267-.969*k,centre.Z+.092},width+.127,.038,.042,0,pitch);
        for(double y:{-.332,-19.668}) {
            triangle(brick,{a,y,7.721},{b,y,10.019},{b,y,7.721},{0,0},{5.75,-1.964},{5.75,0});
            piece(Main,steel,{centre.X,y,centre.Z+.037},width+.156,.223,.167,0,pitch);
        }
        glass.face(origin+FVector(b,-10.,8.92),-south*19.34,-up*2.238,1.,1.);
        piece(Main,Dark,{b,-10.,10.086},.186,19.58,.147);
        for(int k=0;k<=14;++k)piece(Main,steel,{b,-.367-k*1.375,8.915},.103,.077,2.29);
    }
    // Galvanised exhausts on the flat roof above the upper gallery.
    for(int j=0;j<2;++j){
        const FVector base(2.45,-14.-j*2.19,7.81);
        piece(Main,Metal,base,.905,.905,.347);
        cylinder(Main,Metal,base+up*1.06,.477,2.16);
        cylinder(Main,Dark,base+up*2.19,.489,.29);
        cylinder(Main,Metal,base+up*2.39,.827,.103);
    }

    // Furnish the volume behind the clear panes. Cropped interiors are used
    // only at the back of the room, behind two layers of real furniture.
    for(double z:{.061,3.984}) {
        picture({16.,-12.4,z+1.86},east,5.37,3.72,0,1280,1024,768);
        picture({21.39,-12.4,z+1.86},east,5.37,3.72,1024,1280,1024,768);
        picture({11.01,-15.42,z+1.86},south,5.41,3.72,0,1280,1024,768);
        for(int j=0;j<6;++j){
            const double x=3.14+4.16*j;
            const double y=j==0 ? -7.84:-3.64;
            const double drop=2.62+.17*std::cos(x);
            cylinder(Detail,steel,{x,y,z+(drop+3.702)*.5},.026,3.702-drop);
            cylinder(Main,copper,{x,y,z+drop},.335,.206);
            cylinder(Main,steel,{x,y,z+drop-.121},.442,.058);
            cylinder(Main,Warm,{x,y,z+drop-.181},.393,.074);
        }
    }
    piece(Main,Wood,{9.15,-8.42,1.925},7.49,.455,3.839);
    for(int j=0;j<43;++j)piece(Detail,j%4==0 ? Wood:oak,{5.527+j*.172,-8.176,1.945},.163,.057,3.72);
    for(int j:{0,2})picture({7.21+1.936*j,-8.11,2.461},east,1.277,1.92,512*(j+1),512,512,768);
    picture({9.12,-8.108,2.643},east,1.448,1.448,0,512,512,512);
    piece(Main,oak,{9.16,-6.39,.589},7.51,1.19,1.109);
    piece(Main,Stone,{9.16,-6.39,1.153},7.68,1.29,.089);
    piece(Main,Warm,{9.16,-5.794,.112},7.452,.054,.05);
    for(int k=0;k<50;++k)
        piece(Detail,Wood,{5.54+.147*k,-5.791,.596},.063,.057,.944);
    // Espresso machine, mill, retail bags and two glass pastry shelves.
    piece(Main,Metal,{8.3,-6.34,1.473},1.16,.577,.504);
    piece(Detail,steel,{8.3,-6.039,1.408},1.113,.034,.327);
    for(int j=0;j<3;++j){
        cylinder(Detail,Metal,{7.946+j*.344,-5.978,1.484},.134,.107);
        cylinder(Detail,White,{7.946+j*.344,-5.978,1.264},.094,.121);
    }
    cylinder(Detail,steel,{9.27,-6.37,1.453},.313,.51);
    cylinder(Detail,copper,{9.27,-6.37,1.784},.362,.243);
    for(int k=0;k<5;++k) {
        piece(Detail,linen,{9.878+k*.32,-6.23,1.383},.27,.185,.374);
        picture({9.878+k*.32,-6.128,1.383},east,.249,.132,0,1024,512,256);
    }
    for(double h:{1.21,1.49,1.77}){
        piece(Detail,steel,{6.487,-6.29,h},1.53,.62,.037);
        if(h<1.61)for(int j=0;j<5;++j)
            cylinder(Detail,oak,{5.93+j*.278,-6.16,h+.073},.217,.11);
    }
    glass.face(origin+FVector(6.487,-5.964,1.491),east*1.53,-up*.57,1.,1.);
    for(double x:{5.74,7.23})piece(Detail,Metal,{x,-5.988,1.491},.027,.046,.578);
    // Timber stair and handrails viewed through the western glazing.
    for(int k=0;k<22;++k){
        piece(Main,oak,{4.82,-10.45-k*.301,.181+k*.179},1.536,.315,.077);
        if(k%2==0)piece(Detail,Dark,{4.074,-10.45-k*.301,.65+k*.179},.035,.053,1.07);
    }
    for(double x:{4.074,5.593}) {
        beam({x,-10.29,1.182},{x,-16.97,5.135},.065,steel);
        beam({x,-10.29,.08},{x,-16.97,4.043},.123,steel);
    }
    // A small independently modelled hedgehog figurine in the west window.
    // Offset it from the stair so its profile reads from the corner.
    piece(Main,oak,{.747,-6.78,.458},1.24,.857,.799);
    piece(Detail,Warm,{.747,-6.322,.798},1.21,.06,.04);
    auto ceramic=[&](FVector p,FVector size,uint32 colour) {
        p+=origin;
        mesh(Ball,Main,colour,p.X,p.Y,p.Z,size.X,size.Y,size.Z);
    };
    ceramic({.825,-6.78,1.205},{.762,.546,.686},Wood);
    ceramic({.612,-6.666,1.167},{.566,.517,.453},linen);
    ceramic({.365,-6.56,1.164},{.112,.105,.095},steel);
    ceramic({.504,-6.467,1.262},{.061,.063,.064},steel);
    ceramic({.603,-6.506,1.366},{.131,.069,.151},oak);
    for(int i=0;i<16;++i){
        double a=i*2.4;
        const double lift=.288*i/16.;
        double r=std::sqrt(1.-lift*lift/.113);
        ceramic({.887+r*.259*std::cos(a),-6.78+r*.181*std::sin(a),1.212+lift},
            {.24,.183,.175},i%3==0 ? oak:Wood);
    }
    for(int i=0;i<2;++i){
        auto* light=NewObject<UPointLightComponent>(owner);
        light->SetupAttachment(owner->GetRootComponent());
        light->SetMobility(EComponentMobility::Movable);
        light->SetRelativeLocation((origin+FVector(7.12,-5.067,2.729+i*3.97))*100.);
        light->SetLightColor(FLinearColor(1.f,.695f,.417f));
        light->SetIntensity(i==0 ? 1240.f:880.f);
        light->SetAttenuationRadius(463.f);
        light->SetCastShadows(false);
        owner->AddInstanceComponent(light);
        light->RegisterComponent();
    }
    auto table=[&](FVector p,bool west){
        const FVector u=west ? south:east;
        const FVector v=west ? -east:south;
        const double yaw=west ? 90.:0.;
        constexpr uint32 sage=0x749993;
        const bool patio=p.Z<.01;
        if(patio){
            for(int k:{-1,1}) for(int s:{-1,1})
                beam(p+u*(k*.239)+v*(s*.151),p-u*(k*.187)+v*(s*.151)+up*.735,.024,steel);
        } else {
            cylinder(Main,steel,p+up*.036,.392,.073);
            cylinder(Main,steel,p+up*.371,.068,.742);
        }
        cylinder(Main,patio ? sage:oak,p+up*(patio ? .747:.733),.788,patio ? .034:.063);
        for(int k:{-1,1}){
            const FVector seat=p+u*(k*.717);
            const uint32 finish=patio ? (k==1 ? sage:White):oak;
            for(int slat=0;slat<4;++slat)
                piece(Main,finish,seat+up*.443+u*(slat*.107-.16),.092,.439,.035,yaw);
            for(int s:{-1,1}){
                beam(seat+u*(k*.174)+v*(s*.165)+up*.84,
                     seat+u*(k*(patio ? -.162:.171))+v*(s*.193),.028,finish);
                beam(seat-u*(k*.146)+v*(s*.162)+up*.422,
                     seat-u*(k*(patio ? -.182:.192))+v*(s*.207),.028,finish);
            }
            for(double z:{.725,.833})
                piece(Main,finish,seat+u*(k*.161)+up*z,.038,.435,.074,yaw);
            FVector cup=p+u*(k*.199)+v*.069;
            cylinder(Detail,White,cup+up*.772,.173,.018);
            cylinder(Detail,White,cup+up*.843,.095,.124);
            cylinder(Detail,Wood,cup+up*.907,.081,.01);
        }
    };
    for(double z:{.062,3.987}) {
        for(double x:{15.,18.75,22.5,25.8})table({x,-1.92,z},false);
        for(double y:{-8.,-11.92,-15.23,-18.51})table({1.7,y,z},true);
        if(z>3.) for(double x:{7.86,11.35})table({x,-1.92,z},false);
    }
    // Outdoor parasols have real sloping facets and ribs, not camera sprites.
    auto umbrella=[&](FVector p){
        cylinder(Main,steel,p+up*.039,.674,.082);
        cylinder(Main,oak,p+up*1.432,.052,2.858);
        cylinder(Detail,copper,p+up*2.877,.111,.11);
        constexpr int count=12;
        auto rim=[&](int j){
            const double t=2.*j*UE_DOUBLE_PI/count;
            return p+east*(1.328*std::cos(t))+south*(1.328*std::sin(t))+up*2.287;
        };
        for(int j=0;j<count;++j){
            const FVector a=rim(j),b=rim(j+1);
            triangle(print,p+up*2.844,a,b,{.011,.266},{.022,.266},{.011,.281});
            print.face(origin+(a+b)*.5-up*.069,b-a,-up*.141,.007,.006,.011,.266);
            beam(p+up*2.781,a-up*.028,.025,oak);
            beam(p+up*2.21,(a+p+up*2.811)*.5,.019,oak);
        }
    };
    for(double x:{8.06,11.09,17.33,20.23,24.41})table({x,1.571,.006},false);
    for(double y:{-8.31,-11.825,-15.55})table({-1.759,y,.006},true);
    umbrella({11.1,2.041,0.});
    umbrella({20.23,2.041,0.});
    umbrella({-2.202,-11.83,0.});
    auto planter=[&](FVector c){
        cylinder(PropMain,steel,c+up*.291,.72,.574);
        cylinder(Detail,Metal,c+up*.591,.764,.059);
        cylinder(Detail,Trunk,c+up*.627,.696,.029);
        for(int k=0;k<12;++k) {
            double a=k*2.4;
            const FVector out(std::cos(a),std::sin(a),0.);
            const FVector tip=c+out*(.199+.091*std::sin(3.*a))+up*(1.16+.32*std::cos(a*1.329));
            beam(c+up*.621,tip,.019,Foliage[2]);
            leafSpray(origin+tip,out,.627,.826);
        }
    };
    for(const auto& point:{FVector(-1.66,-18.36,0),FVector(-1.51,-5.63,0),
                           FVector(5.76,1.46,0),FVector(14.17,1.098,0),FVector(26.65,1.324,0)})
        planter(point);
    // A-frame menu near the entrance. Keep the diagonal door axis clear.
    piece(Main,oak,{3.952,.745,.78},.839,.197,1.249,45.);
    picture({3.865,.832,.79},FVector(.70710678,.70710678,0),.743,1.124,512,512,512,768);
    for(int s:{-1,1}) {
        FVector top=FVector(3.952,.745,1.416)+FVector(.264,.264,0.)*s;
        for(int k:{-1,1})beam(top,top+FVector(k*.219,-k*.219,-1.416),.049,oak);
    }
    const auto stream=Random;
    tree(874.94,-913.41,.91);
    tree(844.43,-936.28,1.09);
    Random=stream;

    auto attach=[&](const Elevation& data,const TCHAR* path,bool cast){
        auto* material=LoadObject<UMaterialInterface>(nullptr,path);
        if(!material) return;
        auto* surface=NewObject<UProceduralMeshComponent>(owner);
        surface->SetupAttachment(owner->GetRootComponent());
        surface->SetMobility(EComponentMobility::Static);
        surface->SetCanEverAffectNavigation(false);
        surface->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        surface->SetGenerateOverlapEvents(false);
        surface->SetCastShadow(cast);
        surface->CreateMeshSection(0,data.vertices,data.tris,data.normals,data.uv,{},data.tangents,false);
        surface->SetMaterial(0,material);
        owner->AddInstanceComponent(surface);
        surface->RegisterComponent();
    };
    attach(print,TEXT("/Game/Art/M_JDCafePrint.M_JDCafePrint"),true);
    attach(brick,TEXT("/Game/Art/M_JDCafeBrick.M_JDCafeBrick"),false);
    attach(glass,TEXT("/Game/Art/M_JDCafeGlass.M_JDCafeGlass"),false);
}
