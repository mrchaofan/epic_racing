#include "DriveSim.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <string_view>

namespace {
constexpr double dt=1./120.;

jd::Sim rolling(int model,double kph,double grip){
    jd::Sim car;
    car.reset(0.,0.,0.,model);
    car.surfaceGrip=grip;
    car.u=kph/3.6;
    car.gear=kph<50.?1:kph<110.?2:4;
    for(double& wheel:car.omega)wheel=car.u/car.setup.radius;
    car.absEnabled=true;
    return car;
}

// Compare the force budget to an identical rolling tyre with the brake
// released. Normalisation removes the aero load and base surface friction.
double peakRatio(double speed,double grip){
    auto car=rolling(0,speed*3.6,grip);
    auto free=car;
    car.masterTravel=1.;
    car.stepControls({0.,1.},dt);
    free.stepControls({},dt);
    return car.frictionN[0]/free.frictionN[0];
}

void checkPeak(){
    assert(std::abs(peakRatio(12.,1.)-1.155)<1e-9);
    assert(std::abs(peakRatio(30.,1.)-1.10)<1e-9);
    assert(std::abs(peakRatio(12.,.38)-1.10)<1e-9);
    const auto flat=[](auto fn,double at,double h){
        assert(std::abs(fn(at)-fn(at-h))/h<2e-5);
        assert(std::abs(fn(at+h)-fn(at))/h<2e-5);
    };
    for(double speed:{16.,27.})flat([](double u){return peakRatio(u,1.);},speed,.001);
    for(double grip:{.64,1.})flat([](double g){return peakRatio(12.,g);},grip,.00001);
}

double stop(int model,double entry,double grip,bool trace){
    auto car=rolling(model,entry,grip);
    const auto record=[&](int tick,double difference){
        if(trace)std::printf("%.4f,%.10f,%.10f,%.10f,%.10f,%.10f,%.10f\n",
            entry,tick*dt,car.u*3.6,car.x,-car.ax,difference,-.5*(car.slip[0]+car.slip[1]));
    };
    record(0,0.);
    int tick=0;
    while(car.u>0. && tick<3000){
        const double speed=car.u;
        car.stepControls({0.,1.},dt);
        assert(car.u>=0. && car.u<=speed && car.y==0. && car.r==0.);
        for(int i=0;i<4;++i){
            assert(std::hypot(car.tireN[i],car.lateralN[i])<=car.frictionN[i]+.15);
            if(car.u>3.)assert(car.omega[i]>0.);
        }
        ++tick;
        record(tick,(speed-car.u)/dt);
    }
    assert(car.u==0. && car.x>0.);
    const double metres=car.x;
    car.stepControls({0.,1.},dt);
    assert(car.u==0. && car.x==metres);
    record(tick+1,0.);
    return metres;
}

// Previous E46 dry stops, same ABS, surface and freely rolling initial wheels.
struct Reference {double kph,metres;};
constexpr Reference previous[]={
    {50.,8.30993},{60.,11.82478},{78.4,19.89601},{80.,20.69642},{100.,32.00318},
    {112.65408,40.36614},{160.9344,80.61787},{200.,122.16732},{220.,146.26709}
};
}

int main(int argc,char** argv){
    const std::string_view mode=argc>1?argv[1]:"";
    if(mode=="--csv"){
        std::puts("entry_kmh,time_s,speed_kmh,distance_m,decel_ms2,velocity_difference_ms2,front_slip");
        for(double kph:{50.,60.,78.4,80.,100.,160.9344,200.})stop(0,kph,1.,true);
        return 0;
    }
    const bool fleet=mode=="--fleet-csv";
    if(!fleet && !mode.empty())return 2;
    if(fleet)std::puts("model,entry_kmh,grip,distance_m");
    else checkPeak();
    int runs=0;
    for(const auto& ref:previous){
        for(int model=0;model<jd::Sim::count();++model){
            double last=0.;
            for(double grip:{1.,.64,.38}){
                const double metres=stop(model,ref.kph,grip,false);
                assert(metres>last);
                last=metres;
                ++runs;
                if(fleet)std::printf("%d,%.5f,%.2f,%.8f\n",model,ref.kph,grip,metres);
                else if(model==0 && grip==1.){
                    const double change=100.*(1.-metres/ref.metres);
                    if(ref.kph<=80.)assert(change>2.5 && change<5.);
                    else if(ref.kph<=115.)assert(change>1.5 && change<3.5);
                    else assert(change>.1 && change<1.5);
                    std::printf("E46 %6.2f km/h %6.2f -> %6.2f m (-%.2f%%)\n",ref.kph,ref.metres,metres,change);
                }else if(model==0 && ref.kph==100.){
                    assert(std::abs(metres-(grip==.64?48.63:79.66))<.02);
                }
            }
        }
    }
    if(!fleet)std::printf("Passed %d stops across %d models and 3 surfaces\n",runs,jd::Sim::count());
}
