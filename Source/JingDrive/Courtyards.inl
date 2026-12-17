// A second pair of tiled wings divides the long compounds into front and
// rear courts. Keep the central walk clear for the screen wall and piers.
template<typename House>
void courtyardGardens(double x,double y,double w,double d,const House& house){
    FRandomStream gardenSeed(int32(x*2119.+y*1063.));
    const TGuardValue<FRandomStream> restore(Random,FRandomStream(gardenSeed.GetUnsignedInt()));
    const double half=w*.5-12.5;
    const double wing=half-6.;
    const double axis=y-d*gardenSeed.FRandRange(.073f,.10f);
    const double floor=.089;
    const double lane=d-30.;
    fronts[Concrete].face({x,y-1.,floor+.008},{5.2,0.,0.},{0.,lane,0.},.86,lane/6.);
    const int variant=gardenSeed.RandRange(0,3);
    for(double sign:{-1.,1.}){
        const double cx=x+sign*(6.+wing*.5);
        const double cy=axis+sign*(variant==0?1.5:0.);
        // Narrow front halls, stepped covered walks and fruit trees break
        // up the open courts seen from the elevated bends. A few compounds
        // have a second transverse hall behind the main gate.
        const double south=y+d*.5;
        const double setback=gardenSeed.FRandRange(9.6f,11.9f);
        const double run=wing*gardenSeed.FRandRange(.78f,1.f);
        if(d>=90.)house(cx,south-setback,run,6.5,0.);
        if(d>117. && (variant!=0 || sign<0.)){
            house(cx,y+d*.092,wing-.65,6.1,0.);
        }else{
            tree(cx-sign*.21*wing,y+.079*d,gardenSeed.FRandRange(.9f,1.15f));
            tree(cx+sign*.24*wing,y+.094*d,gardenSeed.FRandRange(.76f,1.03f));
        }
        if(d>125. && variant%2==0)house(cx,y-.359*d,wing*.94,5.9,0.);
        const double galleryX=x+sign*(half+.12);
        const double galleryLength=d-40.;
        box(Main,Wood,galleryX,y,2.9,2.57,galleryLength,.22);
        box(Main,Roof,galleryX,y,3.1,2.71,galleryLength+.34,.19);
        const int spans=FMath::CeilToInt(galleryLength/4.);
        for(int i=0;i<=spans;++i){
            const double ty=y+galleryLength*(double(i)/spans-.5);
            mesh(Tube,SolidMain,Red,galleryX-sign*.88,ty,1.45,.17,.17,2.77);
            if(i%3==0){
                mesh(Ball,Main,AmberGate,galleryX-sign*1.19,ty,2.47,.43,.43,.53);
                mesh(Tube,Detail,Red,galleryX-sign*1.19,ty,2.12,.055,.055,.25);
            }
        }
        box(SolidMain,Brick,cx,cy,1.55,wing,5.6,3.06);
        for(double side:{-1.,1.}){
            const FVector tile(cx,cy+side*1.53,3.51);
            box(Main,Roof,tile.X,tile.Y,tile.Z,wing+1.12,3.56,.21,0.,0.,side*19.);
            historicRoof(tile,wing+1.12,3.56,.21,0.,side*19.);
            fronts[Masonry].face({cx,cy+side*2.81,1.56},{wing*side,0.,0.},{0.,0.,-3.},wing/3.,1.);
        }
        box(Main,Dark,cx,cy,4.08,wing+1.28,.37,.28);
        const int bays=FMath::Max(3,int(wing/3.)|1);
        for(int i=0;i<bays;++i){
            const double tx=cx+wing*((i+.5)/bays-.5);
            if(i==bays/2){
                box(Main,Red,tx,cy+2.86,1.33,1.87,.16,2.53);
                box(Detail,Wood,tx,cy+2.96,1.33,.08,.08,2.53);
                for(double side:{-1.,1.}){
                    mesh(Ball,Main,AmberGate,tx+side*1.03,cy+3.13,2.56,.38,.38,.54);
                    mesh(Tube,Detail,Red,tx+side*1.03,cy+3.13,2.22,.05,.05,.25);
                }
                lighting.add({tx,cy+3.24,2.48},0xff9347,13.f,5.f,.53f);
            }else{
                box(Main,Wood,tx,cy+2.86,1.63,2.06,.13,1.64);
                for(double side:{-1.,1.})
                    box(Detail,PaperPane,tx+side*.49,cy+2.94,1.63,.88,.05,1.43);
            }
        }
        for(double row:{-1.,1.}){
            const double gx=cx-sign*.6,gy=y+row*d*(row<0.?.225:.221);
            const double depth=std::min(14.,.108*d);
            const double width=wing*(.64+.26*gardenSeed.FRand());
            plantedCourt(gx,gy,floor,width,depth,gardenSeed,false);
            const double size=gardenSeed.FRandRange(.8f,1.16f);
            tree(gx+.23*width,gy+depth*.16,size);
            if(variant!=2 || row==sign)tree(gx-.24*width,gy-depth*.22,.92*size);
            courtBench(gx,gy-row*(depth*.5+1.),floor,true);
        }
        // A shallow drain runs beside the paving, with slab bridges at the doors.
        box(Detail,Dark,x+sign*2.69,y-1.,floor+.006,.17,lane,.012);
        for(double row:{-.24,-.09,.24})
            box(Detail,Stone,x+sign*2.69,y+row*d,floor+.02,.71,2.65,.035);
    }
}
