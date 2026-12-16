#pragma once

#include <algorithm>
#include <cmath>

namespace jd {
struct TractionControl {
    bool enabled=false;
    double reduction=0.;

    double driveScale(int gear,double throttle,double groundSpeed,double frontDrive,double lateralSlip,
                      const double (&slip)[4],const double (&wheelOmega)[4],const double (&load)[4],double dt){
        const int direction=gear<0?-1:1;
        if(!enabled || throttle<=.02){
            integral=reduction=0.;
            return 1.;
        }

        // Measure wheel overspeed in the selected drive direction. Weight by
        // axle torque share and normal load so a lifted wheel cannot cut the axle.
        double loadedSlip=0.,totalLoad=0.;
        bool driving=false;
        for(int i=0;i<4;++i){
            const double weight=(i<2?frontDrive:1.-frontDrive)*load[i];
            totalLoad+=weight;
            if(weight>0. && direction*wheelOmega[i]>0.){
                driving=true;
                loadedSlip+=weight*std::max(0.,direction*slip[i]);
            }
        }
        // A change of drive direction can leave all loaded wheels rolling
        // against the selected gear. There is no driven overspeed to trim yet.
        if(!driving){
            integral=reduction=0.;
            return 1.;
        }

        // Sport calibration leaves extra slip at launch and in powered turns.
        // Lateral tyre angle sets the intervention budget, independent of the
        // sign of the steering input or the longitudinal chassis velocity.
        const double launch=1.-std::clamp(groundSpeed/6.,0.,1.);
        const double corner=std::clamp((lateralSlip-.025)/.085,0.,1.);
        const double target=.22+.33*launch+.30*corner;
        const double maxTrim=.84-.64*corner;
        const double error=loadedSlip/std::max(1.,totalLoad)-target;
        integral=std::clamp(integral+dt*(error>0.?6.:4.)*error,0.,.9*maxTrim);
        const double trim=std::clamp(integral+1.8*error,0.,maxTrim);
        const double response=trim>reduction?.044:.085;
        reduction+=(trim-reduction)*(-std::expm1(-dt/response));
        return 1.-reduction;
    }

private:
    double integral=0.;
};
}
