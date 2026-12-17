// Viewed from the east viaduct, in Builder::outskirts. Reuse the factory
// masonry, glazed facades, pavement and planted verges of the adjoining blocks.
{
    FRandomStream yard(798);
    auto vary=[&](double low,double high){return low+(high-low)*yard.FRand();};
    skyline(Road,{1390.,-808.,-.11},380.,1040.,.20);
    for(auto site:{
        Site{1092.,-865.,63.,23.,0.,4,Office},
        Site{1196.,-785.,48.,29.,0.,2,Workshop},
        Site{1194.,-858.,45.,35.,0.,2,Workshop},
        Site{1239.,-957.,41.,31.,-3.,4,Office},
        Site{1205.,-1032.,79.,32.,0.,2,Workshop},
        Site{1282.,-1070.,46.,26.,90.,11,Office},
        Site{1150.,-1160.,60.,29.,3.,7,Apartment},
        Site{1258.,-1193.,62.,24.,-6.,14,Office},
        Site{1327.,-1185.,47.,23.,12.,9,Apartment}}){
        blockProfile(site.kind,site.x,site.y,site.w,site.d,site.levels,site.yaw);
    }
    // A staggered skyline behind the south ramp and the old factory wall.
    for(int row=0;row<6;++row)for(int col=0;col<5;++col){
        const double x=892.+col*88.+vary(-5.,5.);
        const double y=-663.+row*102.+vary(-6.,6.);
        const bool works=row==0 && col%2==0;
        const BlockType kind=works?Workshop:(row+col)%3==0?Office:Apartment;
        const int floors=works?2:yard.RandRange(4,12);
        const double w=vary(43.,68.),d=works?35.:vary(18.,28.);
        skyline(Foliage[2],{x,y,.015},76.,80.,.054);
        skyline(Stone,{x,y,.052},w+6.,d+7.,.04);
        blockProfile(kind,x,y,w,d,floors,vary(-3.,3.));
        for(int i=-3;i<=3;++i)
            treeGroup(x+i*10.,y+vary(25.,34.),vary(6.2,12.4),.04);
    }
    for(double x:{1088.,1196.}){
        edgeGarden(x,-722.,85.,8.,false);
        edgeGarden(x,-888.,77.,6.,false);
        edgeGarden(x,-918.,78.,7.,false);
    }
    edgeGarden(1277.,-819.,149.,10.,true);
    edgeGarden(1242.,-822.,102.,6.,true);
    edgeGarden(1177.,-819.,48.,9.,true);
    edgeGarden(1237.,-990.,124.,10.,false);
    // A marked north-south service road fits between adjacent pier bases.
    // Vary the pavement edges at its junction with the loading court.
    for(double x:{1147.,1167.})for(auto span:{jd::Node{-1115.,-832.},jd::Node{-810.,-705.}}){
        const double y=(span.x+span.y)*.5,run=span.y-span.x;
        const double side=x<1157.?-1.:1.;
        skyline(Stone,{x,y,.062},3.6,run,.14);
        fronts[Paving].face({x,y,.14},FVector(3.6,0.,0.),FVector(0.,run,0.),.94,run/4.);
        box(Paint,White,x-side*2.2,y,.001,.15,run,.01);
        for(double py=span.x+7.;py<span.y-5.;py+=12.){
            if(jd::bridgeClearance({x,py})<5.)continue;
            treeGroup(x,py,vary(5.6,9.3),.15);
        }
    }
    for(double y=-1110.;y< -708.;y+=10.){
        if(std::abs(y+821.)<14.)continue;
        box(Paint,Yellow,1157.,y,.001,.16,5.6,.01);
        for(double x:{1153.,1161.})box(Paint,White,x,y,.001,.12,4.,.01);
    }
    for(double y:{-838.,-804.}){
        for(int bay=0;bay<10;++bay)
            box(Paint,White,1183.+bay*3.,y,.001,.12,5.7,.01);
    }
    // Freight containers stacked off the loading bays, with ribs and corner posts.
    constexpr uint32 crates[]={0x84453c,0x496574,0x3a6562,0xaca091};
    for(int i=0;i<5;++i)for(int level=0;level<1+(i%3==0);++level){
        const double x=1226.+i*2.62,z=1.31+2.62*level;
        const uint32 colour=crates[(i+level)%4];
        skyline(colour,{x,-825.,z},2.45,12.15,2.55);
        for(double side:{-1.,1.}){
            skyline(Metal,{x+side*1.19,-825.,z+1.27},.1,12.2,.13);
            for(int k=-9;k<=9;++k)
                skyline(colour,{x+side*1.23,-825.+k*.64,z},.06,.21,2.36);
        }
    }
}
