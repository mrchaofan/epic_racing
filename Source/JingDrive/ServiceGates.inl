// Service markers are visual only. Posts stand outside the road and the
// crossing uses flush paint, including on the two sloped mountain routes.
void serviceGates(){
    constexpr uint32 graphite=0x143137,teal=0x41ba99;
    for(const auto& zone:jd::serviceZones()){
        if(!zone.road)continue;
        const auto tangent=jd::roadTangent(*zone.road,0.);
        const FVector along=FVector(tangent.x,tangent.y,0.).GetSafeNormal();
        const FVector across(-along.Y,along.X,0.);
        const double yaw=along.Rotation().Yaw;
        const double half=.5*zone.road->width,span=half+.82;
        const auto point=[&](double run,double side){
            const double x=zone.centre.x+along.X*run+across.X*side;
            const double y=zone.centre.y+along.Y*run+across.Y*side;
            return FVector(x,y,jd::height(x,y));
        };
        const double level=std::max(point(0.,span).Z,point(0.,-span).Z)+6.32;
        const FVector centre(zone.centre.x,zone.centre.y,level);
        box(Main,graphite,centre.X,centre.Y,level,.42,2.*span+.35,.42,yaw);
        box(Detail,Metal,centre.X,centre.Y,level+.235,.46,2.*span+.41,.054,yaw);
        for(double sign:{-1.,1.}){
            const auto post=point(0.,span*sign);
            const double height=level-post.Z;
            box(Main,Stone,post.X,post.Y,post.Z+.23,.62,.65,.46,yaw);
            box(Main,graphite,post.X,post.Y,post.Z+.5*height,.34,.32,height,yaw);
            box(Detail,Metal,post.X,post.Y,post.Z+.58,.38,.36,.23,yaw);
            box(Main,ServiceLED,post.X,post.Y,post.Z+2.8,.36,.082,3.57,yaw);
            const auto wing=centre+across*(sign*(span+1.25)*.5);
            box(Main,ServiceLED,wing.X,wing.Y,level-.058,.44,span-1.56,.085,yaw);

            // Paint symmetric ticks along both shoulders on both approaches.
            const bool uphill=zone.centre.y< -1400.;
            for(double approach:{-1.,1.})for(int i=0;i<3;++i){
                const double depth=1.25-.26*i;
                const auto p=point(approach*(zone.radius-2.15*i),sign*(half-.78-depth*.5));
                strip(Paint,teal,p.X,p.Y,.024,.36,depth,.01,along.X,along.Y,uphill);
            }
        }
        // A double-sided roundel. Its open jaw and ring handle remain
        // legible against the dark backing from either direction of travel.
        mesh(Tube,Main,graphite,centre.X,centre.Y,level,2.65,2.65,.55,yaw,90.);
        mesh(Tube,Main,ServiceLED,centre.X,centre.Y,level,2.49,2.49,.58,yaw,90.);
        mesh(Tube,Main,graphite,centre.X,centre.Y,level,2.32,2.32,.60,yaw,90.);
        for(double sign:{-1.,1.}){
            const FVector face=centre+along*(sign*.331);
            const FVector u=across*sign,v=FVector::UpVector;
            const auto stroke=[&](FVector a,FVector b,double width){
                const FVector mid=(a+b)*.5;
                const auto rotation=(b-a).Rotation();
                box(Main,ServiceLED,mid.X,mid.Y,mid.Z,(b-a).Size()+.038,.054,width,
                    rotation.Yaw,rotation.Pitch);
            };
            const FVector ring=face-(u+v)*.5,jaw=face+(u+v)*.402;
            stroke(ring+(u+v)*.08,jaw-(u+v)*.16,.237);
            mesh(Tube,Main,ServiceLED,ring.X,ring.Y,ring.Z,.44,.44,.06,yaw,90.);
            const auto hole=ring+along*(sign*.039);
            mesh(Tube,Detail,graphite,hole.X,hole.Y,hole.Z,.15,.15,.03,yaw,90.);
            auto tip=[&](int i){
                const double angle=(.46+1.58*i/14.)*UE_DOUBLE_PI;
                return jaw+(u*std::cos(angle)+v*std::sin(angle))*.313;
            };
            for(int i=0;i<14;++i)stroke(tip(i),tip(i+1),.165);
        }
        lighting.add(centre-FVector(0.,0.,1.43),ServiceLED,118.f,12.f,1.24f,false);
    }
}
