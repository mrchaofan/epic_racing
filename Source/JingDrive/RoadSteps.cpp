#include "RoadSteps.h"
#include "CityScale.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace jd {
double RoadStep::support(Node centre,double radius) const {
    const double dx=std::max(0.,std::abs(centre.x-x)-width*.5);
    const double dy=std::max(0.,std::abs(centre.y-y)-depth*.5);
    const double distance2=dx*dx+dy*dy;
    if(distance2==0.)return top;
    const double reach2=radius*radius-std::max(0.,radius-top)*std::max(0.,radius-top);
    if(distance2>=reach2)return 0.;
    return std::max(0.,top+std::sqrt(radius*radius-distance2)-radius);
}

std::array<RoadStep,5> pavementSteps(const Block& p) {
    const double apron=p.oldTown ? 1.:3.75;
    const double x=(p.left+p.right)*.5,y=(p.top+p.bottom)*.5;
    const double w=p.right-p.left+2.*apron,d=p.bottom-p.top+2.*apron;
    const double lip=.047+.5*kerbHeight;
    return {{{x,y,w,d,.089},{x-w*.5,y,kerbWidth,d,lip},{x+w*.5,y,kerbWidth,d,lip},
             {x,y-d*.5,w,kerbWidth,lip},{x,y+d*.5,w,kerbWidth,lip}}};
}

RoadStep parkingStop(Node court,int side,int row) {
    return {court.x+side*16.13,court.y+row*8.,.216,1.73,.059+.5*stopHeight};
}

RoadStep artPavement(int column,int row){
    const double left=artX[column]+6.,right=artX[column+1]-6.;
    const double top=artY[row]+6.,bottom=artY[row+1]-6.;
    return {.5*(left+right),.5*(top+bottom),right-left,bottom-top,.125};
}

namespace {
struct StepMap {
    static constexpr double cell=32.,xmin=-896.,ymin=-1440.,padding=.40;
    static constexpr int columns=61,rows=57;
    std::array<std::vector<RoadStep>,columns*rows> tiles;
    static int column(double x) {return int(std::floor((x-xmin)/cell));}
    static int row(double y) {return int(std::floor((y-ymin)/cell));}
    void add(RoadStep step){
        const int left=column(step.x-.5*step.width-padding),right=column(step.x+.5*step.width+padding);
        const int top=row(step.y-.5*step.depth-padding),bottom=row(step.y+.5*step.depth+padding);
        for(int j=std::max(0,top);j<=std::min(rows-1,bottom);++j)
            for(int i=std::max(0,left);i<=std::min(columns-1,right);++i)tiles[j*columns+i].push_back(step);
    }
    StepMap(){
        for(const auto& p:blocks())for(auto step:pavementSteps(buildablePlot(p)))add(step);
        for(int i=0;i<3;++i)for(int j=0;j<4;++j)add(artPavement(i,j));
        for(int i:{0,1})for(int side:{-1,1})for(int row:{-1,1})add(parkingStop(nodes()[meet(i)],side,row));
    }
};
}

double stepSupport(Node centre,double radius) {
    const int i=StepMap::column(centre.x),j=StepMap::row(centre.y);
    if(i<0 || i>=StepMap::columns || j<0 || j>=StepMap::rows)return 0.;
    static const StepMap map;
    double support=0.;
    for(const auto& step:map.tiles[j*StepMap::columns+i])support=std::max(support,step.support(centre,radius));
    return support;
}

WheelSteps wheelSteps(const Chassis& spec,Node centre,double yaw){
    const double f=std::cos(yaw),s=std::sin(yaw);
    WheelSteps support{};
    for(int i=0;i<4;++i){
        const double x=(i<2?.5:-.5)*spec.wheelbase,y=(i%2?.5:-.5)*spec.track;
        support[i]=stepSupport({centre.x+x*f-y*s,centre.y+x*s+y*f},spec.radius);
    }
    return support;
}

StepRide stepPose(const Chassis& c,const WheelSteps& w){
    const double front=w[0]+w[1],rear=w[2]+w[3],left=w[0]+w[2],right=w[1]+w[3];
    return {.25*(front+rear),(front-rear)*.5/c.wheelbase,(left-right)*.5/c.track};
}

void StepSuspension::place(const Chassis& spec,const WheelSteps& support){
    body=stepPose(spec,support);rate={};wheels=support;
}

double StepSuspension::advance(Sim& car,const WheelSteps& support,double dt){
    const auto& c=car.setup;
    const auto target=stepPose(c,support);
    double work=0.;
    for(int i=0;i<4;++i){
        const double rise=support[i]-wheels[i];
        if(rise<=0.)continue;
        const double x=(i<2?.5:-.5)*c.wheelbase,y=(i%2?.5:-.5)*c.track;
        const double compression=support[i]-(body.heave+x*body.pitch-y*body.roll);
        const double compressionSpeed=rise/dt-(rate.heave+x*rate.pitch-y*rate.roll);
        const double load=std::max(0.,car.load[i]+c.spring*compression+c.damper*compressionSpeed);
        const double staticLoad=.5*c.mass*9.80665*(i<2?c.frontWeight:1.-c.frontWeight);
        work+=load*rise;
        if(load>3.8*staticLoad)car.damage.wheelImpact(i,(load-3.8*staticLoad)*rise,c.mass,Damage::Owner::Player);
    }
    // Implicit spring and damper keep the body response stable while leaving
    // the much faster geometric tyre contact at each individual wheel.
    auto spring=[&](double desired,double& value,double& velocity,double stiffness,double damping,double mass){
        const double k=stiffness/mass,b=damping/mass;
        velocity=(velocity+dt*k*(desired-value))/(1.+dt*b+dt*dt*k);
        value+=dt*velocity;
        if(std::abs(value-desired)<.00001 && std::abs(velocity)<.0001){value=desired;velocity=0.;}
    };
    const double wb2=c.wheelbase*c.wheelbase,track2=c.track*c.track;
    spring(target.heave,body.heave,rate.heave,4.*c.spring,4.*c.damper,c.mass);
    spring(target.pitch,body.pitch,rate.pitch,c.spring*wb2,c.damper*wb2,c.mass*c.yawK*c.yawK);
    spring(target.roll,body.roll,rate.roll,c.spring*track2+c.antiRoll,c.damper*track2,c.mass*.51);
    wheels=support;
    return work;
}
}
