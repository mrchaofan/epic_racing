#include "Driver.h"
#include "Sound/SoundWaveProcedural.h"
#include <cmath>

void AJDDriver::Mix(){
    if(!Motor)return;
    // Mono engine, intake harmonics, road, tire scrub and two-tone siren.
    double Scrub=0.;
    for(int i=0;i<4;i++)Scrub=FMath::Max(Scrub,FMath::Abs(Car.slip[i]));
    const double Tire=FMath::Clamp(FMath::Max((std::abs(Car.rearSlip)+std::abs(Car.frontSlip)-.13)*3.,
        (Scrub-.072)*3.9),0.,1.)*FMath::Clamp(std::hypot(Car.u,Car.v)*.17,0.,1.);
    const double Speed=FMath::Clamp(std::abs(Car.u)/56.,0.,1.);
    const double Siren=Street.wanted()?FMath::Clamp(32./(Street.closestPolice+16.),.025,1.):0.;
    const double Firing=Car.car==3?2.:Car.car==6||Car.car==9||Car.car==11?2.:Car.car==8?5.:
        Car.car==0||Car.car==7||Car.car==10?4.:3.;
    const double Gain=(.1+Car.throttle*.21+Speed*.04)*(Car.shift>0?.42:1.);
    int16 Audio[512];
    while(Motor->GetAvailableAudioByteCount()<4400){
        for(auto& Sample:Audio){
            SoundTime+=1./24000.;
            MotorHz+=(Car.rpm*Firing/60.-MotorHz)*.0026;
            Pulse=std::fmod(Pulse+MotorHz*(2*UE_DOUBLE_PI/24000.),8*UE_DOUBLE_PI);
            Whine=std::fmod(Whine+(650.+340.*std::pow(std::sin(SoundTime*3.7),2))*(2*UE_DOUBLE_PI/24000.),2*UE_DOUBLE_PI);
            Noise=Noise*1664525u+1013904223u;
            const double Hiss=double(Noise)/2147483648.-1.;
            const double Exhaust=std::sin(Pulse)+.42*std::sin(Pulse*.5)+.32*std::sin(2*Pulse+.2)+.21*std::sin(.25*Pulse);
            const double Induction=Car.throttle*(.29*std::sin(Pulse*3)+.18*std::sin(4*Pulse)+Hiss*.09);
            const double Road=(.028*Speed+.075*Speed*Speed)*Hiss;
            const double Slip=Tire*.085*(.8*Hiss+std::sin(6300.*SoundTime+std::sin(Pulse)));
            HornGain+=((Horn?1.:0.)-HornGain)*(Horn?.0045:.0014);
            const double Tone=HornGain*(.138*std::sin(2513.27*SoundTime)+.113*std::sin(3135.31*SoundTime)+.052*std::sin(5026.54*SoundTime));
            const double Beacon=.20*Siren*(std::sin(Whine)+.26*std::sin(2*Whine));
            double Impact=0.;
            if(Crunch>.0005 || Grind>.0005){
                BoomPhase+=(49.+78.*Crunch)*UE_DOUBLE_TWO_PI/24000.;
                Impact=Crunch*(.57*std::sin(BoomPhase)+.24*std::sin(BoomPhase*2.21)+.45*Hiss)
                      +Grind*(.28*Hiss+.08*std::sin(BoomPhase*16.64));
                Crunch*=.99943;Grind*=.99977;
            }
            Sample=int16(30000.*FMath::Clamp(Gain*(Exhaust+Induction)+Road+Slip+Beacon+Tone+Impact,-.97,.97));
        }
        Motor->QueueAudio(reinterpret_cast<const uint8*>(Audio),sizeof(Audio));
    }
}
