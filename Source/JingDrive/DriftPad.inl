// The city's flat, world-aligned asphalt already extends to Y=560. Paint is
// non-colliding, and every solid stays outside the 144 x 164 m clear apron.
void driftPractice()
{
    const double x=jd::driftPad.x,y=jd::driftPad.y,w=jd::driftHalfWidth;
    const double north=jd::driftGate.y,south=jd::driftEnd;
    // Each concrete footing carries its own wire panel. Short stacks of
    // strapped tyres protect the outer arcs.
    auto fence=[&](double ax,double ay,double dx,double dy,double length){
        const double yaw=dx==0.?90.:0.;
        auto segment=[&](Type t,uint32 c,double u,double z,double span,double depth,double height){
            box(t,c,ax+dx*u,ay+dy*u,z,span,depth,height,yaw);
        };
        const int count=FMath::CeilToInt(length/3.1);
        const double span=length/count;
        for(int i=0;i<count;++i){
            const double u=i*span,mid=u+.5*span;
            const auto rail=fixture({ax+dx*mid,ay+dy*mid,0.},2.57,128.,1.26,.54);
            segment(Prop,Brick,mid,.41,span-.016,.52,.84);
            segment(Main,Metal,mid,.85,span-.016,.56,.066);
            segment(Main,Dark,mid,2.53,span-.016,.075,.069);
            segment(Main,Dark,u,1.67,.078,.097,1.82);
            if(i%3==1)segment(Detail,Yellow,u,.57,.42,.535,.11);
            if(i==count-1)segment(Main,Dark,length,1.67,.078,.097,1.82);
            for(int j=1;j<9;j++)segment(Detail,Metal,u+j*span/9.,1.69,.012,.014,1.65);
            for(int j=1;j<8;j++)segment(Detail,Metal,mid,.84+j*.209,span-.016,.014,.014);
        }
    };
    for(double side:{-1.,1.}){
        const double edge=x+side*w,post=x+side*(jd::driftHalfGate+.51);
        fence(edge,north,0.,1.,south-north);
        box(Solid,Brick,post,north,1.5,1.01,1.55,3.);
        box(Main,Roof,post,north,3.04,1.16,1.73,.16);
        for(int i=0;i<4;i++)box(Detail,i%2?Dark:Yellow,post,north,.24+i*.25,1.04,1.58,.246);
        box(Detail,Warm,post,north,2.6,.52,1.58,.16);
        lighting.add({post-side*.73,north,2.54},0xffc375,21.f,7.3f);
        box(Paint,White,x+side*8.7,330.,.006,.143,23.,.01);
        for(double station:{363.,425.,479.}){
            // Area-light masts sit behind the fencing.
            const double pole=edge+side*1.4;
            {
                const auto areaLight=fixture({pole,station,0.},10.4,59.);
                lighting.add({pole-side*1.05,station,9.87},0xe5f1ff,519.f,27.1f,1.21f);
                fixtureLight();
                mesh(Tube,PropMain,Metal,pole,station,5.,.18,.18,10.);
                box(Main,Roof,pole,station,9.9,.36,2.58,.14);
                for(int k=-1;k<=1;k++){
                    box(Main,Dark,pole,station+k*.78,10.31,.32,.72,.54,0.,-side*24.);
                    box(Detail,Warm,pole-side*.16,station+k*.78,10.26,.076,.62,.43,0.,-side*24.);
                }
            }
            const double bank=edge-side*.57;
            box(Solid,Dark,bank,station,.35,.56,13.42,.68);
            for(int j=-9;j<=9;j++)for(int k=0;k<4;k++){
                mesh(Tube,Main,0x222429,bank,station+j*.71,.11+k*.223,.704,.704,.211);
                if(k==3)mesh(Tube,Detail,0x101114,bank,station+j*.71,.89,.424,.424,.02);
            }
            for(int j=-8;j<=8;j+=4)box(Detail,Roof,bank,station+j*.71,.45,.717,.05,.91);
        }
    }
    fence(x-w,south,1.,0.,2*w);
    // Portable service barriers kept near the entrance wall and off the course.
    for(double station:{339.,341.6}){
        const auto barrier=fixture({211.,station,0.},.88,24.);
        for(double side:{-1.,1.}){
            box(PropMain,Dark,211.,station+side*.58,.075,.66,.23,.15);
            box(Main,Metal,211.,station+side*.58,.43,.083,.13,.71);
        }
        box(PropMain,AmberGate,211.,station,.66,.22,1.68,.34);
        for(int k=-2;k<=2;++k)for(double face:{-1.,1.})
            box(Detail,White,211.+face*.116,station+.305*k,.66,.016,.123,.291,0.,0.,0.);
    }
    // Two touching 24 m circles for transitions, a 54 m outer line for
    // sustained slides, flat centre crosses and a staging box facing east.
    auto circle=[&](double cx,double radius,int count,uint32 colour){
        for(int i=0;i<count;++i){
            const double angle=(i+.5)*2.*UE_DOUBLE_PI/count;
            box(Paint,colour,cx+radius*std::cos(angle),y+radius*std::sin(angle),.006,
                .52*radius*2.*UE_DOUBLE_PI/count,.106,.012,90.+angle*180./UE_DOUBLE_PI);
        }
    };
    circle(x,54.,112,White);
    for(double side:{-1.,1.}){
        const double cx=x+side*24.;
        circle(cx,24.,60,Yellow);
        box(Paint,White,cx,y,.006,1.76,.14,.012);
        box(Paint,White,cx,y,.006,.14,1.76,.012);
        box(Paint,White,125.,370.+1.58*side,.006,5.36,.12,.012);
    }
    box(Paint,White,122.32,370.,.006,.12,3.28,.012);
}
