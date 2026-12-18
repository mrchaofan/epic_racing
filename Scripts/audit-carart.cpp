// Run from the workspace root. Stand-alone, no Unreal headers.
#include "DriveSim.h"
#include "PanelCrush.h"
#include "SteeringGeometry.h"
#include <cstdlib>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <set>
#include <string>
#include <vector>
struct Point{float x,y,z,nx,ny,nz;};
struct Header{char name[32]; uint32_t finish,n,i;};
static_assert(sizeof(Header)==44 && sizeof(Point)==24);
int main(int argc,char** argv){
    int model=argc>1?std::atoi(argv[1]):0;
    auto path=argc>2?argv[2]:"Content/Art/Car"+std::to_string(model)+".jdmesh";
    auto c=jd::Sim::spec(model);
    // Optional normalized impact after model and path. Sweep the deformed
    // triangles using the exact same tyre envelope as the intact body.
    const int hull=path.find("Patrol.jdmesh")!=std::string::npos?12:model;
    if(hull<0||hull>12)return 2;
    const jd::crash::PanelCrush dent(jd::crash::hulls[hull],argc>3?std::atof(argv[3]):1.,
        argc>4?std::atof(argv[4]):0.,argc>5?std::atof(argv[5]):0.,50.*c.wheelbase,100.*c.radius,50.*c.track);
    if(dent.velocity>0.)printf("Dent at %.1f,%.1f cm dv=%.2f m/s\n",dent.x,dent.y,dent.velocity);
    // Include both linkage transitions exactly as well as each chassis' stops.
    // The sweep below mirrors the left wheel into the right wheel's frame,
    // so the two rack signs cover both inside and outside wheel angles.
    constexpr int steps=64;
    std::set<double> racks;
    for(int i=-steps;i<=steps;++i)racks.insert(c.maxSteer*i/steps);
    for(double joint:{jd::steering::roadLock,jd::steering::parallelLock}){
        if(joint<c.maxSteer){racks.insert(-joint);racks.insert(joint);}
    }
    struct Rotation{double cs,sn;};
    std::vector<Rotation> sweep;
    for(double rack:racks){
        if(rack==0.)continue; // Straight ahead is checked on both axles below.
        const double a=jd::steering::wheelAngle(rack,c.wheelbase,.5*c.track);
        sweep.push_back({std::cos(a),std::sin(a)});
    }
    std::ifstream stream(path,std::ios::binary);
    char tag[4]; uint32_t sections;
    auto get=[&](void* data,size_t bytes){return bool(stream.read((char*)data,bytes));};
    if(!get(tag,4)||std::memcmp(tag,"JD01",4)||!get(&sections,4)||!sections||sections>256) return 2;
    // The NA upright carries the same 13.6 cm assembly at 78.4% width.
    const double halfWidth=model==6 ? 10.7 : 13.6;
    size_t triangles=0,total=0,contacts=0;
    double worst=100;
    std::set<std::string> parts;
    bool hasPaint=false;
    printf("%s, rack +/-%.2f deg, %zu samples, Ackermann to parallel, vertical travel +/-7.2 cm\n",
           c.label,c.maxSteer*180./std::acos(-1.),racks.size());
    for(unsigned k=0;k<sections;++k){
        Header h;
        if(!get(&h,sizeof(h))||h.name[31]||!h.name[0]||h.finish>=14||h.n>1000000||h.i>3000000||h.i%3)return 2;
        std::vector<Point> p(h.n);std::vector<uint32_t> idx(h.i);
        if(!get(p.data(),h.n*24)||!get(idx.data(),h.i*4))return 2;
        parts.insert(h.name);
        hasPaint|=h.finish==0;
        for(auto& point:p)if(!std::isfinite(point.x+point.y+point.z+point.nx+point.ny+point.nz))return 2;
        if(dent.velocity>0.)for(auto& point:p){
            const auto offset=dent.deform(point.x,point.y,point.z);
            point.x+=offset.dx;point.y+=offset.dy;point.z+=offset.dz;
        }
        for(auto id:idx)if(id>=h.n)return 2;
        triangles+=h.i/3;
        double gap=100,px=0,py=0,pz=0;
        auto test=[&](double x,double y,double z){
            // Conservative swept cylinder, including square corners over the
            // rounded shoulders. The Z interval is minimized analytically.
            double dx=std::abs(x)-c.wheelbase*50,dy=std::abs(y)-c.track*50;
            double dz=std::max(0.,std::abs(z-c.radius*100)-7.2);
            if(std::abs(dx)>45||std::abs(dy)>43||dz>c.radius*100+7)return;
            ++total;
            double clearance=std::max(std::hypot(dx,dz)-c.radius*100,std::abs(dy)-halfWidth);
            if(x>0.)for(const auto& [cs,sn]:sweep){
                double forward=dx*cs+dy*sn,side=dy*cs-dx*sn;
                clearance=std::min(clearance,std::max(std::hypot(forward,dz)-c.radius*100,std::abs(side)-halfWidth));
            }
            if(clearance<0)++contacts;
            if(clearance<gap){gap=clearance;px=x;py=y;pz=z;}
        };
        for(auto& v:p)test(v.x,v.y,v.z);
        for(unsigned i=0;i<idx.size();i+=3){
            auto a=p[idx[i]],b=p[idx[i+1]],d=p[idx[i+2]];
            auto dist=[](Point l,Point r){return std::hypot(l.x-r.x,l.y-r.y,l.z-r.z);};
            int n=(int)std::ceil(std::max({dist(a,b),dist(b,d),dist(a,d)})/2.);
            if(n>1000)return 2;
            for(int r=0;r<=n&&n>1;r++)for(int s=0;s<=n-r;s++){
                double t=double(r)/n,u=double(s)/n,v=1-t-u;
                test(a.x*t+b.x*u+d.x*v,a.y*t+b.y*u+d.y*v,a.z*t+b.z*u+d.z*v);
            }
        }
        if(gap<4)printf("%s slot %u minimum %.2f cm at (%.2f, %.2f, %.2f)\n",h.name,h.finish,gap,px,py,pz);
        worst=std::min(worst,gap);
    }
    printf("%zu parts, %u sections, %zu triangles; paint=%d wing=%d\n",parts.size(),sections,triangles,int(hasPaint),int(parts.count("GT_Wing")));
    printf("Envelope samples %zu, penetrations %zu, minimum margin %.2f cm\n",total,contacts,worst);
    if(stream.peek()!=EOF||!hasPaint||(!model&&!parts.count("GT_Wing")))return 2;
    return contacts?1:0;
}
