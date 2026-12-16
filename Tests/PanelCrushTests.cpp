#include "DriveSim.h"
#include "PanelCrush.h"
#include <cassert>
#include <cstdio>
#include <cstdint>
#include <fstream>
#include <string>
#include <vector>

namespace {
using jd::crash::PanelCrush;
using jd::crash::hulls;

struct Point{float x,y,z,nx,ny,nz;};
static_assert(sizeof(Point)==24);
std::vector<Point> readBody(const std::string& key){
    std::ifstream file("Content/Art/"+key+".jdmesh",std::ios::binary);
    assert(file);
    auto read=[&](auto& value){
        file.read(reinterpret_cast<char*>(&value),sizeof(value));
        assert(file);
    };
    char magic[4];
    uint32_t sections;
    read(magic);read(sections);
    assert(std::string(magic,4)=="JD01" && sections<=256);
    std::vector<Point> data;
    for(uint32_t i=0;i<sections;i++){
        char name[32];uint32_t finish,count,indices;
        read(name);read(finish);read(count);read(indices);
        assert(count<=1000000 && indices<=3000000);
        const auto pos=data.size();
        data.resize(pos+count);
        file.read(reinterpret_cast<char*>(data.data()+pos),count*sizeof(Point));
        file.seekg(indices*sizeof(uint32_t),std::ios::cur);
        assert(file);
    }
    return data;
}

double lengthOf(PanelCrush::Bend q){
    return std::sqrt(q.dx*q.dx+q.dy*q.dy+q.dz*q.dz);
}

void check(int id){
    const auto key=id==12?std::string("Patrol"):"Car"+std::to_string(id);
    const auto points=readBody(key);
    const auto& hull=hulls[id];
    const int model=id==12?9:id;
    const double axle=jd::Sim::wheelbase(model)*50.,radius=jd::Sim::radius(model)*100.;
    const auto field=[&](double x,double y,double v){
        return PanelCrush(hull,x,y,v,axle,radius,50.*jd::Sim::track(model));
    };
    const auto front=field(1,0,12.),side=field(0,1,12.),rear=field(-1,0,12.);
    assert(front.nx>.98 && rear.nx<-.98 && side.ny>.98);
    const auto light=field(1,0,2.2);
    assert(lengthOf(light.deform(100.*hull.front,0.,50.))==0.);
    for(double s:{-1.,1.}){
        const auto corner=field(.90,s*.71,12.);
        assert(corner.filamentLoad(corner.x,s*60.,67.)>=1.);
        assert(corner.filamentLoad(corner.x,-s*60.,67.)==0.);
        const auto tail=field(-.94,s*.65,12.);
        assert(tail.filamentLoad(12.-100.*hull.rear,s*64.*hull.half,78.)>=1.);
        assert(tail.filamentLoad(12.-100.*hull.rear,-s*64.*hull.half,78.)==0.);
    }
    std::printf("%-7s %7zu vertices",key.c_str(),points.size());
    for(const auto& bend:{front,side,rear}){
        int affected=0,abraded=0;
        double peak=0.;
        const auto lightHit=field(bend.x/(100.*(bend.x<0.?hull.rear:hull.front)),
                                  bend.y/(100.*hull.half),5.);
        double mild=0.;
        for(const auto& p:points){
            const auto q=bend.deform(p.x,p.y,p.z);
            const auto d=lengthOf(q);
            assert(std::isfinite(d) && d<1.16*bend.limit && q.abrasion>=0. && q.abrasion<=1.);
            assert(q.dx*bend.nx+q.dy*bend.ny<=0.);
            if(p.z>=138. || (p.x*bend.nx+p.y*bend.ny)<-20.)assert(d==0.);
            if(d>.03)affected++;
            if(q.abrasion>.1)abraded++;
            peak=std::max(peak,d);
            mild=std::max(mild,lengthOf(lightHit.deform(p.x,p.y,p.z)));
        }
        assert(peak>4. && peak>mild && mild>.1);
        assert(affected>50 && abraded>10 && affected<.8*points.size());
        std::printf(" | %6d / %5.2f",affected,peak);
    }
    std::printf("\n");
}
}
int main(){
    std::puts("JD01 panel field, 12 m/s normal delta-v | displaced vertices (>0.3 mm) / peak cm | front, right, rear");
    for(int i=0;i<13;++i)check(i);
    std::puts("Panel crush profiles PASS");
}
