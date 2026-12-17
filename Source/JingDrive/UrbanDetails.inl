// Inner-block landscaping uses the same masonry, paving and scanned leaves
// as the street. The entrances stay open through the middle of each court.
void historicRoof(FVector centre,double span,double depth,double thickness,double yaw,double roll){
    const FQuat pose=FRotator(0.,yaw,roll).Quaternion();
    const double direction=roll>0.?1.:-1.;
    const double surface=thickness*.5;
    // The ceramic relief stays visible above the culling range of the battens.
    fronts[Ceramic].face(centre+pose.RotateVector({0.,0.,surface+.011}),
        pose.RotateVector({span,0.,0.}),pose.RotateVector({0.,depth,0.}),span/6.4,depth/5.4);
    // Overlapping tile courses follow the roof plane. The drip edge has
    // round ends in the visible central stretch of the eaves.
    for(double v=-depth*.5+.21;v<depth*.5-.12;v+=.37){
        const FVector p=centre+pose.RotateVector({0.,v,surface+.026});
        box(Detail,Dark,p.X,p.Y,p.Z,span-.11,.084,.069,yaw,0.,roll);
    }
    for(double rise:{-.035,.054}){
        const FVector p=centre+pose.RotateVector({0.,direction*(depth*.5-.027),surface+rise});
        box(Main,rise>0.?Roof:Wood,p.X,p.Y,p.Z,span+.11,.16,.077,yaw,0.,roll);
    }
    const FRotator pipe=pose.RotateVector({0.,direction,0.}).Rotation();
    const double sample=std::min(4.5,.5*span-.18);
    for(double u=-sample;u<sample;u+=.30){
        const FVector p=centre+pose.RotateVector({u,direction*(depth*.5-.14),surface+.043});
        mesh(Tube,Detail,Roof,p.X,p.Y,p.Z,.135,.135,.46,pipe.Yaw,pipe.Pitch-90.);
    }
}

void courtBench(double x,double y,double z,bool alongX) {
    const double yaw=alongX?0.:90.;
    auto part=[&](Type type,uint32 colour,double u,double v,double height,double w,double d,double h){
        box(type,colour,x+(alongX?u:-v),y+(alongX?v:u),z+height,w,d,h,yaw);
    };
    part(SolidDetail,Dark,0.,0.,.41,2.03,.47,.11);
    for(int j=-2;j<=2;++j)part(Detail,Wood,0.,.1*j,.48,2.14,.091,.055);
    for(int s:{-1,1}){
        part(Detail,Metal,.81*s,0.,.23,.075,.40,.46);
        part(Detail,Metal,.81*s,-.183,.66,.045,.055,.55);
    }
    for(int j=0;j<3;++j)part(Detail,Wood,0.,-.226,.65+.112*j,2.11,.056,.09);
}

void plantedCourt(double x,double y,double floor,double w,double d,FRandomStream& decor,bool canopy) {
    const double top=floor+.30;
    box(SolidMain,Stone,x,y,floor+.15,w,d,.30);
    box(Skyline,Foliage[2],x,y,top,w-.37,d-.37,.062);
    for(double side:{-1.,1.}){
        box(Main,Stone,x,y+side*(d*.5-.13),top+.027,w,.26,.094);
        box(Main,Stone,x+side*(w*.5-.13),y,top+.027,.26,d-.49,.094);
        fronts[Concrete].face({x,y+side*(d*.5+.005),floor+.15},{side*w,0,0},{0,0,-.30},w/4.8,.30/4.8);
        fronts[Concrete].face({x+side*(w*.5+.005),y,floor+.15},{0,-side*d,0},{0,0,-.30},d/4.8,.30/4.8);
    }
    const int bushes=FMath::Clamp(int((w+d)*.37),4,9);
    for(int i=0;i<bushes;++i){
        const double u=x+w*(.72*decor.FRand()-.36),v=y+d*(.72*decor.FRand()-.36);
        const double spread=.81+.78*decor.FRand(),angle=UE_DOUBLE_PI*decor.FRand();
        for(int j=0;j<3;++j){
            const double a=angle+j*2.094395;
            leafSpray({u+.24*std::cos(a),v+.24*std::sin(a),top+.34+.17*decor.FRand()},
                      {std::cos(a),std::sin(a),0.},spread,.75*spread,.42,.19);
        }
    }
    if(canopy){
        const TGuardValue<FRandomStream> keep(Random,FRandomStream(decor.GetUnsignedInt()));
        tree(x+w*.055,y-d*.065,.66+.20*decor.FRand());
    }
}

void retailCourt(double x,double y,double w,double d) {
    FRandomStream decor(int32(x*1087.+y*2519.));
    const bool market=decor.RandRange(0,3)==0;
    const double bedW=(w-9.2)*.5,bedD=(d-9.2)*.5;
    for(int s:{-1,1})for(int t:{-1,1}){
        const double cx=x+s*(bedW*.5+2.45),cy=y+t*(bedD*.5+2.45);
        if(market && t<0){
            // Stone table and timber shade structure at the edge of the square.
            const double shade=FMath::Min(bedW-1.4,8.3);
            box(Main,Wood,cx,cy,2.61,shade,3.46,.178);
            box(Main,Metal,cx,cy,2.726,shade+.17,3.61,.104);
            for(int i:{-1,1})for(int j:{-1,1})
                box(SolidDetail,Dark,cx+i*(shade*.5-.25),cy+j*1.39,1.344,.155,.155,2.51);
            for(double run=-1.45;run<=1.46;run+=.35)
                box(Detail,Wood,cx,cy+run,2.416,shade-.06,.081,.171);
            box(SolidDetail,Stone,cx,cy,.57,shade*.55,1.07,.21);
            box(Detail,Dark,cx,cy,.304,shade*.53,.67,.33);
        }else{
            plantedCourt(cx,cy,.089,bedW,bedD,decor,s==t || (market&&s>0));
            courtBench(cx,y+t*2.13,.089,true);
        }
    }
    for(int s:{-1,1}){
        box(Detail,Dark,x+s*1.93,y,.095,.079,d-3.5,.010);
        box(Detail,Dark,x,y+s*1.93,.096,w-3.5,.079,.010);
        for(double sign:{-1.,1.}){
            const double atX=x+s*1.79,atY=y+sign*(d*.5-2.58);
            mesh(Tube,Main,Dark,atX,atY,.55,.148,.148,.92);
            mesh(Tube,Detail,Warm,atX,atY,.933,.163,.163,.081);
            lighting.add({atX,atY,.87},0xffdab0,16.f,5.4f,.35f);
        }
    }
}

void retailPassages(const jd::Block& plot,const jd::CommercialLots& grid) {
    auto entry=[&](double x,double y,bool horizontal){
        const FVector across=horizontal?FVector(0.,2.64,0.):FVector(2.64,0.,0.);
        const FVector path=horizontal?FVector(-7.,0.,0.):FVector(0.,7.,0.);
        fronts[Paving].face({x,y,.096},across,path,.5,1.17,.19,.37);
        const double yaw=horizontal?90.:0.;
        box(Detail,Dark,x,y,.102,2.67,.126,.016,yaw);
        for(int s:{-1,1}){
            const double a=x+(!horizontal ? s*1.71:0.),b=y+(horizontal ? s*1.71:0.);
            box(Detail,Stone,a,b,.134,.56,.63,.087,yaw);
            box(Detail,Metal,a,b,.471,.081,.081,.743);
            box(Detail,Warm,a,b,.82,.122,.122,.064);
        }
    };
    for(int row=1;row<grid.rows;++row){
        const double y=plot.top+grid.depth*row;
        entry(plot.left+1.77,y,true);
        entry(plot.right-1.77,y,true);
    }
    for(int col=1;col<grid.columns;++col){
        const double x=plot.left+grid.width*col;
        entry(x,plot.top+1.77,false);
        entry(x,plot.bottom-1.77,false);
    }
}

void roadsideHedge(double x,double y,double depth,int side,const jd::CommercialLots& grid,bool entries){
    const bool close=std::abs(x)<205. && y>-570. && y<200.;
    auto section=[&](double first,double last){
        const double length=last-first,mid=(first+last)*.5;
        if(length<.55)return;
        if(close){
            const double foliageLength=length*(.46/.48);
            FRandomStream hedge(int32(321*x+147*mid));
            box(Main,Foliage[2],x,mid,.468,.87,foliageLength,.424);
            fronts[Concrete].face({x+side*.766,mid,.22},{0.,-side*length,0.},{0.,0.,-.26},length/4.8,.26/4.8);
            box(Detail,Metal,x,mid,.355,1.561,length,.038);
            box(Detail,Dark,x,mid,.374,1.37,length-.12,.022);
            for(double cy=mid-foliageLength*.5;cy<mid+foliageLength*.5;cy+=.438+.198*hedge.FRand()){
                const double ht=.611+.21*hedge.FRand()+.096*std::sin(cy*.81);
                const double phase=(hedge.FRand()-.5)*1.4;
                leafSpray({x+side*(.45+.151*hedge.FRand()),cy,ht},
                          {side*std::cos(phase),std::sin(phase),0.},1.245,.79+.32*hedge.FRand());
                mesh(Leaves,Detail,Foliage[hedge.RandRange(0,2)],x,cy,ht+.175,
                     1.624,1.42,.13,hedge.FRand()*170.,hedge.FRand()*21.-11.,14.);
            }
        }else box(Main,Foliage[2],x,mid,.48,1.23,length*(.47/.48),.94);
        box(SolidDetail,Stone,x,mid,.17,1.51,length,.38);
    };
    const double end=y+depth*.24;
    double start=y-depth*.24;
    if(entries)for(int row=1;row<grid.rows;++row){
        const double opening=y-depth*.5+grid.depth*row;
        if(opening+2.1<=start || opening-2.1>=end)continue;
        section(start,opening-2.1);
        start=std::min(end,opening+2.1);
    }
    section(start,end);
}

void parkingCourt(int index,jd::Node site,double grade){
    for(int sign:{-1,1}){
        // Parking aisle and pedestrian crossings use flush inlays.
        const double x=site.x+sign*19.85;
        box(Detail,Dark,x,site.y,grade+.024,.47,34.3,.033);
        for(int k=-15;k<=15;k+=3){
            box(Detail,Metal,x,site.y+k,grade+.047,.337,.93,.018);
            for(int j=-2;j<=2;++j)box(Detail,Dark,x+j*.045,site.y+k,grade+.058,.023,.79,.007);
        }
        for(int end:{-1,1}){
            const double y=site.y+end*22.64;
            for(int j=0;j<5;++j)
                box(Detail,Walk,site.x+sign*(11.+j*.90),y,grade+.034,.51,2.22,.027);
            if(index!=2){
                FRandomStream decor(5207+index*277+sign*17+end*83);
                plantedCourt(site.x+sign*21.05,y,grade,3.9,1.82,decor,false);
                courtBench(site.x+sign*21.05,y+end*1.02,grade,true);
            }
        }
    }
}
