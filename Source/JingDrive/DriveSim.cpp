#include "DriveSim.h"
#include "StabilityControl.h"
#include <algorithm>
#include <cmath>

namespace jd {
namespace {
constexpr double gravity=9.80665;
constexpr double toRPM=9.549296586;
constexpr Chassis cars[]={
// kg, wheelbase/track/radius/CG (m), front mass & drive fractions, gyration radius.
// Nm @ rpm, kW @ rpm, limiter rpm, turbo time, final drive, gears, count.
// Diff coupling Nms, friction, spring N/m, damper Ns/m, roll stiffness Nm/rad,
// front roll share, brake share, CdA and downward ClA (m²).
{"BMW M3 GTR E46",1350,2.731,1.600,.331,.458,.512,0,1.24,
 365,5000,258,7250,7900,0,3.62,{4.23,2.53,1.67,1.23,1,.83},6,
 16,1.13,43500,3700,27500,.56,.67,.622,.24},
{"Nissan Skyline GT-R R34",1560,2.665,1.49,.326,.504,.566,.31,1.26,
 392,4400,206,6800,8000,.34,3.545,{3.827,2.36,1.685,1.312,1,.793},6,
 18,1.04,39500,3550,23500,.59,.69,.73,.12},
{"Porsche 911 Turbo 930",1195,2.271,1.448,.318,.457,.398,0,1.14,
 343,4000,191.2,5500,6800,.62,4.222,{2.25,1.304,.893,.656},4,
 13,1.023,35500,3020,19000,.495,.61,.718,.07},
{"Mazda RX-7 FD",1270,2.425,1.46,.314,.446,.506,0,1.102,
 294,5000,190,6500,8000,.24,4.10,{3.483,2.015,1.391,1,.719},5,
 11,1.018,33500,3210,18000,.54,.689,.59,.04},
{"Toyota Supra A80",1570,2.55,1.52,.326,.489,.535,0,1.26,
 427,4000,239,5600,6900,.355,3.133,{3.827,2.36,1.685,1.312,1,.793},6,
 15,1.035,36500,3500,21150,.576,.694,.66,.12},
{"Honda NSX NA1",1350,2.53,1.521,.316,.423,.429,0,1.071,
 294,5400,206,7300,8000,0,4.062,{3.071,1.727,1.23,.967,.771},5,
 12,1.046,33500,3070,18800,.49,.625,.57,.07},
{"Mazda MX-5 NA",1040,2.265,1.425,.293,.453,.513,0,1.03,
 149,5000,95.45,6500,7000,0,4.10,{3.136,1.888,1.33,1,.814},5,
 8,1.026,27500,2510,15200,.56,.677,.658,.02},
{"Ford Mustang GT 1967",1490,2.743,1.486,.334,.556,.559,0,1.34,
 520,3200,239,4800,5500,0,3.25,{2.32,1.69,1.29,1},4,
 13,.978,30500,2720,14600,.59,.704,.896,0},
{"Audi R8 V10 quattro",1635,2.65,1.619,.344,.447,.434,.27,1.154,
 560,6500,449,8250,8700,0,3.59,{3.133,2.588,1.88,1.14,.898,.884,.653},7,
 20,1.182,54200,4320,31300,.50,.62,.735,.33},
{"Honda Civic Type R FK8",1380,2.70,1.59,.332,.512,.611,1,1.208,
 400,2500,235,6500,7000,.176,4.111,{3.625,2.115,1.529,1.125,.911,.734},6,
 14,1.135,40750,3610,26300,.565,.713,.738,.143},
{"Dodge Challenger SRT Demon",1940,2.951,1.672,.36,.544,.565,0,1.401,
 972,4500,602.5,6300,6500,0,3.09,{4.71,3.14,2.1,1.67,1.29,1,.84,.67},8,
 // The Demon's larger front tyres reach the arch liner sooner.
 25,1.179,38400,3500,20100,.59,.69,.932,.045,steering::parallelLock},
{"Lotus Elise S2",860,2.30,1.48,.303,.412,.396,0,.971,
 168,4500,90,5500,6900,0,3.938,{2.923,1.75,1.308,1.033,.848},5,
 7,1.111,33250,2530,15000,.484,.606,.59,.125}
};

double saturate(double a){return std::clamp(a,0.,1.);}
double smooth(double a){a=saturate(a);return a*a*(3.-2.*a);}
double approach(double a,double b,double d){return a+std::clamp(b-a,-d,d);}

// Compact C1 shoulders. A capped circuit never exceeds either pressure.
double lowerPressure(double a,double b,double width){
    const double shoulder=std::max(0.,width-std::abs(a-b));
    return std::min(a,b)-shoulder*shoulder/(4.*width);
}
double positivePressure(double x,double width){
    const double t=saturate(x/width);
    return x*t*(2.-t);
}

double torqueAt(const Chassis& c,double revs){
    double low=c.peakTorque*(c.spool>0?.58:.67);
    if(revs<c.torqueRPM)
        return low+(c.peakTorque-low)*smooth(revs/c.torqueRPM);
    double end=c.powerKW*1000.*toRPM/c.powerRPM;
    if(revs<c.powerRPM){
        double torque=c.peakTorque+(end-c.peakTorque)*(revs-c.torqueRPM)/(c.powerRPM-c.torqueRPM);
        return std::min(torque,c.powerKW*1000.*toRPM/revs);
    }
    return end*(1.-.19*saturate((revs-c.powerRPM)/(c.redline-c.powerRPM)));
}
}
int Sim::count(){return int(sizeof(cars)/sizeof(cars[0]));}
const Chassis& Sim::spec(int index){return cars[std::clamp(index,0,count()-1)];}

void Sim::reset(double px,double py,double heading,int index){
    *this=Sim{};
    x=px; y=py; yaw=heading;
    car=std::clamp(index,0,count()-1); setup=spec(car);
    if(car==2)damage.layout=Damage::Layout::Rear;
    if(car==5 || car==8 || car==11)damage.layout=Damage::Layout::Mid;
    for(int i=0;i<4;++i)
        load[i]=.5*setup.mass*gravity*(i<2?setup.frontWeight:1.-setup.frontWeight);
}

void Sim::step(Input in,double dt){
    if(dt<=0)return;
    const double frontLateralSpeed=v+r*setup.wheelbase*(1.-setup.frontWeight);
    const double slide=SteeringInput::rearSlide(rearSlip,.5*(slip[2]+slip[3]));
    const double tap=steeringKeys.update(in.steer,in.gamepad,dt,slide);
    const auto steering=SteeringInput::sample(u,v,frontLateralSpeed,in.steer,in.gamepad,
        tap,setup.maxSteer,steeringKeys.correction());
    steerLimit=steering.limit;
    const double gas=gasKey.update(in.throttle,in.keyboardThrottle,
        (in.throttle==0. && (in.brake>0. || in.handbrake>0.)) || in.reverse,dt);
    stepControls({gas,in.brake,steering.rack,in.handbrake,in.reverse},dt);
}

void Sim::stepControls(Controls in,double dt){
    if(dt<=0)return;
    const Chassis& c=setup;
    steer=std::clamp(in.rack,-c.maxSteer,c.maxSteer);
    const double speed=std::abs(u);
    const double groundSpeed=std::hypot(u,v);
    const int direction=in.reverse?-1:1;
    if(gear*direction<0 && (in.reverse || in.throttle>0.)){
        gear=direction;
        shift=groundSpeed>=.25?.106:0.;
    }
    const double pedal=saturate(in.brake);
    handbrake=saturate(in.handbrake);
    throttle=saturate(in.throttle);
    brake=pedal;
    // The pedal acts immediately. A master cylinder needs 40 ms to move
    // through its full stroke. Invert the cubic pressure curve to preserve
    // every steady pedal fraction, and vent on release in the same step.
    const double targetTravel=brake==0. || brake==1.?brake:.5-std::sin(std::asin(1.-2.*brake)/3.);
    const double advanceTravel=dt/.040;
    masterTravel=lowerPressure(targetTravel,masterTravel+advanceTravel,.2*advanceTravel);
    const double linePressure=smooth(masterTravel);
    damage.advance(dt,throttle,rpm/c.redline,speed);

    // Estimate clutch speed from the driven wheels and allow slip at launch.
    shift=std::max(0.,shift-dt);
    auto wheelRev=[&](){return std::abs((omega[0]+omega[1])*c.frontDrive+(omega[2]+omega[3])*(1.-c.frontDrive))*.5*toRPM*c.finalDrive;};
    double wheelRate=wheelRev();
    // The parking brake disconnects the rear driveline. Its slowed hubs
    // do not represent road speed for the automatic.
    // Free the rear axle quickly and take up the clutch progressively
    // on release. The front drive of FWD/AWD cars remains coupled.
    rearClutch=approach(rearClutch,1.-handbrake,dt/(handbrake>1.-rearClutch?.025:.16));
    if(gear>0 && shift<=0 && (c.frontDrive==1. || rearClutch==1.)){
        const double roadRate=speed/c.radius*toRPM*c.finalDrive;
        // A part lift usually lowers the automatic's shift point. With
        // driven-wheel spin and lateral load that could cause a torque
        // interruption mid-corner. Retain the high-load shift point until
        // grip returns. During countersteer lateral acceleration can cross
        // zero before the yaw rate falls. Check both, still requiring driven
        // wheel overspeed and rear slip. Road speed and rev limits still apply.
        const double overspeed=(wheelRate-roadRate)/std::hypot(roadRate,100.);
        const double loaded=smooth((std::abs(rearSlip)-.075)/.115)*
            smooth((overspeed-.04)/.08)*smooth((std::hypot(ay,u*r)-1.5)/2.5);
        const double threshold=std::lerp(.58+.378*throttle,.958,loaded)*c.redline;
        if(gear<c.gearCount && wheelRate*c.gears[gear-1]>threshold &&
           roadRate*c.gears[gear-1]>.89*threshold && speed>4.){
            ++gear;shift=c.gearCount>6?.077:.167;
        }else if(gear>1 && wheelRate*c.gears[gear-2] < (.395+.22*throttle)*c.redline){
            --gear;shift=.106;
        }
    }
    double ratio=gear<0?-3.5:c.gears[gear-1];
    double engineRev=wheelRate*std::abs(ratio);
    const double clutchRev=900.+throttle*2200.;
    rpm=approach(rpm,std::clamp(std::max(clutchRev,engineRev),900.,c.redline),dt*19600.);
    boost+=(throttle-boost)*dt/(dt+c.spool);
    double engine=torqueAt(c,rpm)*throttle*(c.spool>0?.61+.39*boost:1.);
    engine*=damage.power;
    const double gearing=ratio*c.finalDrive*(c.frontDrive>0 && c.frontDrive<1?.864:.906);
    const double slewNm=c.peakTorque*std::abs(gearing)*19.;
    if(shift>0 || engineRev>c.redline)engine=0;
    // Finite response of the clutch and driveline. Torque falls and
    // rebuilds over multiple wheel solves when shifting or on fuel cut.
    const double turningAcceleration=u*u*std::abs(std::tan(steer))/c.wheelbase;
    const double driveScale=tc.driveScale(gear,throttle,groundSpeed,c.frontDrive,frontSlip,rearSlip,
        turningAcceleration,slip,omega,load,dt,handbrake,surfaceGrip);
    const double requestNm=engine*gearing*driveScale;
    shaftNm=approach(shaftNm,requestNm,slewNm*dt);
    const double drive=shaftNm;
    double coast=(1.-throttle)*(.034+.055*rpm/c.redline)*c.peakTorque*std::abs(ratio)*c.finalDrive*smooth(speed/5.);
    const double slope=std::clamp(grade,-.5,.5);
    const double weight=c.mass*gravity*std::sqrt(1.-slope*slope);
    const double dynamicPressure=.6125*(u*u+v*v);
    const double normal=weight+dynamicPressure*c.downArea;
    // Direct transfer through hubs and suspension links plus sprung-body
    // pitch and roll. Only contact forces below the CG cause this pitch
    // moment. Gravity through the CG and centre-height drag do not.
    const double pitchK=c.spring*c.wheelbase*c.wheelbase;
    const double rollK=c.spring*c.track*c.track+c.antiRoll;
    const double pitchD=c.damper*c.wheelbase*c.wheelbase;
    const double rollD=c.damper*c.track*c.track;
    const double pitchMoment=(c.mass*ax+.6125*c.dragArea*u*speed)*c.cgHeight;
    const double rollMoment=c.mass*ay*c.cgHeight;
    constexpr double pitchDirect=.14,rollDirect=.22;
    pitchRate+=dt*((1.-pitchDirect)*pitchMoment-pitchK*pitch-pitchD*pitchRate)/(c.mass*c.yawK*c.yawK);
    rollRate+=dt*((1.-rollDirect)*rollMoment-rollK*roll-rollD*rollRate)/(c.mass*.51);
    pitch+=pitchRate*dt;
    roll+=rollRate*dt;
    const double pitchLoad=(pitchDirect*pitchMoment+pitchK*pitch+pitchD*pitchRate)/c.wheelbase;
    const double frontN=std::clamp(weight*c.frontWeight+dynamicPressure*c.downArea*.41-pitchLoad,0.,normal);
    const double elasticRoll=(rollK*roll+rollD*rollRate)/c.track;
    const double directRoll=rollDirect*rollMoment/c.track;
    // If an inside wheel lifts, carry the residual roll moment through the
    // other axle. Never create vertical force by clamping a single corner.
    const double rollLoad=std::clamp(directRoll+elasticRoll,-normal*.5,normal*.5);
    const double rearN=normal-frontN;
    const double minFront=std::max(-.5*frontN,rollLoad-.5*rearN);
    const double maxFront=std::max(minFront,std::min(.5*frontN,rollLoad+.5*rearN));
    const double frontRoll=std::clamp(elasticRoll*c.frontRoll+directRoll*c.frontWeight,minFront,maxFront);
    double forceX=-.6125*c.dragArea*u*speed-c.mass*(.013*gravity*std::tanh(u*3.)+gravity*slope);
    double forceY=0, moment=0;
    // On overrun, an unloaded driveline lets the rolling rear tyres
    // recover lateral grip. Require both low drive demand and low shaft
    // torque so a shift or rev cut under power cannot mimic a lift.
    // Only the part of rear lateral speed beyond the CG's sweep matters.
    const double rearSweep=std::hypot(v-r*c.wheelbase*c.frontWeight,.15)-std::hypot(v,.15);
    const double rated=std::max(1.,c.peakTorque*std::abs(gearing));
    const double overrun=smooth((coast-std::hypot(drive,throttle*rated))/(.045*rated));
    const double rearRecovery=(1.-c.frontDrive)*overrun*smooth((rearSweep-.07)/.36)*
        (1.-smooth((std::abs(rearSlip)-.79)/.2));
    double link[2]={std::clamp((omega[0]-omega[1])*c.diff,-330.,330.),
                    std::clamp((omega[2]-omega[3])*c.diff,-330.,330.)};
    const auto wheelSteer=[&](int i,double dy){
        const double delta=i<2?steering::wheelAngle(steer,c.wheelbase,dy):0.;
        return delta*damage.steering[i]+damage.toe[i];
    };
    const auto correction=StabilityControl::plan(*this,gravity);
    int escWheel=-1;
    double escArm=0.;
    if(correction.moment!=0.){
        // Brake a front wheel to check excess yaw, or a rear wheel to help
        // a saturated front axle. Use the actual direction of brake force
        // at the contact patch, including steering and backwards travel.
        const int first=correction.front?0:2;
        const double dx=c.wheelbase*((correction.front?1.:0.)-c.frontWeight);
        double best=0.;
        for(int i=first;i<first+2;++i){
            const double side=i==first?-1.:1.;
            const double dy=side*c.track*.5;
            const double delta=wheelSteer(i,dy);
            const double cs=std::cos(delta),sn=std::sin(delta);
            const double along=(u-r*dy)*cs+(v+r*dx)*sn;
            const double arm=std::copysign(1.,along)*(dy*cs-dx*sn);
            const double normalLoad=correction.front ? frontN*.5-side*frontRoll
                : rearN*.5-side*(rollLoad-frontRoll);
            const double leverage=normalLoad*std::abs(arm);
            if(std::abs(along)>2. && std::abs(arm)>.12 && arm*correction.moment>0. && leverage>best){
                escWheel=i;
                escArm=std::abs(arm);
                best=leverage;
            }
        }
    }
    double reserve[4]{}, wheelCos[4]{}, wheelSin[4]{};
    for(int i=0;i<4;++i){
        bool front=i<2;
        double side=(i%2==0?-1.:1.);
        double dx=c.wheelbase*((front?1.:0.)-c.frontWeight);
        double dy=side*c.track*.5;
        double staticLoad=(front?c.frontWeight:1.-c.frontWeight)*weight;
        const double axle=front?frontN:rearN;
        const double transfer=front?frontRoll:rollLoad-frontRoll;
        load[i]=std::max(0.,axle*.5-side*transfer);
        travel[i]=std::clamp((load[i]-.5*staticLoad)/c.spring,-.072,.072);
        double delta=wheelSteer(i,dy);
        double cs=std::cos(delta), sn=std::sin(delta);
        double along=(u-r*dy)*cs+(v+r*dx)*sn;
        double across=(v+r*dx)*cs-(u-r*dy)*sn;
        double regular=std::sqrt(along*along+2.25);
        angle[i]=-std::atan2(across,regular);
        // Tyre relaxation length models the delay between steering and the
        // lateral contact force. Decay to the low-speed regularised angle
        // even at rest instead of retaining lateral shear indefinitely.
        const double loadRatio=load[i]/std::max(1.,.5*staticLoad);
        // A nearly stopped contact patch cannot carry a rolling tyre's
        // lateral deformation over the same distance as a loaded patch at speed.
        const double lowSpeedLength=.12+.88*smooth((regular-1.5)/5.5);
        const double relaxation=(front?.21:.24)*std::clamp(loadRatio,.6,1.6)*lowSpeedLength;
        // A fully sliding patch sheds stored lateral deformation faster
        // than a rolling patch. Keep the normal relaxation length for
        // small changes, including steady slip at any wheel angle.
        const double shear=std::max(0.,std::abs(angle[i]-treadAngle[i])-.55);
        const double advance=regular*dt*(1.+shear*shear*18.);
        treadAngle[i]+=(angle[i]-treadAngle[i])*advance/(relaxation+advance);
        const double peakAngle=(front?.123:.104)*std::clamp(1.+.11*(loadRatio-1.),.8,1.18);
        // At large angles the small-angle approximation underestimates
        // lateral slip compared to longitudinal wheelspin. Blend to the
        // lateral / rolling speed ratio in the same friction budget.
        const double scrub=smooth((std::abs(treadAngle[i])-.54)/.25);
        const double normY=std::lerp(treadAngle[i],std::tan(treadAngle[i]),scrub)/peakAngle;
        double limit=load[i]*c.mu*std::clamp(surfaceGrip,.12,1.6)
                    *std::clamp(1.-.092*(load[i]/3500.-1.),.75,1.10);
        limit*=damage.grip[i];
        double share=(front?c.frontDrive:1.-c.frontDrive)*.5;
        const double clutch=front?1.:smooth(rearClutch);
        double torque=drive*share*clutch+side*link[i/2]*(share>0?1.:0.);
        const double invInertia=1./(1.34+share*std::abs(ratio)*1.40);
        // Peak straight-line braking grip, fading under combined or locked
        // slip. Use the last contact state for the drop past the peak. The
        // full-pressure implicit solve then has a single, monotone branch.
        // Powered overspeed and unbraked tyres keep their normal response.
        const double service=smooth(linePressure/.65)*smooth(1.-along/regular*slip[i]/.06);
        double slipReference=regular;
        if(service>0.){
            const double straight=1.-smooth((std::abs(normY)-.35)/.75);
            const double combined=std::hypot(slip[i],.115*normY);
            const double sliding=std::lerp(1.,smooth((combined-.12)/.38),smooth((std::abs(along)-2.5)/3.));
            // Dry tyre peak under braking. Taper the extra bite between
            // 16 and 27 m/s at the contact patch. Combined slip, lockup
            // and the walking-speed fade still use the same grip budget.
            const double dry=smooth((surfaceGrip-.64)/.36);
            const double peak=.10+.055*dry*(1.-smooth((std::abs(along)-16.)/11.));
            limit*=std::lerp(1.,std::lerp(1.+peak*straight,.82,sliding),service);
            // At walking pace the patch unloads progressively as the hubs
            // stop. Widen the longitudinal slip denominator at that end only.
            const double creep=106.*std::hypot(along,.002)*(1.-smooth(std::abs(along)/2.6));
            slipReference=std::sqrt(along*along+2.25+service*creep);
        }
        // Reduce the post-peak drop, never the shared friction limit.
        // Keep the previous contact state fixed during the wheel solve.
        const double recover=front?0.:.18*rearRecovery*smooth((std::abs(treadAngle[i])-.11)/.13)*
            (1.-smooth((std::abs(slip[i])-.08)/.18));
        auto grip=[&](double sx){
            const double z2=sx*sx+normY*normY;
            if(z2<1.)return limit*(2./(1.+z2));
            const double slide=.82+recover+(.18-recover)/z2;
            if(service==0.)return limit*(slide/std::sqrt(z2));
            const double falloff=(1.-service)*smooth((z2-1.)/(.1*service));
            return limit*std::lerp(1.,slide,falloff)/std::sqrt(z2);
        };
        const double maxPressure=(front?c.brakeBias:1.-c.brakeBias)*c.mass*gravity*.77*c.radius*damage.brakes[i];
        const double requested=linePressure*maxPressure;
        const double coastNm=coast*share*clutch;
        const double parkingBrake=front?0.:2700.*handbrake;
        const auto rollingBrakeLimit=[&](double slipTarget){
            const double dir=std::copysign(1.,along);
            const double wheelTarget=(std::abs(along)-slipReference*slipTarget)/c.radius;
            const double reaction=c.radius*grip(slipTarget/.115)*slipTarget/.115;
            return (dir*omega[i]-wheelTarget)/(invInertia*dt)+dir*torque+reaction;
        };
        double commanded=requested;
        if(absEnabled && requested>0. && std::abs(along)>.8){
            // Estimate the service pressure the wheel can carry without
            // exceeding its combined-slip target. Refill gradually after a
            // release, and restore direct braking as the wheel nears rest.
            const double slipTarget=.111*std::sqrt(.35+positivePressure(.65-normY*normY,.03));
            const double serviceLimit=rollingBrakeLimit(slipTarget)-coastNm-parkingBrake;
            const double refill=std::lerp(2.*maxPressure,brakeNm[i]+16.*maxPressure*dt,
                smooth(absReleaseNm[i]/(.01*maxPressure)));
            const double shoulder=.01*requested;
            const double cap=lowerPressure(serviceLimit,refill,shoulder);
            const double pressure=positivePressure(lowerPressure(requested,cap,shoulder),shoulder);
            commanded=std::lerp(requested,pressure,smooth((std::abs(along)-.8)/1.8));
        }
        absReleaseNm[i]=requested-commanded;
        brakeNm[i]=commanded;
        double escTorque=0.;
        if(i==escWheel && absReleaseNm[i]==0.){
            // Reserve the driver's requested pressure first so ESC cannot
            // refill a circuit while ABS is opening its release valve.
            const double slipTarget=.10*std::sqrt(std::max(.20,1.-normY*normY));
            const double rollingLimit=rollingBrakeLimit(slipTarget);
            const double spare=std::max(0.,std::min(maxPressure,rollingLimit-coastNm-parkingBrake)-brake*maxPressure);
            escTorque=std::min({spare,.60*maxPressure,std::abs(correction.moment)*c.radius/escArm,
                escBrakeNm[i]+22.*maxPressure*dt});
        }
        escBrakeNm[i]=escTorque;
        // Brake only the spinning driven wheel. Never stack this circuit
        // with a pedal, handbrake, ABS release or stability correction.
        double tractionTorque=0.;
        if(tc.brakeDemand[i]>0. && direction*omega[i]>0. && direction*torque>0. &&
           brake==0. && handbrake==0. && escTorque==0. && absReleaseNm[i]==0.){
            const double cap=std::min(.22*maxPressure,.7*std::abs(torque));
            const double spare=std::max(0.,rollingBrakeLimit(.115)-coastNm);
            tractionTorque=std::min({cap*tc.brakeDemand[i],spare,tcBrakeNm[i]+dt*maxPressure*3.});
        }
        tcBrakeNm[i]=tractionTorque;
        const double braking=commanded+coastNm+parkingBrake+escTorque+tractionTorque;
        // Solve wheel spin implicitly. Brake impulse can reach zero but cannot reverse a wheel.
        // The same reaction impulse is sent to wheel and chassis. Avoids low-speed wheel chatter.
        auto angular=[&](double fx){
            return approach(omega[i]+(torque-fx*c.radius)*dt*invInertia,0.,braking*dt*invInertia);
        };
        double lo=-limit,hi=limit;
        for(int iter=0;iter<18;++iter){
            double trial=.5*(lo+hi);
            double sx=(angular(trial)*c.radius-along)/(.115*slipReference);
            if(grip(sx)*sx>trial)lo=trial;else hi=trial;
        }
        double fx=.5*(lo+hi);
        if(std::abs(fx)<.1)fx=0.;
        omega[i]=angular(fx);
        spin[i]+=dt*omega[i];
        slip[i]=(omega[i]*c.radius-along)/slipReference;
        double fy=normY*grip(slip[i]/.115);
        double bx=fx*cs-fy*sn,by=fy*cs+fx*sn;
        driveNm[i]=torque;
        tireN[i]=fx;
        lateralN[i]=fy;frictionN[i]=limit;
        forceX+=bx;forceY+=by;moment+=by*dx-bx*dy;
        // A stationary tyre with a locked hub can carry static shear even
        // though the slip velocity is zero. Keep both the friction-circle
        // reserve and the available holding torque in the calculation.
        if((brake>.05 || parkingBrake>0.) && std::abs(omega[i])<1e-6 && std::abs(along)<.45){
            const double tireReserve=std::sqrt(std::max(0.,limit*limit-by*by))-std::abs(bx);
            const double hubReserve=(braking-std::abs(torque-fx*c.radius))/c.radius;
            // While still rolling, reserve just the force needed to hold
            // the grade. Applying the entire spare impulse here causes a
            // second deceleration spike at the end of a stop.
            const double available=std::max(0.,std::min(tireReserve,hubReserve));
            // The handbrake alone must carry the entire grade at the rear.
            // Blend back to axle shares when the service brakes take over.
            const double parkingShare=parkingBrake/std::max(1.,braking);
            const double holdLoad=std::lerp(staticLoad,c.mass*gravity,parkingShare);
            const double hold=std::min(available,.5*holdLoad*std::abs(slope));
            reserve[i]=std::lerp(available,hold*(1.-smooth(std::abs(along)/.45)),smooth(std::abs(along)/.0006));
            wheelCos[i]=cs;
            wheelSin[i]=sn;
        }
    }
    // Equal left/right static impulses do not add a yaw moment. Above this
    // bound the car creeps, e.g. when rear thrust exceeds front adhesion.
    for(int i:{0,2}){
        const double available=std::min(reserve[i],reserve[i+1]);
        const double reaction=std::clamp(-.5*(forceX+c.mass*u/dt),-available,available);
        forceX+=2.*reaction;
        for(int wheel=i;wheel<i+2;++wheel){
            tireN[wheel]+=reaction*wheelCos[wheel];
            lateralN[wheel]-=reaction*wheelSin[wheel];
        }
    }
    frontSlip=.5*(angle[0]+angle[1]);
    rearSlip=.5*(angle[2]+angle[3]);
    ax=forceX/c.mass+gravity*slope;
    ay=forceY/c.mass;
    r+=dt*moment/(c.mass*c.yawK*c.yawK);
    double du=u+dt*forceX/c.mass, dv=v+dt*ay;
    double rotation=r*dt;
    u=du*std::cos(rotation)+dv*std::sin(rotation);
    v=dv*std::cos(rotation)-du*std::sin(rotation);
    const double rimSpeed=c.radius*std::max({std::abs(omega[0]),std::abs(omega[1]),std::abs(omega[2]),std::abs(omega[3])});
    const double restThreshold=std::lerp(.045,.0005,smooth(std::max(brake,handbrake)/.08));
    // Even a small excess over the rear grip or cable torque must accumulate
    // downhill speed. Only settle a parked car after the impulse stopped it.
    const bool held=handbrake==0. || std::abs(du)<1e-9;
    if(held && rimSpeed<.12 && std::abs(u)+std::abs(v)+std::abs(r)<restThreshold &&
       (brake>.08 || handbrake>.1 || (throttle<.005 && std::abs(grade)<.012))){
        u=v=r=0;
        for(double& w:omega)w=0;
    }
    beta=std::atan2(v,std::max(1.5,std::abs(u)));
    yaw+=rotation;
    x+=dt*(u*std::cos(yaw)-v*std::sin(yaw));
    y+=dt*(u*std::sin(yaw)+v*std::cos(yaw));
}
}
