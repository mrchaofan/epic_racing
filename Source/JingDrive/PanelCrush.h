#pragma once
#include "Crash.h"

// Artist-tuned permanent set in body-local centimetres. This field is purely
// visual. The contact solver still uses its rigid surveyed hull and masses.
namespace jd::crash {
struct PanelCrush {
    double x,y,z,nx,ny,reach,width,height,depth,limit,axle,radius,velocity,track,swept,transition;
    struct Bend {double dx=0,dy=0,dz=0,abrasion=0;};
    static double sq(double v){return v*v;}
    static double smooth(double v){
        v=std::clamp(v,0.,1.);
        return v*v*(3.-2.*v);
    }

    PanelCrush(const Hull& hull,double localX,double localY,double dv,double halfBase,double wheelRadius,double halfTrack)
        :axle(halfBase),radius(wheelRadius),velocity(std::clamp(dv,0.,38.)),track(halfTrack),
         swept(std::hypot(wheelRadius,13.6)){
        const Node contact{std::clamp(localX,-1.,1.)*(localX<0?hull.rear:hull.front),
                           std::clamp(localY,-1.,1.)*hull.half};
        // Project the normalized contact back to the actual vehicle contour.
        // Blend adjacent edge normals across a 14 cm contact patch so the
        // direction varies continuously from bumper to quarter panel.
        Node axis{},nearest{};
        double best=1e12;
        for(int i=0;i<hull.count;i++){
            const auto a=hull.p[i],edge=hull.p[(i+1)%hull.count]-a;
            const double len=length(edge);
            if(len<1.e-5)continue;
            const auto q=a+edge*std::clamp(dot(contact-a,edge)/(len*len),0.,1.);
            const double d2=dot(contact-q,contact-q);
            if(d2<best){best=d2;nearest=q;}
            axis=axis-perp(edge)*(std::min(.24,len)/(len*sq(1.+d2/.0196)));
        }
        const double norm=length(axis);
        nx=norm>1.e-8?axis.x/norm:(localX<0?-1.:1.);
        ny=norm>1.e-8?axis.y/norm:0.;
        x=nearest.x*100.;y=nearest.y*100.;z=50.+4.*std::abs(ny);
        // Crush work increases with normal delta-v squared. Increasing
        // contact area and rising stiffness progressively limit intrusion.
        const double energy=std::max(0.,(velocity-2.2)*(velocity+2.2));
        const double major=std::abs(nx);
        const double extent=std::min(1.,std::sqrt(energy)/21.);
        reach=44.+extent*(31.+33.*major);
        width=57.+extent*(49.+48.*major);
        height=46.+38.*extent;
        limit=15.5+18.*major;
        depth=limit*(1.-std::exp(-.026*std::pow(energy,.625)));
        transition=1./std::max(14.,1.96*depth);
    }

    double weight(double px,double py,double pz)const{
        const double u=px-x,v=py-y;
        const double q=sq((nx*u+ny*v)/reach)+sq((nx*v-ny*u)/width)+sq((pz-z)/height);
        return q<1.?sq(1.-q)*(1.+1.38*q):0.;
    }
    Bend deform(double px,double py,double pz)const{
        const double w=weight(px,py,pz);
        if(w<=0. || depth<=0.)return {};
        const double along=(px-x)*nx+(py-y)*ny;
        const double across=(py-y)*nx-(px-x)*ny;
        // Bound the XZ reach of the steered tyre at every rack angle. Allow
        // +/-7.2 cm vertical travel, the same as the shell fit audit. Fade
        // over a distance proportional to crush depth to keep the seam fixed.
        const double rise=std::max(0.,std::abs(pz-radius)-7.2);
        const double radial=std::sqrt(sq(std::abs(px)-axle)+rise*rise)-(px>0.?swept:radius);
        const double inboard=track-std::abs(py)-(px>0.?37.:13.6);
        const double arch=smooth((std::max(radial,inboard)-4.8)*transition);
        const double crease=1.+.092*std::sin(.148*pz+.063*across-.037*along)
                              +.054*std::sin(.281*pz-.087*across);
        const double push=depth*w*arch;
        const double lift=(.084+.134*std::sin(.079*along-.036*across))*smooth((pz-42.)/29.)
                          -.105*smooth((44.-pz)/35.);
        const double cut=smooth((w-.133)/.61)*std::min(1.,.24+depth*.092);
        return {-nx*push*crease,-ny*push*crease,push*lift,cut};
    }
    double filamentLoad(double px,double py,double pz)const{
        const double stress=velocity*std::sqrt(weight(px,py,pz));
        return sq(std::max(0.,stress-3.5)/4.2);
    }
};
}
