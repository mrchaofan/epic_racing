#pragma once
#include <array>

// Radial inset and distance along the axle are centimetres. Texture rows
// are measured in the 4096x1024 sheet authored in tire-textures.py.
namespace jd_tire {
struct Ring {
    double inset, lateral, pixel;
};
struct Profile {
    std::array<Ring,32> rings{};
    int count=0;
    void append(double inset,double y,double v) { rings[count++]={inset,y,v}; }
};
inline Profile shoulder(bool high)
{
    Profile p;
    p.append(9.55,11.29,272.);
    p.append(8.46,11.68,249.);
    if(high){
        p.append(8.17,11.92,238.);
        p.append(8.03,12.41,234.);
        p.append(7.91,12.55,229.);
        p.append(7.64,12.57,222.);
    }
    p.append(7.35,12.46,211.);
    if(high)p.append(7.12,12.62,203.);
    p.append(6.92,12.65,199.);
    p.append(5.66,12.97,165.);
    p.append(4.29,13.10,127.);
    p.append(2.96,13.01,93.);
    if(high){
        p.append(2.64,12.96,88.);
        p.append(2.39,12.93,83.);
        p.append(2.12,12.81,79.);
    }
    p.append(1.68,12.69,71.);
    p.append(.93,12.25,58.);
    if(high)p.append(.44,11.76,48.);
    p.append(.12,11.19,39.);
    p.append(0.,10.5,32.);
    return p;
}
inline Profile tread(bool high)
{
    Profile p;
    auto ring=[&](double y,double inset){ p.append(inset,y,640.-320.*y/10.5); };
    ring(10.5,0.);
    for(double y:{6.8,2.25,-2.25,-6.8}){
        ring(y+.61,0.);
        if(high)ring(y+.46,.065);
        ring(y+.285,.518);
        ring(y-.285,.518);
        if(high)ring(y-.46,.065);
        ring(y-.61,0.);
    }
    ring(-10.5,0.);
    return p;
}
}
