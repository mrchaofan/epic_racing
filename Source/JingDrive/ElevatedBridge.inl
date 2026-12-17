// The deck, markings and barriers share sampled cross-sections of the authored
// route. The rigid parapets also keep cars on the simulated elevated surface.
struct BridgeSlice {
    FVector centre, right;
    double distance;
};

double bridgeSurface(double x,double y) const {
    return x<0.?jd::height(x,y,true):jd::bridgeDeckHeight(x);
}

FVector bridgePoint(const BridgeSlice& slice,double across,double lift) const {
    FVector p=slice.centre+slice.right*across;
    p.Z=bridgeSurface(p.X,p.Y)+lift;
    return p;
}

void bridgeRibbon(Elevation& mesh,const BridgeSlice& a,const BridgeSlice& b,double across,
                  double width,double lift) {
    const int first=mesh.vertices.Num();
    for(const auto* section:{&a,&b}){
        const double x=section->centre.X,y=section->centre.Y;
        const double grade=(bridgeSurface(x+.07,y)-bridgeSurface(x-.07,y))/.14;
        const FVector forward(section->right.Y,-section->right.X,section->right.Y*grade);
        for(double sign:{-1.,1.}){
            const auto p=bridgePoint(*section,across+sign*width*.5,lift);
            mesh.vertices.Add(p*100.);
            mesh.normals.Add(FVector(-grade,0.,1.).GetSafeNormal());
            mesh.uv.Emplace(p.X*.25,p.Y*.25);
            mesh.tangents.Emplace(forward.GetSafeNormal(),false);
        }
    }
    mesh.tris.Append({first,first+1,first+3,first,first+3,first+2});
}

void bridgeBar(Type type,uint32 tint,FVector a,FVector b,double width,double height) {
    const FVector p=(a+b)*.5;
    const FRotator angle=(b-a).Rotation();
    box(type,tint,p.X,p.Y,p.Z,(b-a).Size()+.036,width,height,angle.Yaw,angle.Pitch);
}

void bridgePortal(jd::Node p,bool start) {
    constexpr double side=jd::bridgeHalfWidth+1.42;
    const double x=p.x+(start?-2.8:2.8);
    for(double sign:{-1.,1.}){
        const double y=p.y+sign*side;
        box(SolidMain,Stone,x,y,.175,.86,.78,.35);
        box(SolidMain,Dark,x,y,2.75,.36,.33,5.34);
        box(Main,Metal,x,y,4.86,.45,.46,.17);
        box(Detail,Yellow,x,y-sign*.174,.69,.375,.027,.29);
        box(Detail,IceLED,x,y-sign*.178,3.53,.122,.024,.84);
        lighting.add({x,y-sign*1.4,4.34},0xe0f1ff,94.f,12.f,1.29f,false);
    }
    box(Main,Dark,x,p.y,5.25,.63,2.*side+.78,.91);
    box(Main,Metal,x,p.y,5.74,.74,2.*side+.83,.093);
    box(Main,IceLED,x,p.y,4.78,.64,2.*side-.13,.053);
    const double face=x+(start?-.33:.33);
    for(int j=-5;j<=5;++j)for(int row=0;row<2;++row){
        const uint32 colour=(j+row+6)%2==0?White:Dark;
        box(Main,colour,face,p.y+j*.39,5.25+(row-.5)*.39,.032,.376,.376);
    }
    // Flush chequered start/finish line across both directions of the apron.
    for(int j=-9;j<=9;++j)for(int row=0;row<2;++row)
        if((j+row+10)%2==0)
            box(Paint,White,p.x+(row-.5)*.36,p.y+j*.606,.018,.35,.60,.01);
}

// Both circuits start on north-south tangents, above the courtyard streets.
// The columns sit on the parapets so there are no posts inside a lane.
void circuitPortal(jd::Node p,double direction,uint32 accent){
    const double z=jd::height(p.x,p.y,true);
    for(double sign:{-1.,1.}){
        const double x=p.x+sign*(jd::bridgeHalfWidth-.23);
        box(SolidMain,Dark,x,p.y,z+3.03,.36,.46,4.27);
        box(Main,Metal,x,p.y,z+4.84,.49,.54,.12);
        for(int k=0;k<3;++k)
            box(Main,accent,x,p.y,z+1.43+k*.42,.39,.47,.26);
        lighting.add({x-sign*1.2,p.y,z+4.5},accent,106.f,13.f,1.25f,false);
    }
    box(Main,Dark,p.x,p.y,z+5.34,13.32,.57,1.06);
    box(Main,Metal,p.x,p.y,z+5.9,13.6,.66,.124);
    box(Main,IceLED,p.x,p.y,z+4.79,12.8,.52,.05);
    for(double side:{-1.,1.}){
        for(int j=-6;j<=6;++j)for(int row=0;row<2;++row)
            if((j+row+6)%2==0)
                box(Main,White,p.x+j*.438,p.y+side*.29,z+5.34+(row-.5)*.438,.428,.021,.428);
        for(double sign:{-1.,1.})for(int j=0;j<3;++j)
            box(Main,accent,p.x+sign*(4.13+j*.75),p.y+side*.29,z+5.34,.3,.021,.67,0.,sign*18.);
    }
    for(int j=-9;j<=9;++j)for(int row=0;row<2;++row)
        if((j+row+10)%2==0)
            box(Paint,White,p.x+j*.596,p.y+(row-.5)*.41,z+.034,.588,.40,.01);
    for(double side:{-1.,1.})for(int i=0;i<3;++i){
        const FVector tip(p.x+side*2.,p.y-direction*(13.+i*7.),z+.034);
        for(double wing:{-1.,1.})
            bridgeBar(Paint,White,tip,tip+FVector(wing*.59,-direction*1.3,0.),.16,.01);
    }
}

void bridgeRun(jd::BridgeRun run) {
    using Run=jd::BridgeRun;
    const bool east=run==Run::East;
    const bool access=run==Run::NorthAccess || run==Run::SouthAccess;
    const bool ring=!east && !access;
    // The only exits from the loops are on their two outer straights.
    auto junction=[&](FVector p){
        if(run==Run::NorthRing && p.Y<jd::northLoopJoin.y-2.)
            return std::abs(p.X-jd::northLoopJoin.x);
        if(run==Run::SouthRing && p.Y>jd::southLoopJoin.y+2.)
            return std::abs(p.X-jd::southLoopJoin.x);
        return 1.e6;
    };
    TArray<BridgeSlice> sections;
    for(const auto& edge:jd::roads()){
        if(!edge.elevated || edge.run!=run)continue;
        const auto a=jd::nodes()[edge.a],b=jd::nodes()[edge.b];
        const int count=FMath::Max(1,FMath::CeilToInt(std::hypot(b.x-a.x,b.y-a.y)/1.45));
        for(int step=sections.IsEmpty()?0:1;step<=count;++step){
            const double t=double(step)/count;
            const auto p=jd::roadPoint(edge,t),dir=jd::roadTangent(edge,t);
            FVector centre(p.x,p.y,bridgeSurface(p.x,p.y));
            const FVector right=FVector(-dir.y,dir.x,0.).GetSafeNormal();
            const double at=sections.IsEmpty()?0.:sections.Last().distance+FVector::Dist2D(sections.Last().centre,centre);
            sections.Add({centre,right,at});
        }
    }
    if(sections.Num()<2)return;
    constexpr double half=jd::bridgeHalfWidth;
    const double length=sections.Last().distance;
    auto sample=[&](double distance){
        const auto* first=sections.GetData();
        const auto* last=first+sections.Num();
        const auto* end=std::lower_bound(first+1,last,distance,
            [](const BridgeSlice& slice,double at){return slice.distance<at;});
        if(end==last)return sections.Last();
        const auto& a=*(end-1);
        const double t=FMath::Clamp((distance-a.distance)/(end->distance-a.distance),0.,1.);
        return BridgeSlice{FMath::Lerp(a.centre,end->centre,t),FMath::Lerp(a.right,end->right,t).GetSafeNormal(),distance};
    };
    for(int i=1;i<sections.Num();++i){
        const auto& a=sections[i-1];
        const auto& b=sections[i];
        // Stop each access spur at the edge of the through deck. A slight
        // overlap seals the seams without coincident asphalt at the junction.
        if(access && length-a.distance<=half-.6)continue;
        bridgeRibbon(bridgeSurfaces[0],a,b,0.,2.*half+.64,access?.016:.013);
        for(double sign:{-1.,1.}){
            if(junction(bridgePoint(a,sign*(half-.72),0.))<half+1.)continue;
            bridgeRibbon(bridgeSurfaces[1],a,b,sign*(half-.72),.135,.027);
        }
        if(FMath::Max(a.centre.Z,b.centre.Z)<.04)continue;
        // Concrete's exposed web tapers into the pavement at both abutments.
        const double za=std::min(a.centre.Z,.82),zb=std::min(b.centre.Z,.82);
        for(double sign:{-1.,1.}){
            const FVector pa=bridgePoint(a,sign*(half+.025),-.5*za);
            const FVector pb=bridgePoint(b,sign*(half+.025),-.5*zb);
            const FVector forward=(pb-pa)*sign;
            const double depth=(za+zb)*.5;
            bridgeSurfaces[3].face((pa+pb)*.5,forward,{0.,0.,-depth},forward.Size()/4.,depth/3.,a.distance/4.);
            bridgeBar(Skyline,Roof,bridgePoint(a,sign*(half+.16),-.24),
                      bridgePoint(b,sign*(half+.16),-.24),.42,.41);
        }
        const double depth=(za+zb)*.5;
        bridgeBar(Skyline,0x6f7477,bridgePoint(a,0.,-.52*za),bridgePoint(b,0.,-.52*zb),2.*half,depth);
    }
    for(double d=10.;d+4.25<length-10.;d+=11.9)
        bridgeRibbon(bridgeSurfaces[2],sample(d),sample(d+4.25),0.,.145,.029);

    // Keep the two ground approaches open to the avenue. On the low part
    // of the ramp a retaining wall closes the sides and the abutment below.
    if(access){
        for(double at=19.;at<69.;at+=2.){
            const auto p=sample(at).centre;
            for(double side:{-1.,1.})
                box(SolidMain,Stone,p.X,p.Y+side*(half-.24),p.Z*.47,2.02,.41,p.Z*.94);
        }
        const auto rear=sample(68.).centre;
        box(SolidMain,Stone,rear.X,rear.Y,rear.Z*.41,1.6,2.*half-.52,rear.Z*.82);
    }
    // Flare the ends of the original east bridge to the factory wall.
    const double mouth=east?jd::bridgeWallX-jd::bridgeEntrance.x:access?half-.25:0.;
    constexpr double taper=9.;
    const auto offset=[&](double at){
        if(!east)return half-.235;
        const double blend=std::clamp((std::min(at,length-at)-mouth)/taper,0.,1.);
        return std::lerp(jd::bridgeWallHalfGap,half-.235,blend);
    };
    for(double at=access?11.5:mouth;at<length-mouth;at+=2.9){
        const auto a=sample(at),b=sample(std::min(at+2.9,length-mouth));
        for(double sign:{-1.,1.}){
            const double left=sign*offset(a.distance),right=sign*offset(b.distance);
            auto p=bridgePoint(a,left,.453),q=bridgePoint(b,right,.453);
            // Trim the through parapet at each T, leaving the opposite
            // rail solid. Nothing from the connector crosses a traffic lane.
            const double g=junction(p)-(half-.235),h=junction(q)-(half-.235);
            if(g<=0. && h<=0.)continue;
            if(g<0.)p=FMath::Lerp(p,q,g/(g-h));
            if(h<0.)q=FMath::Lerp(q,p,h/(h-g));
            if((p-q).Size()<.01)continue;
            bridgeBar(SolidMain,Stone,p,q,.39,.92);
            const FVector up(0.,0.,.481);
            bridgeBar(Skyline,Dark,p+up,q+up,.42,.105);
        }
    }
    const double reflectorMargin=east?39.:access?13.:3.;
    for(double at=reflectorMargin;at<length-reflectorMargin;at+=6.7){
        const auto section=sample(at);
        const double yaw=FMath::RadiansToDegrees(std::atan2(-section.right.X,section.right.Y));
        for(double sign:{-1.,1.}){
            const auto p=bridgePoint(section,sign*(half-.452),.75);
            if(junction(p)<half+.28)continue;
            box(Detail,Warm,p.X,p.Y,p.Z,.241,.045,.09,yaw);
        }
    }
    // Estimate turn direction from adjacent deck tangents so the
    // reverse curve on the southern circuit also gets outside chevrons.
    double nextBoard=0.;
    for(const auto& slice:sections){
        if(slice.distance<nextBoard || slice.distance<6. || slice.distance>length-6.)continue;
        const auto before=sample(slice.distance-5.).right,after=sample(slice.distance+5.).right;
        const double bend=before.X*after.Y-before.Y*after.X;
        if(std::abs(bend)<.045)continue;
        const double outside=bend>0.?-1.:1.;
        const FVector post=bridgePoint(slice,outside*(half+.46),0.);
        if(junction(post)<half+1.8)continue;
        nextBoard=slice.distance+13.;
        const FVector tangent(slice.right.Y,-slice.right.X,0.);
        const FVector forward=(tangent+slice.right*(outside*.37)).GetSafeNormal();
        const FVector across(-forward.Y,forward.X,0.);
        const double yaw=forward.Rotation().Yaw;
        const FVector centre=post+FVector(0.,0.,1.95);
        bridgeBar(Main,Metal,bridgePoint(slice,outside*(half-.22),.83),post+FVector(0.,0.,.83),.15,.12);
        box(Main,Metal,post.X,post.Y,1.33+post.Z,.096,.096,1.05,yaw);
        box(Main,Yellow,centre.X,centre.Y,centre.Z,.084,1.19,1.36,yaw);
        for(double side:{-1.,1.}){
            const FVector face=centre+forward*(side*.049);
            box(Main,Dark,face.X,face.Y,face.Z,.018,1.08,1.25,yaw);
            const FVector mark=face+forward*(side*.025);
            for(double z:{-.48,.48})
                bridgeBar(Main,Warm,mark-across*(outside*.32),mark+across*(outside*.26)+FVector(0.,0.,z),.036,.207);
        }
    }
    const double pierMargin=east?64.:access?21.:13.;
    for(double at=pierMargin;at<length-pierMargin;at+=26.){
        const auto section=sample(at);
        const auto p=section.centre;
        const double yaw=FMath::RadiansToDegrees(std::atan2(-section.right.X,section.right.Y));
        // Beyond the ramp, the courtyard piers are placed independently
        // to avoid every alley, tiled roof and gate below the raceway.
        if((east && p.Z>1.72) || (access && at>71. && (p.Y< -540. || p.Y>150.))){
            // Paired tapered collars and a wide pier head bear on the box girder.
            box(SolidSkyline,Dark,p.X,p.Y,.225,3.22,4.02,.72,yaw);
            box(SolidSkyline,Stone,p.X,p.Y,(p.Z-.96)*.5,1.44,3.02,p.Z-.96,yaw);
            box(Skyline,Stone,p.X,p.Y,p.Z-1.23,2.15,7.42,.76,yaw);
            box(Skyline,Metal,p.X,p.Y,p.Z-.864,2.04,4.36,.185,yaw);
        }
        const double sign=int(std::round((at-64.)/26.))%2==0?1.:-1.;
        const auto post=bridgePoint(section,sign*(half+.04),0.);
        if(junction(post)<half+1.2 || (ring && std::min(at,length-at)<8.))continue;
        const auto tip=bridgePoint(section,sign*(half-1.48),4.85);
        mesh(Tube,Main,Dark,post.X,post.Y,post.Z+2.86,.133,.133,4.29);
        bridgeBar(Main,Dark,post+FVector(0.,0.,4.89),tip,.13,.13);
        box(Main,Roof,tip.X,tip.Y,tip.Z-.075,.49,.69,.128,yaw);
        box(Main,IceLED,tip.X,tip.Y,tip.Z-.147,.412,.557,.055,yaw);
        lighting.add(tip-FVector(0.,0.,.2),0xd8ebff,149.f,16.f,1.31f,false);
    }
    if(east)UE_LOG(LogTemp,Display,TEXT("JD elevated bridge visuals: %d cross-sections over %.0f m"),sections.Num(),length);
    if(ring)UE_LOG(LogTemp,Display,TEXT("JD circuit deck %s: %d cross-sections over %.0f m"),
        run==Run::NorthRing?TEXT("north"):TEXT("south"),sections.Num(),length);
}

// Long-span forked piers align with the open courtyards. The central row
// carries the two inner straights on opposite arms of one column.
void courtyardPiers(){
    for(const auto& block:jd::blocks()){
        if(!block.oldTown)continue;
        const double x=(block.left+block.right)*.5;
        double y=(block.top+block.bottom)*.5;
        if(x> -790. && x< -530.){
            if(y< -360.)y=-488.;
            else if(y>0.)y=104.;
            else if(y> -220. && y< -114.)y=-185.;
            else continue;
        }
        const FVector foot(x,y,0.);
        box(SolidMain,Dark,x,y,.25,3.25,3.25,.52);
        box(SolidMain,Stone,x,y,6.8,2.24,2.24,13.6);
        box(Main,Metal,x,y,12.76,2.45,2.45,.32);
        for(const auto run:{jd::BridgeRun::NorthRing,jd::BridgeRun::SouthRing}){
            double best=35.;
            FVector seat{};
            for(const auto& edge:jd::roads()){
                if(edge.run!=run)continue;
                for(int i=0;i<=24;++i){
                    const auto p=jd::roadPoint(edge,i/24.);
                    const double d=std::hypot(p.x-x,p.y-y);
                    if(d>=best)continue;
                    best=d;
                    seat={p.x,p.y,jd::height(p.x,p.y,true)-1.24};
                }
            }
            if(best>=35.)continue;
            const FVector along=(seat-foot).GetSafeNormal2D();
            const FVector across(-along.Y,along.X,0.);
            for(double sign:{-1.,1.}){
                const auto tip=seat+across*(sign*2.76);
                bridgeBar(Main,Stone,foot+FVector(0.,0.,11.84),tip,1.25,.85);
                bridgeBar(Main,Stone,foot+FVector(0.,0.,13.15),tip,1.25,.79);
            }
            bridgeBar(Main,Stone,seat-across*3.48,seat+across*3.48,2.2,.98);
        }
    }
}

void elevatedBridge(){
    using Run=jd::BridgeRun;
    for(const auto run:{Run::East,Run::NorthAccess,Run::SouthAccess,Run::NorthRing,Run::SouthRing})
        bridgeRun(run);
    courtyardPiers();
    bridgePortal(jd::bridgeStart,true);
    bridgePortal(jd::bridgeFinish,false);
    circuitPortal(jd::northLoopStart,1.,IceLED);
    circuitPortal(jd::southLoopStart,-1.,AmberGate);
}

void elevatedBridgeMeshes(AActor* owner) {
    auto* road=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/M_JDRoad.M_JDRoad"));
    auto* paint=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/M_JDRoadPaint.M_JDRoadPaint"));
    auto* concrete=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/M_JDCStone.M_JDCStone"));
    auto* mesh=NewObject<UProceduralMeshComponent>(owner);
    mesh->SetupAttachment(owner->GetRootComponent());
    mesh->SetMobility(EComponentMobility::Static);
    mesh->SetCanEverAffectNavigation(false);
    mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    mesh->SetCastShadow(true);
    for(int i=0;i<4;++i){
        const auto& surface=bridgeSurfaces[i];
        mesh->CreateMeshSection(i,surface.vertices,surface.tris,surface.normals,surface.uv,{},surface.tangents,false);
        if(i==0)mesh->SetMaterial(i,road);
        else if(i==3)mesh->SetMaterial(i,concrete);
        else if(paint){
            const uint32 colour=i==1?White:Yellow;
            auto* tone=UMaterialInstanceDynamic::Create(paint,owner);
            tone->SetVectorParameterValue(TEXT("Color"),FLinearColor::FromSRGBColor(FColor(
                uint8(colour>>16),uint8(colour>>8),uint8(colour),255)));
            mesh->SetMaterial(i,tone);
        }
    }
    owner->AddInstanceComponent(mesh);
    mesh->RegisterComponent();
}
