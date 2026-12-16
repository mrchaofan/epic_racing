// Included inside jd_dash::Surface. Condition graphics reflect simulated values.
void engineIcon(Pt p,Ink tone){
    path({p+Pt(-10,-5),p+Pt(-7,-5),p+Pt(-5,-9),p+Pt(5,-9),
          p+Pt(8,-5),p+Pt(12,-5),p+Pt(12,7),p+Pt(8,7),
          p+Pt(6,3),p+Pt(-7,3),p+Pt(-10,0),p+Pt(-10,-5)},tone,1.5f);
    line(p+Pt(-13,-6),p+Pt(-13,2),tone,1.45f);
    line(p+Pt(-13,-2),p+Pt(-10,-2),tone,1.45f);
    line(p+Pt(-3,-12),p+Pt(3,-12),tone,1.45f);
    line(p+Pt(0,-12),p+Pt(0,-9),tone,1.45f);
}
void brakeIcon(Pt p,Ink tone){
    arc(p,10.f,.54f,2.f*Pi-.54f,tone,1.5f);
    arc(p,6.5f,.69f,2.f*Pi-.69f,alpha(tone,.73f),1.25f);
    arc(p,2.8f,0.f,2.f*Pi,tone,1.35f);
    path({p+Pt(7,-5),p+Pt(10,-6),p+Pt(12,-3),p+Pt(12,3),
          p+Pt(10,6),p+Pt(7,5),p+Pt(7,-5)},tone,1.5f);
}
void tyreIcon(Pt p,Ink tone){
    path({p+Pt(-6,-9),p+Pt(4,-9),p+Pt(8,-7),p+Pt(10,-3),
          p+Pt(10,3),p+Pt(8,7),p+Pt(4,9),p+Pt(-6,9),
          p+Pt(-9,7),p+Pt(-11,3),p+Pt(-11,-3),p+Pt(-9,-7),p+Pt(-6,-9)},tone,1.5f);
    for(float x:{-6.f,-1.f,4.f})
        path({p+Pt(x,-8),p+Pt(x-1.5f,-4),p+Pt(x+1.f,0),
              p+Pt(x-1.5f,4),p+Pt(x,8)},tone,1.25f);
}
void powerIcon(Pt p,Ink tone){
    path({p+Pt(2,-10),p+Pt(-7,1),p+Pt(-1,1),p+Pt(-3,10),
          p+Pt(7,-2),p+Pt(1,-2),p+Pt(2,-10)},tone,1.6f);
}
void coolingIcon(Pt p,Ink tone){
    line(p+Pt(0,-11),p+Pt(0,2),tone,1.55f);
    for(float y:{-8.f,-4.f})
        line(p+Pt(0,y),p+Pt(5,y),tone,1.4f);
    for(float y:{3.f,8.f})
        path({p+Pt(-11,y),p+Pt(-8,y-2),p+Pt(-4,y),p+Pt(0,y+1.6f),
              p+Pt(4,y),p+Pt(8,y-2),p+Pt(11,y)},tone,1.45f);
}
void bodyIcon(Pt p,Ink tone){
    path({p+Pt(-13,5),p+Pt(-13,0),p+Pt(-9,-3),p+Pt(-4,-8),p+Pt(5,-8),
          p+Pt(10,-3),p+Pt(13,-1),p+Pt(13,5)},tone,1.5f);
    line(p+Pt(-5,5),p+Pt(5,5),tone,1.4f);
    line(p+Pt(-8,-2),p+Pt(9,-2),tone,1.35f);
    arc(p+Pt(-8,5),2.9f,0.f,2.f*Pi,tone,1.35f);
    arc(p+Pt(8,5),2.9f,0.f,2.f*Pi,tone,1.35f);
}
void warningIcon(Pt p,Ink tone){
    path({p+Pt(0,-8),p+Pt(8,6),p+Pt(-8,6),p+Pt(0,-8)},tone,1.5f);
    line(p+Pt(0,-3),p+Pt(0,1),tone,1.5f);
    disc(p+Pt(0,3.5f),.85f,tone);
}
void wrench(Pt p,Ink tone){
    const Pt centre=p+Pt(4,-4);
    arc(centre,5.f,.03f,1.47f*Pi,tone,1.75f);
    path({centre+Pt(0,-5),centre+Pt(-1,0),centre+Pt(5,0)},tone,1.65f);
    line(p+Pt(-7,7),p+Pt(.5f,-.5f),tone,3.5f);
    disc(p+Pt(-7,7),2.5f,tone);
}
Ink conditionTint(double remaining) const{
    if(remaining<.34) return Hot;
    if(remaining<.76) return Amber;
    return Lime;
}
void conditionMeter(Pt p,double remaining,Ink tone,float opacity=1.f){
    const float value=FMath::Clamp(float(remaining),0.f,1.f)*3.f;
    for(int i=0;i<3;i++){
        const float x=float(i-1)*10.5f;
        const Pt start=p+Pt(x-4.f,1.f),end=p+Pt(x+3.8f,-1.f);
        line(start,end,alpha(Quiet,.31f*opacity),3.2f);
        const float fill=FMath::Clamp(value-i,0.f,1.f);
        if(fill>0.f)
            line(start,start+(end-start)*fill,alpha(tone,.90f*opacity),3.2f);
    }
}
void condition(){
    const auto& damage=car.damage;
    double braking=1.,wheel=1.;
    for(int i=0;i<4;i++){
        braking=FMath::Min(braking,damage.brakes[i]);
        wheel=FMath::Min(wheel,1.-damage.wheel[i]);
    }
    const double cooling=1.-FMath::Max(damage.cooling,damage.temperature);
    const double values[]={1.-damage.engine,braking,wheel,damage.power,cooling,damage.health*.01};
    constexpr float stride=55.f;
    const Pt start(w-321.f,h-241.f);
    for(int i=0;i<UE_ARRAY_COUNT(values);i++){
        const Pt p=start+Pt(i*stride,0.f);
        const Ink tone=conditionTint(values[i]);
        disc(p,17.f,alpha(InkBlack,.48f));
        ++layer;
        switch(i){
        case 0: engineIcon(p,tone); break;
        case 1: brakeIcon(p,tone); break;
        case 2: tyreIcon(p,tone); break;
        case 3: powerIcon(p,tone); break;
        case 4: coolingIcon(p,tone); break;
        case 5: bodyIcon(p,tone); break;
        }
        conditionMeter(p+Pt(0.f,17.f),values[i],tone);
    }

    const Pt notice(w-46.f,h-281.f);
    const bool repaired=driver.RepairNotice>0. && damage.health>=99.99;
    const bool atGarage=damage.health<99.99 && !street.racing && !street.wanted()
        && street.heat!=jd::Heat::Busted && street.nearby>=0 && std::abs(car.u)<.6;
    if(repaired || atGarage){
        const float fade=atGarage?1.f:FMath::Clamp(float(driver.RepairNotice)*2.2f,0.f,1.f);
        disc(notice,14.f,alpha(InkBlack,.60f*fade));
        ++layer;
        wrench(notice,alpha(Lime,fade));
        if(atGarage)key(notice.X-48.f,notice.Y,TEXT("G"),TEXT("RB"),28.f);
        return;
    }
    const float recent=FMath::Clamp(float(driver.DamageNotice)*1.84f,0.f,1.f);
    if(recent>0.f && damage.health<99.99){
        disc(notice,13.f,alpha(InkBlack,.60f*recent));
        ++layer;
        warningIcon(notice,alpha(damage.health<=30. || cooling<.33?Hot:Amber,recent));
    }
}
// Associate impaired police indicators with their stable units through queue changes.
void unitCondition(){
    const bool pursuit=street.wanted();
    const float recent=FMath::Clamp(float(driver.DamageNotice)*1.84f,0.f,1.f);
    const float y=patrolTop()+16.f;
    int shown=0;
    for(int unit=1;unit<=2;unit++){
        const int i=street.cars[1].patrolUnit==unit?1:2;
        const auto& bot=street.cars[i];
        if(bot.patrolUnit!=unit)continue;
        const bool contact=driver.HitPatrol==unit && recent>0.f;
        const bool out=bot.outOfService || (contact && driver.BrokePursuit);
        const double hp=FMath::Clamp(bot.damage.health*.01,0.,1.);
        const bool impaired=bot.stun>0. || hp<.995 || out;
        const bool tracked=pursuit && impaired && (out || (i<=street.policeCount && bot.visible));
        if(!contact && !tracked)continue;
        const float opacity=tracked?1.f:recent;
        const Ink tone=out?Quiet:bot.stun>0.?Amber:conditionTint(hp);
        const Pt p(rightEdge()-24.f-shown*59.f,y);
        ++shown;
        box(p.X-23.f,p.Y-15.f,46.f,36.f,alpha(InkBlack,.42f*opacity),true);
        ++layer;
        bodyIcon(p,alpha(tone,opacity));
        line(p+Pt(-4,-11),p+Pt(-.6f,-11),alpha(Hot,opacity),1.95f);
        line(p+Pt(.6f,-11),p+Pt(4,-11),alpha(Cool,opacity),1.95f);
        if(out)
            line(p+Pt(-13,10),p+Pt(13,-13),alpha(Hot,opacity),1.65f);
        conditionMeter(p+Pt(0,14.f),hp,tone,opacity);
    }
}
