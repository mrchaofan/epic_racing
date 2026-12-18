#pragma once

#include <algorithm>
#include <cmath>

namespace jd {
struct TractionControl {
    bool enabled=false;
    double reduction=0.;
    double brakeDemand[4]{}; // Normalised requests, applied by the wheel solver.

    void release(){
        slideAllowance=0.;
        releaseTorque();
    }

    double driveScale(int gear,double throttle,double groundSpeed,double frontDrive,
                      double frontSlip,double rearSlip,double turningAcceleration,
                      const double (&slip)[4],const double (&wheelOmega)[4],const double (&load)[4],
                      double dt,double handbrake=0.,double surfaceGrip=1.){
        if(dt<=0.)return 1.-reduction;
        if(!enabled){
            release();
            return 1.;
        }
        // Time the driver's pedal demand, independent of the input device,
        // rev limiter and automatic shifts. A D/R change starts a new pull.
        const int direction=gear<0?-1:1;
        if(direction!=lastDirection)release();
        lastDirection=direction;
        // A parking-brake slide can start with the accelerator released.
        // Open the sport allowance only when the rear tyres actually slow
        // relative to the road. Keep it while they slide, close on grip.
        const double lock=blend((-.5*direction*(slip[2]+slip[3])-.10)/.25);
        const double parking=blend(handbrake/.5);
        const double trigger=parking*lock*blend((groundSpeed-2.)/3.);
        const double slidingRear=blend((std::abs(rearSlip)-.035)/.085);
        const double settle=1.-slidingRear*blend((groundSpeed-1.)/3.);
        slideAllowance=std::lerp(slideAllowance,1.,-std::expm1(-dt*trigger/.018));
        slideAllowance*=std::exp(-dt*(1.-trigger)*settle/.18);
        if(throttle<=.02){
            releaseTorque();
            return 1.;
        }
        heldSeconds=std::min(.75,heldSeconds+dt);

        // A wheel can cross zero in a single solve during a spin. Widen
        // the directional gate with road speed, staying below normal
        // rolling speed. At launch we still see the first rad/s of spin.
        const double spinRange=15.*blend((groundSpeed-1.)/6.);
        for(double& wheel:brakeDemand)wheel=0.;
        double loadedSlip=0.,totalLoad=0.,drivenLoad=0.,brakingLoad=0.,wheelSlip[4]{};
        const double referenceLoad=(load[0]+load[1]+load[2]+load[3])*.125+1.e-9;
        for(int i=0;i<4;++i){
            const double share=i<2?frontDrive:1.-frontDrive;
            if(share==0.)continue;
            const double weight=share*load[i];
            // Only widen the window for powered slip. During lockup the
            // wheel is slower than the road and the cut should coast down.
            const double driveSlip=direction*slip[i];
            const double rollingRate=1.+spinRange*blend(driveSlip/.25);
            const double rolling=blend(direction*wheelOmega[i]/rollingRate);
            totalLoad+=weight;
            drivenLoad+=weight*rolling;
            brakingLoad+=weight*blend(-driveSlip/.25);
            const double overspeed=positive(driveSlip,.01)*rolling;
            loadedSlip+=weight*overspeed;
            wheelSlip[i]=overspeed*bounded(load[i]/referenceLoad,1.,.04);
        }
        // A lifted axle or wheels rolling against the selected gear should
        // not retain a torque cut. The gates reach zero with zero slope.
        // Use the fraction of driven load rolling in gear during a spin.
        // Under braking, one wheel can lock before its partner. Release
        // the existing cut at the actuator rate while that partner rolls.
        const double axleLoad=std::max(totalLoad,1.e-9);
        const double driving=blend(totalLoad/referenceLoad)*blend(drivenLoad/axleLoad);
        const double active=blend((throttle-.02)/.04)*std::lerp(driving,blend(drivenLoad/referenceLoad),brakingLoad/axleLoad);
        if(active==0.){
            integral=reduction=0.;
            return 1.;
        }
        const double peakSlip=peak(peak(wheelSlip[0],wheelSlip[1]),peak(wheelSlip[2],wheelSlip[3]));
        const double rolling=blend(groundSpeed/6.);
        const double launch=1.-rolling;
        const double fast=blend((groundSpeed-8.)/19.);
        // Keep lateral grip in reserve as cornering demand rises. In
        // normal driving neither full throttle nor turning unlocks a slide.
        const double lateralSlip=peak(std::abs(frontSlip),std::abs(rearSlip));
        const double lateral=blend((lateralSlip-.025)/.085);
        const double corner=std::lerp(lateral,1.,blend((turningAcceleration-1.5)/5.));
        const double demand=blend((throttle-.55)/.40);
        // Blend the slow-corner setting into a smaller rolling allowance.
        // Steering demand can exceed what the road will actually support,
        // especially on a short wheelbase. Don't cut all the way back to
        // the high-speed target just because the rack is near full travel.
        const double slowBend=blend((groundSpeed-4.)/5.)*(1.-blend((groundSpeed-11.5)/4.5));
        const double tight=blend((turningAcceleration-12.)/4.);
        const double dry=blend((surfaceGrip-.64)/.36);
        const double sport=rolling*dry*blend((throttle-.25)/.5)*(1.-blend((groundSpeed-18.)/9.));
        const double turnSlipBudget=std::lerp(.04*sport*(1.-.5*tight),(.095+.005*dry)*demand,slowBend*(1.-tight));
        // As the rear approaches peak lateral slip, keep only a small
        // margin for the faster inside wheel at road speed. Remove it on
        // deep slides and leave handbrake entries to the separate path.
        const double rearReserve=1.-blend((std::abs(rearSlip)-.035)/.073);
        const double margin=.020*sport*blend((groundSpeed-14.)/4.)*(1.-blend((std::abs(rearSlip)-.18)/.08));
        const double allowance=std::lerp(margin,turnSlipBudget,rearReserve)*(1.-parking)*(1.-blend(slideAllowance/.12));
        const double road=std::lerp(.115+.14*launch,.08,fast)+corner*(allowance-.05)-.038*slidingRear*(1.-fast);
        // Extra tread speed in m/s is more useful than a slip ratio near rest.
        const double launchSlip=demand*(1.65+.65*blend(heldSeconds/.75))/std::hypot(groundSpeed,1.5)*
            (1.-blend((groundSpeed-1.)/7.))*(1.-.70*corner);
        const double meanSlip=loadedSlip/totalLoad;
        // Maintain some torque during countersteer, with overspin protection
        // still active. Fade out for front drive and at road speeds.
        const double powerTurn=(1.-frontDrive)*blend((slideAllowance-.12)/.36)*slidingRear*
            (1.-blend((groundSpeed-15.)/8.));
        const double turnSlip=std::lerp(.735,.555,blend((lateralSlip-.19)/.19))+
            2.9*(1.-blend((groundSpeed-2.)/9.));
        const double target=std::lerp(road+launchSlip,turnSlip,powerTurn);
        // Blend the two reasons for watching the worst loaded wheel without
        // switching slopes where the speed and overspin curves cross.
        const double excess=blend((peakSlip-.28-.48*launch)/.28)*blend((groundSpeed-2.5)/4.);
        const double authority=std::lerp(fast,1.,excess);
        const double roadTrim=std::lerp(.78+.15*rolling,.94,authority);
        // Don't let the unloaded inside wheel repeatedly cut most of the
        // drive mid-slide. Restore full authority for runaway wheelspin.
        const double sliding=powerTurn*rolling*(1.-blend((peakSlip-.70)/.40));
        const double maxTrim=std::lerp(roadTrim,.15,sliding);
        // An isolated spinning wheel and two overspeeding wheels need
        // different treatment. Compare contact-patch slip, not raw RPM:
        // the outer wheel naturally rolls faster in a turn. Read all four
        // measurements before solving any wheel to preserve mirror symmetry.
        for(int i=0;i<4;++i){
            const double drive=i<2?frontDrive:1.-frontDrive;
            if(drive==0.)continue;
            const double other=wheelSlip[i^1];
            const double excessSpin=blend((wheelSlip[i]-target-.035)/.16);
            const double split=blend((wheelSlip[i]-other-.10)/.18)*(1.-blend((other-.05)/.08));
            brakeDemand[i]=active*rolling*excessSpin*split*blend(load[i^1]/referenceLoad);
        }
        const double measured=std::lerp(meanSlip,peakSlip,authority);
        const double error=measured-target;

        // Near rest, a small difference in tread speed produces a large
        // slip ratio. Use lower gains and less actuator lag to avoid
        // overshooting and repeatedly cutting and restoring launch torque.
        const double gain=blend((groundSpeed-2.)/4.);
        const double kp=std::lerp(.26,std::lerp(3.6,4.6,fast),gain);
        const double kiRoad=std::lerp(4.,std::lerp(6.,20.,fast),blend(error/.002));
        const double ki=std::lerp(.4,kiRoad,gain);
        integral=active*bounded(integral+dt*ki*error,.9*maxTrim,.002);
        const double trim=active*bounded(integral+kp*error,maxTrim,.025);
        const double delta=trim-reduction;
        const double recovery=std::lerp(std::lerp(.085,.14,fast),.050,powerTurn);
        const double attack=std::lerp(.024,.018,fast);
        const double response=std::lerp(.014,std::lerp(recovery,attack,blend(delta/.005)),gain);
        const double step=delta*(-std::expm1(-dt/response));
        // Soft rate limit for high-torque launches. Fade it out by 6 m/s.
        const double range=14.*dt;
        // Gate the request, not the entire previous cut on every step.
        // Vent the remaining cut smoothly if the wheels stop driving.
        const double next=reduction+std::lerp(range*std::tanh(step/range),step,rolling);
        reduction=next<=.98*active?next:active-positive(active-next,.02*active);
        return 1.-reduction;
    }

private:
    void releaseTorque(){
        integral=reduction=heldSeconds=0.;
        for(double& wheel:brakeDemand)wheel=0.;
    }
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
    double integral=0.,heldSeconds=0.,slideAllowance=0.;
    int lastDirection=1;
};
}
