#pragma once

#include <algorithm>
#include <cmath>

namespace jd {
struct TractionControl {
    bool enabled=false;
    double reduction=0.;

    double driveScale(int gear,double throttle,double groundSpeed,double frontDrive,double lateralSlip,
                      double turningAcceleration,
                      const double (&slip)[4],const double (&wheelOmega)[4],const double (&load)[4],double dt){
        if(!enabled || throttle<=.02){
            integral=reduction=0.;
            return 1.;
        }
        if(dt<=0.)return 1.-reduction;

        // Measure overspeed in the selected drive direction. Fade in the
        // signal over the first rad/s of wheel rotation, including in reverse.
        const int direction=gear<0?-1:1;
        double loadedSlip=0.,totalLoad=0.,drivenLoad=0.,wheelSlip[4]{};
        const double referenceLoad=(load[0]+load[1]+load[2]+load[3])*.125+1.e-9;
        for(int i=0;i<4;++i){
            const double share=i<2?frontDrive:1.-frontDrive;
            if(share==0.)continue;
            const double weight=share*load[i];
            const double rolling=blend(direction*wheelOmega[i]);
            totalLoad+=weight;
            drivenLoad+=weight*rolling;
            const double overspeed=positive(direction*slip[i],.01)*rolling;
            loadedSlip+=weight*overspeed;
            wheelSlip[i]=overspeed*bounded(load[i]/referenceLoad,1.,.04);
        }
        // A lifted axle or wheels rolling against the selected gear should
        // not retain a torque cut. The gates reach zero with zero slope.
        const double active=blend((throttle-.02)/.04)*blend(drivenLoad/referenceLoad);
        if(active==0.){
            integral=reduction=0.;
            return 1.;
        }
        const double peakSlip=peak(peak(wheelSlip[0],wheelSlip[1]),peak(wheelSlip[2],wheelSlip[3]));
        const double rolling=blend(groundSpeed/6.);
        const double launch=1.-rolling;
        const double fast=blend((groundSpeed-8.)/19.);
        // Keep a little slip in powered turns. At speed, lateral slip alone
        // does not earn the turn allowance if the rack is near straight.
        const double corner=blend((lateralSlip-.025)/.085)*std::lerp(1.,blend((turningAcceleration-1.5)/3.),fast);
        const double target=std::lerp(.20+.16*launch,.08,fast)+std::lerp(.075,.035,fast)*corner;
        // Blend the two reasons for watching the worst loaded wheel without
        // switching slopes where the speed and overspin curves cross.
        const double excess=blend((peakSlip-.28-.48*launch)/.28)*blend((groundSpeed-2.5)/4.);
        const double authority=std::lerp(fast,1.,excess);
        const double maxTrim=std::lerp(.78-.16*corner,.94-.08*corner,authority);
        const double measured=std::lerp(loadedSlip/totalLoad,peakSlip,authority);
        const double error=measured-target;

        // Near rest, a small difference in tread speed produces a large
        // slip ratio. Use lower gains and less actuator lag to avoid
        // overshooting and repeatedly cutting and restoring launch torque.
        const double gain=blend((groundSpeed-2.)/4.);
        const double kp=std::lerp(.32,std::lerp(1.8,4.6,fast),gain);
        const double kiRoad=std::lerp(4.,std::lerp(6.,20.,fast),blend(error/.002));
        const double ki=std::lerp(.4,kiRoad,gain);
        integral=active*bounded(integral+dt*ki*error,.9*maxTrim,.002);
        const double trim=bounded(integral+kp*error,maxTrim,.025);
        const double delta=trim-reduction;
        const double release=std::lerp(.085,.14,fast),attack=std::lerp(.044,.018,fast);
        const double response=std::lerp(.014,std::lerp(release,attack,blend(delta/.005)),gain);
        const double step=delta*(-std::expm1(-dt/response));
        // Soft rate limit for high-torque launches. Fade it out by 6 m/s.
        const double range=14.*dt;
        reduction=active*(reduction+std::lerp(range*std::tanh(step/range),step,rolling));
        return 1.-reduction;
    }

private:
    static double blend(double x){
        x=std::clamp(x,0.,1.);
        return x*x*(3.-2.*x);
    }
    // C1 positive part, exactly linear beyond the shoulder. Both shoulders
    // of bounded() meet in the linear region (width < cap/2).
    static double positive(double x,double width){
        const double t=std::clamp(x/width,0.,1.);
        return x*t*(2.-t);
    }
    static double bounded(double x,double cap,double width){
        return x<.5*cap?positive(x,width):cap-positive(cap-x,width);
    }
    static double peak(double a,double b){
        return .5*(a+b+positive(std::abs(a-b),.002));
    }
    double integral=0.;
};
}
