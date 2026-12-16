#pragma once

#include <algorithm>
#include <cmath>

namespace jd {
struct TractionControl {
    bool enabled=false;
    double reduction=0.;

    double driveScale(int gear,double throttle,double forwardSpeed,double groundSpeed,double frontDrive,
                      const double (&slip)[4],const double (&wheelOmega)[4],const double (&load)[4],double dt){
        const int direction=gear<0?-1:1;
        if(!enabled || throttle<=.02 || direction*forwardSpeed<-.5){
            integral=reduction=0.;
            return 1.;
        }

        // Measure wheel overspeed in the selected drive direction. Weight by
        // axle torque share and normal load so a lifted wheel cannot cut the axle.
        double loadedSlip=0.,totalLoad=0.;
        for(int i=0;i<4;++i){
            const double weight=(i<2?frontDrive:1.-frontDrive)*load[i];
            totalLoad+=weight;
            if(direction*wheelOmega[i]>0.)loadedSlip+=weight*std::max(0.,direction*slip[i]);
        }
        // Allow a little more tread overspeed near rest, where the wheel model
        // regularizes the slip ratio instead of dividing by contact speed.
        const double target=.14+.15*(1.-std::clamp(groundSpeed/5.,0.,1.));
        const double error=loadedSlip/std::max(1.,totalLoad)-target;
        integral=std::clamp(integral+dt*(error>0.?8.:4.)*error,0.,.76);
        const double trim=std::clamp(integral+2.2*error,0.,.92);
        const double response=trim>reduction?.026:.11;
        reduction+=(trim-reduction)*(-std::expm1(-dt/response));
        return 1.-reduction;
    }

private:
    double integral=0.;
};
}
