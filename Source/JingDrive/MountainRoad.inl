// A common cross-section supplies the pavement, both edge lines and the
// guardrails. Adjacent pieces of the same curve finish at the same section.
FVector mountainPoint(const jd::Road& edge,double t,double cross,double z) {
    const auto p=jd::roadPoint(edge,t),d=jd::roadTangent(edge,t);
    const double length=std::hypot(d.x,d.y);
    const double x=p.x-cross*d.y/length,y=p.y+cross*d.x/length;
    return {x,y,jd::height(x,y)+z};
}

void mountainVertex(Elevation& mesh,const FVector& point,jd::Node direction,FVector2D uv){
    const double slope=(jd::height(point.X,point.Y+.1)-jd::height(point.X,point.Y-.1))/.2;
    mesh.vertices.Add(point*100.);
    mesh.normals.Add(FVector(0.,-slope,1.).GetSafeNormal());
    mesh.tangents.Emplace(FVector(direction.x,direction.y,direction.y*slope).GetSafeNormal(),false);
    mesh.uv.Add(uv);
}

void mountainRibbon(int surface,const jd::Road& edge,double start,double end,double cross,
                    double width,double z,double chord){
    auto& mesh=mountainSurfaces[surface];
    const int count=FMath::Max(1,FMath::CeilToInt(chord*(end-start)/(edge.curved?.85:3.2)));
    const int first=mesh.vertices.Num();
    for(int i=0;i<=count;++i){
        const double t=i==count?end:start+(end-start)*i/count;
        const auto direction=jd::roadTangent(edge,t);
        for(int side:{-1,1}){
            const auto point=mountainPoint(edge,t,cross+side*.5*width,z);
            mountainVertex(mesh,point,direction,{point.X*.25,point.Y*.25});
        }
        if(i){
            const int j=first+2*(i-1);
            mesh.tris.Append({j,j+1,j+3,j,j+3,j+2});
        }
    }
}

void drawMountainRoad(const jd::Road& edge,double chord){
    const auto a=jd::nodes()[edge.a],b=jd::nodes()[edge.b];
    const double half=.5*edge.width;
    mountainRibbon(0,edge,0.,1.,0.,edge.width+.90,.005,chord);
    auto setback=[](jd::Node p,int id){
        if(id==jd::meet(2))return 25.;
        if(p.y==-1400.)return 14.;
        return p.y==-2790.?12.:0.;
    };
    const double start=setback(a,edge.a),end=chord-setback(b,edge.b);
    const double length=end-start;
    if(length<.1)return;
    mountainRibbon(2,edge,start/chord,end/chord,0.,.14,.027,chord);
    const int sections=FMath::CeilToInt(length/6.8);
    const double span=length/sections;
    for(double side:{-1.,1.}){
        const double cross=side*(half+.37);
        mountainRibbon(1,edge,start/chord,end/chord,side*(half-.42),.135,.027,chord);
        for(int i=0;i<sections;++i){
            const double from=start+i*span,to=from+span,at=.5*(from+to);
            const FVector base=mountainPoint(edge,at/chord,cross,0.);
            const auto rail=fixture(base,.95,32.+7.*span,1.40,.71);
            const int pieces=edge.curved?FMath::CeilToInt(span/1.6):1;
            for(int j=0;j<pieces;++j){
                const auto l=mountainPoint(edge,(from+span*j/pieces)/chord,cross,.66);
                const auto r=mountainPoint(edge,(from+span*(j+1)/pieces)/chord,cross,.66);
                const FVector middle=(l+r)*.5;
                const auto angle=(r-l).Rotation();
                box(Prop,Metal,middle.X,middle.Y,middle.Z,(r-l).Size()-.012,.18,.28,angle.Yaw,angle.Pitch);
            }
            box(Detail,Dark,base.X,base.Y,base.Z+.40,.16,.16,.8);
            box(Detail,Yellow,base.X,base.Y,base.Z+.86,.12,.19,.18);
        }
    }
}

void mountainJunctions(){
    auto& mesh=mountainSurfaces[0];
    for(const auto& joint:jd::mountainJunctions()){
        const auto p=joint.centre;
        const int first=mesh.vertices.Num();
        auto vertex=[&](double x,double y){
            mountainVertex(mesh,{x,y,jd::height(x,y)+.002},{1.,0.},{x*.25,y*.25});
        };
        vertex(p.x,p.y);
        constexpr int count=40;
        for(int j=0;j<count;++j){
            const double angle=2.*UE_DOUBLE_PI*j/count;
            vertex(p.x+joint.radius*std::cos(angle),p.y+joint.radius*std::sin(angle));
            mesh.tris.Append({first,first+1+(j+1)%count,first+1+j});
        }
    }
}

void mountainMeshes(AActor* owner){
    auto* road=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/M_JDRoad.M_JDRoad"));
    auto* line=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/M_JDRoadPaint.M_JDRoadPaint"));
    auto* mesh=NewObject<UProceduralMeshComponent>(owner);
    mesh->SetupAttachment(owner->GetRootComponent());
    mesh->SetMobility(EComponentMobility::Static);
    mesh->SetCanEverAffectNavigation(false);
    mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    mesh->SetCastShadow(false);
    for(int i=0;i<3;++i){
        const auto& surface=mountainSurfaces[i];
        mesh->CreateMeshSection(i,surface.vertices,surface.tris,surface.normals,surface.uv,{},surface.tangents,false);
        if(i==0)mesh->SetMaterial(i,road);
        else if(line){
            const uint32 colour=i==1?White:Yellow;
            auto* material=UMaterialInstanceDynamic::Create(line,owner);
            material->SetVectorParameterValue(TEXT("Color"),FLinearColor::FromSRGBColor(FColor(
                uint8(colour>>16),uint8(colour>>8),uint8(colour),255)));
            mesh->SetMaterial(i,material);
        }
    }
    owner->AddInstanceComponent(mesh);
    mesh->RegisterComponent();
}
