// Builder helpers. Tapered woody forks, independent seed per tree and regionally
// batched crowns keep edits to leaf density out of the road layout RNG.
struct Grove {Elevation wood,leaves;TArray<int32> fixtures;};
TMap<FIntPoint,Grove> groves;
Grove& grove(FVector p) {
    if(activeFixture!=INDEX_NONE)p=props.fixtures[activeFixture].base*.01;
    return groves.FindOrAdd(FIntPoint(FMath::FloorToInt(p.X/96.),FMath::FloorToInt(p.Y/96.)));
}
void limb(FVector a,FVector b,double r0,double r1) {
    auto& f=grove(a).wood;
    const FVector W=(b-a).GetSafeNormal();
    const FVector U=(W^FVector(.2,.91,.26)).GetSafeNormal(),V=W^U;
    const int n=r0>.04?8:5;
    for(int i=0;i<=n;i++) {
        double s=std::sin(2.*UE_DOUBLE_PI*i/n),c=std::cos(2.*UE_DOUBLE_PI*i/n);
        FVector N=U*c+V*s;
        int k=f.vertices.Num();
        for(int j=0;j<2;j++){
            f.vertices.Add(((j?b:a)+N*(j?r1:r0))*100.);
            f.normals.Add(N);
            f.uv.Emplace(double(i)/n,j?0.:std::max(.28,(b-a).Size()*.41));
            f.tangents.Emplace(V*c-U*s,false);
        }
        if(i)f.tris.Append({k-2,k-1,k,k,k-1,k+1});
    }
}
void leafSpray(FVector c,FVector outward,double w,double h,double tilt=0.,double twist=0.) {
    auto& f=grove(c).leaves;
    FVector level(-outward.Y,outward.X,0.);
    FVector axis=outward*std::sin(tilt)+FVector(0,0,std::cos(tilt));
    FVector side=level*std::cos(twist)-axis*std::sin(twist);
    FVector up=axis*std::cos(twist)+level*std::sin(twist);
    const int start=f.vertices.Num();
    for(int j=0;j<3;j++)for(int i=0;i<3;i++){
        const double a=i-1.,b=j-1.;
        FVector q=c+side*(a*w*.5)-up*(b*h*.5)
                +outward*(w*(.085-.105*a*a-.08*b*b+.08*b));
        FVector normal=(outward*.49+side*(a*.38)+FVector(0,0,.69-.24*b)).GetSafeNormal();
        f.vertices.Add(q*100.);
        f.normals.Add(normal);
        f.tangents.Emplace((side-normal*(normal|side)).GetSafeNormal(),false);
        f.uv.Emplace(.5*i,.5*j);
        if(i&&j){
            int k=start+3*j+i;
            f.tris.Append({k-4,k-3,k,k-4,k,k-1});
        }
    }
}
void avenue(FVector base,double h,double r,FRandomStream& seed){
    auto rnd=[&](){return double(seed.FRand());};
    double a=rnd()*6.28;
    auto heading=[](double x){return FVector(std::cos(x),std::sin(x),0.);};
    FVector top=base+FVector(0,0,h*.478)+heading(a)*.27;
    FVector knot=base+(top-base)*.34+heading(a+1)*.18;
    limb(base-FVector(0,0,.08),knot,.123,.096);
    limb(knot,top,.099,.037);
    const int forks=10;
    for(int i=0;i<forks;i++){
        double tier=(i+.6*rnd())/forks;
        a+=2.39996+.33*(rnd()-.5);
        FVector radial=heading(a),side=heading(a+1.57);
        FVector start=tier<.34?base+(knot-base)*(tier/.34):knot+(top-knot)*((tier-.34)/.66);
        FVector elbow=start+radial*r*(.18+.085*rnd())+side*((rnd()-.5)*.6)+FVector(0,0,h*(.073+.038*rnd()));
        FVector fork=elbow+radial*r*(.19+.116*rnd()-.115*tier)+FVector(0,0,h*.058);
        double radius=.061-.035*tier;
        limb(start,elbow,radius,radius*.73);
        limb(elbow,fork,radius*.77,radius*.52);
        for(int j=0;j<3;j++){
            double theta=a+(j-1)*1.09+.36*(rnd()-.5);
            FVector near=j==0?elbow:fork;
            FVector end=near+heading(theta)*r*(.097+.164*rnd())+FVector(0,0,h*(.022+.054*rnd()));
            limb(near,end,radius*.5,.009);
            for(int k=0;k<3;k++){
                double yaw=theta+2.094*k+.53*rnd();
                FVector n=heading(yaw);
                double w=r*(.334+.238*rnd());
                FVector c=end+n*w*(.109+.22*rnd())+FVector(0,0,w*(.044+.21*rnd()));
                leafSpray(c,n,w,w*(.74+.19*rnd()),.28+1.37*rnd(),(rnd()-.5)*2.33);
            }
        }
    }
}
void plant(AActor* owner){
    auto* leaves=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/M_JDSBranch.M_JDSBranch"));
    auto* wood=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/M_JDCBark.M_JDCBark"));
    if(!wood || !leaves)return;
    for(auto& tile:groves){
        auto* g=NewObject<UProceduralMeshComponent>(owner);
        g->SetupAttachment(owner->GetRootComponent());
        g->SetMobility(EComponentMobility::Static);
        g->SetCanEverAffectNavigation(false);
        g->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        g->SetGenerateOverlapEvents(false);
        g->SetCastShadow(true);
        g->SetCullDistance(46500);
        int i=0;
        for(auto* f:{&tile.Value.leaves,&tile.Value.wood}){
            if(f->vertices.Num()){
                g->CreateMeshSection(i,f->vertices,f->tris,f->normals,f->uv,{},f->tangents,false);
                g->SetMaterial(i,i?wood:leaves);
            }
            i++;
        }
        owner->AddInstanceComponent(g);
        g->RegisterComponent();
        for(int32 index:tile.Value.fixtures)props.fixtures[index].canopy=g;
    }
}
