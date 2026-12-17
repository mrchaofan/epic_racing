// Keep the old town, the factory yards and the mountain planting reproducible.
// Both streams used by the shared builders are local to this neighbourhood.
{
    const TGuardValue<FRandomStream> yardSeed(stream,FRandomStream(121736));
    const TGuardValue<FRandomStream> treeSeed(Random,FRandomStream(54198));
    auto paved=[&](double x,double y,double w,double d){
        skyline(Walk,{x,y,.014},w,d,.065);
        fronts[Paving].face({x,y,.055},{w,0.,0.},{0.,d,0.},w/5.5,d/5.5);
    };
    auto compound=[&](double x,double y,double w,double d){
        paved(x,y,w+2.,d+2.);
        historic(x,y,w,d);
    };
    // The low wings look onto small forecourts. Break the rows up with
    // planted side passages, alternating one- and two-storey tiled roofs.
    auto terrace=[&](double x,double y,int floors){
        const double w=rnd(25.,31.),d=rnd(12.,15.);
        paved(x,y,41.,35.);
        blockProfile(Cottage,x,y-3.,w,d,floors,0.);
        for(double s:{-1.,1.}){
            tree(x+s*16.,y+7.,rnd(.64,.98));
            const double px=x+s*12.;
            plantedCourt(px,y+12.,.055,8.4,3.8,stream,false);
            box(Main,Stone,px,y+15.,.25,2.5,.47,.49);
        }
        const double tx=x+w*.19;
        box(Main,Wood,tx,y+7.,2.82,3.2,2.3,.17);
        for(double s:{-1.,1.})box(SolidMain,Wood,tx+s*1.37,y+7.95,1.4,.16,.16,2.81);
        box(Main,Warm,tx,y+7.,2.71,1.6,.11,.064);
        lighting.add({tx,y+7.,2.56},0xffc488,25.f,6.4f,.77f);
    };
    // Separated planting beds parallel the ramp, leaving a clear view
    // through the turn from the avenue and a walkway beside the barrier.
    auto verge=[&](double x,double y,double span){
        paved(x,y,span,7.8);
        const int count=std::max(1,int(span/25.));
        const double pitch=span/count;
        for(int i=0;i<count;++i){
            const double cx=x+(i+.5-.5*count)*pitch;
            skyline(Foliage[2],{cx,y,.097},pitch-2.,5.,.11);
            for(double sign:{-1.,1.}){
                box(Main,Stone,cx,y+sign*2.58,.13,pitch-1.8,.16,.22);
                tree(cx+sign*pitch*.24,y+rnd(-.64,.64),rnd(.73,1.11));
            }
            for(int j=-2;j<=2;++j)
                treeGroup(cx+j*pitch*.16,y+rnd(-1.6,1.6),rnd(1.,2.1),.15);
            const double px=cx-pitch*.5;
            const auto bollard=fixture({px,y,0.},1.06,23.);
            mesh(Tube,PropMain,Dark,px,y,.52,.21,.21,1.01);
            mesh(Tube,Detail,Warm,px,y,.9,.22,.22,.13);
        }
    };
    auto bays=[&](double x,double y,int count){
        for(int i=0;i<=count;++i){
            const double px=x+(i-.5*count)*2.64;
            box(Paint,White,px,y,.011,.109,5.34,.01);
            if(i<count)box(Paint,White,px+1.32,y+2.6,.011,2.58,.112,.01);
        }
        for(double side:{-1.,1.})for(int i=0;i<4;++i)
            box(Paint,Yellow,x+side*(count*1.32+1.4+i*.93),y,.011,.135,4.6,.01,side*18.);
    };

    // Inside the southern wall. Leave the full 13 m approach and its
    // supporting columns in the open strip between the two gardens.
    verge(-548.,294.,173.);
    verge(-548.,321.,173.);
    for(double x:{-619.,-570.,-519.,-472.})terrace(x,253.,x< -550.?1:2);
    for(double x:{-622.,-559.,-494.})compound(x,186.,54.,66.);
    for(double x:{-596.,-493.})bays(x,276.,11);
    for(double x:{-811.,-735.})compound(x,190.,57.,75.);
    for(double x:{-823.,-770.,-720.})terrace(x,263.,x== -770.?2:1);
    edgeGarden(-774.,303.,153.,13.,false);
    edgeGarden(-699.,198.,84.,9.,true);
    edgeGarden(-658.,190.,81.,8.,true);
    // Beyond the southern wall, low roofs screen the exposed ground
    // without hiding the pre-existing towers and workshops behind them.
    for(double x:{-812.,-749.,-672.,-608.,-536.,-461.,-391.,-302.,-213.}){
        const double y=rnd(369.,375.);
        skyline(Foliage[2],{x,y,.005},57.,28.,.06);
        blockProfile(Apartment,x,y,rnd(33.,46.),13.,stream.RandRange(2,4),rnd(-6.,6.));
        for(double side:{-1.,1.})treeGroup(x+side*24.,y-3.,rnd(7.,12.),.04);
    }

    // North of the hutongs. A service lane wraps the existing workshop,
    // linking its marked bays and the tree-lined approach to the flyover.
    verge(-548.,-725.,173.);
    verge(-548.,-754.,173.);
    for(double x:{-619.,-568.,-517.,-471.})terrace(x,-791.,x< -550.?2:1);
    for(double x:{-613.,-523.})bays(x,-703.,12);
    for(double x:{-625.,-561.,-495.})compound(x,-579.,53.,66.);
    for(double x:{-815.,-739.})for(double y:{-589.,-687.})compound(x,y,59.,81.);
    for(double x:{-823.,-770.,-718.})terrace(x,-781.,x== -823.?2:1);
    edgeGarden(-702.,-625.,158.,9.,true);
    edgeGarden(-659.,-647.,94.,9.,true);
    edgeGarden(-485.,-653.,66.,13.,true);
    edgeGarden(-561.,-680.,107.,10.,false);
    // Deep lots recede towards the mountain wall. Keep their original
    // apartment and shed in the gaps between the new rows.
    for(double y:{-863.,-968.,-1086.,-1206.,-1335.}){
        for(double x:{-790.,-632.,-510.}){
            if((y==-863. && x== -790.) || (y==-1086. && x== -632.))continue;
            const double px=x+rnd(-6.,6.),py=y+rnd(-7.,7.);
            skyline(Foliage[2],{px,py,.011},97.,73.,.062);
            for(double s:{-1.,1.})
                blockProfile(Cottage,px+s*22.,py,rnd(18.,27.),rnd(12.,16.),stream.RandRange(1,2),rnd(-6.,6.));
            edgeGarden(px,py+26.,85.,10.,false);
            for(double dx:{-32.,-17.,2.,20.,37.})
                treeGroup(px+dx,py+rnd(-33.,-17.),rnd(7.,13.),.048);
        }
    }

    // Outside the western perimeter, an avenue divides the foreground
    // brick blocks from a staggered backdrop of walk-up apartments.
    for(int row=0;row<12;++row){
        const double y=-802.+row*96.;
        const double x=-923.+rnd(-4.,4.);
        if(std::abs(y+543.)>48. && std::abs(y-84.)>49.){
            skyline(Foliage[2],{x,y,.01},54.,83.,.07);
            blockProfile(Apartment,x,y,rnd(43.,63.),rnd(13.,18.),stream.RandRange(2,4),rnd(81.,99.));
            for(int i=-2;i<=2;++i)
                treeGroup(x+20.+rnd(-2.,3.),y+15.*i,rnd(5.8,11.2),.06);
        }
        for(double px:{-1082.,-1161.}){
            const double py=y+rnd(-11.,11.);
            skyline(Foliage[2],{px,py,.01},69.,72.,.07);
            blockProfile(Apartment,px,py,rnd(32.,49.),rnd(13.,22.),stream.RandRange(3,6),rnd(-12.,12.));
            for(int i=-2;i<=2;++i)
                treeGroup(px+i*11.,py+rnd(17.,31.),rnd(6.,13.),.06);
        }
        if(row>0)edgeGarden(-1019.,y,82.,8.,true);
        edgeGarden(-1045.,y,82.,8.,true);
        if(row==0)continue; // Existing workshop at the head of the avenue.
        for(int i=-4;i<=4;++i){
            box(Paint,Yellow,-1032.,y+10.*i,.005,.146,5.4,.01);
            for(double s:{-1.,1.})
                box(Paint,White,-1032.+s*4.,y+10.*i,.005,.125,3.8,.01);
        }
    }
}
