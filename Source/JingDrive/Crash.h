#pragma once
#include "Roads.h"
#include <algorithm>
#include <cmath>

// Planar, SI units. The shapes and moments are relative to the axle midpoint,
// matching the drive model. Manifold normals point from body B to body A.
namespace jd::crash {
struct Hull { int count; double rear,front,half; Node p[40]; };
inline constexpr Hull hulls[]={
#include "VehicleHulls.inl"
};
inline Node operator+(Node a,Node b){return {a.x+b.x,a.y+b.y};}
inline Node operator-(Node a,Node b){return {a.x-b.x,a.y-b.y};}
inline Node operator*(Node a,double k){return {a.x*k,a.y*k};}
inline double dot(Node a,Node b){return a.x*b.x+a.y*b.y;}
inline double cross(Node a,Node b){return a.x*b.y-a.y*b.x;}
inline Node perp(Node a){return {-a.y,a.x};}
inline Node forward(double yaw){return {std::cos(yaw),std::sin(yaw)};}
inline Node rotate(Node p,Node f){return f*p.x+perp(f)*p.y;}
inline Node local(Node p,Node f){return {dot(p,f),cross(f,p)};}
inline double length(Node p){return std::sqrt(dot(p,p));}
struct Body {
    Node p{},velocity{};
    double yaw=0,omega=0,mass=0,k=1.;
    int shape=0;
    double inverse()const{return mass>0?1./mass:0.;}
    double inertiaInv()const{return inverse()/(k*k);}
    Node at(Node r)const{return velocity+perp(r)*omega;}
    Node location(Node r)const{
        auto q=local(r,forward(yaw));
        auto& h=hulls[shape];
        return {std::clamp(q.x/(q.x>0?h.front:h.rear),-1.,1.),std::clamp(q.y/h.half,-1.,1.)};
    }
};
struct Contact {
    Node n{},point{};
    double time=0,depth=0,span=0;
};
struct Result {
    Node spotA{},spotB{};
    double closing=0,sliding=0,normalImpulse=0,tangentImpulse=0,deltaA=0,deltaB=0;
};
struct Polygon {
    Node p[40]; int count;
    Polygon(int shape,double yaw){
        auto& h=hulls[shape];count=h.count;
        const auto f=forward(yaw);
        for(int i=0;i<count;i++)p[i]=rotate(h.p[i],f);
    }
    double farthest(Node axis)const{
        double v=dot(axis,p[0]);
        for(int i=1;i<count;i++)v=std::max(v,dot(axis,p[i]));
        return v;
    }
    // Clip the supporting face to the compression band, rather than using
    // the average of two arbitrary extreme vertices on a nearly flat panel.
    void face(Node axis,Node tangent,double& lo,double& hi)const{
        const double plane=farthest(axis)-.016;
        lo=1e9;hi=-1e9;
        for(int i=0;i<count;i++){
            Node a=p[i],b=p[(i+1)%count];
            double x=dot(axis,a)-plane,y=dot(axis,b)-plane;
            auto keep=[&](Node q){double s=dot(q,tangent);lo=std::min(lo,s);hi=std::max(hi,s);};
            if(x>=0)keep(a);
            if((x<0)!=(y<0))keep(a+(b-a)*(x/(x-y)));
        }
    }
};
// Swept separating axes for both sets of edges. Each projection overlaps
// on an interval, and all intervals must intersect in the current substep.
inline bool sweep(const Body& a,const Body& b,Node moveA,Node moveB,Contact& out){
    const Node d=a.p-b.p,motion=moveA-moveB;
    if(std::abs(d.x)>5.6+std::abs(motion.x)||std::abs(d.y)>5.6+std::abs(motion.y))return false;
    const Polygon A(a.shape,a.yaw),B(b.shape,b.yaw);
    double enter=0,leave=1,depth=1e9;
    Node best{},impact{};
    auto planes=[&](const Polygon& owner,double sign){
        for(int i=0;i<owner.count;i++){
            const Node edge=owner.p[(i+1)%owner.count]-owner.p[i];
            double size=length(edge);
            if(size<1.e-6)continue;
            const Node n=perp(edge)*(sign/size);
            const double gap=dot(n,d)-A.farthest(n*(-1.))-B.farthest(n);
            const double speed=dot(motion,n);
            if(-gap<depth){depth=-gap;best=n;}
            if(gap>0.){
                if(speed>=-1e-10)return false;
                double t=-gap/speed;
                if(t>enter){enter=t;impact=n;}
            }else if(speed>1e-10)leave=std::min(leave,-gap/speed);
            if(enter>leave+1.e-9)return false;
        }
        return true;
    };
    if(!planes(A,1.)||!planes(B,-1.))return false;
    const Node n=enter>0?impact:best,t=perp(n);
    const Node ca=a.p+moveA*enter,cb=b.p+moveB*enter;
    double a0,a1,b0,b1;
    A.face(n*(-1.),t,a0,a1);B.face(n,t,b0,b1);
    const double lo=std::max(a0+dot(t,ca),b0+dot(t,cb));
    const double hi=std::min(a1+dot(t,ca),b1+dot(t,cb));
    const double level=.5*(dot(n,ca+cb)-A.farthest(n*(-1.))+B.farthest(n));
    out={n,n*level+t*(.5*(hi+lo)),enter,std::max(0.,depth),std::max(0.,hi-lo)};
    return true;
}
// Divide large yaw excursions into short arcs, evaluating each at its midpoint.
// Translational sweep is continuous even for a complete pass within one tick.
inline bool cast(const Body& a,const Body& b,Node moveA,Node moveB,double turnA,double turnB,Contact& out){
    const Node d=a.p-b.p;
    if(std::abs(d.x)>5.6+std::abs(moveA.x-moveB.x)||std::abs(d.y)>5.6+std::abs(moveA.y-moveB.y))return false;
    const int steps=std::clamp(int(std::ceil(std::max(std::abs(turnA),std::abs(turnB))/.005)),1,32);
    const double step=1./steps;
    for(int i=0;i<steps;i++){
        Body x=a,y=b;
        x.p=x.p+moveA*(i*step);y.p=y.p+moveB*(i*step);
        x.yaw+=turnA*((i+.5)*step);y.yaw+=turnB*((i+.5)*step);
        if(sweep(x,y,moveA*step,moveB*step,out)){out.time=(i+out.time)*step;return true;}
    }
    return false;
}
// Iterative impulse solver. Clamp accumulated normal and friction impulses.
// Penetration recovery is separate, so correction cannot add kinetic energy.
inline Result resolve(Body& a,Body& b,const Contact& c,double friction=.34){
    const Node n=c.n,t=perp(n);
    const Node ra=c.point-a.p,rb=c.point-b.p;
    const Node rel=a.at(ra)-b.at(rb);
    Result result{a.location(ra),b.location(rb),-dot(rel,n),dot(rel,t)};
    const double ma=a.inverse(),mb=b.inverse(),ia=a.inertiaInv(),ib=b.inertiaInv();
    if(ma+mb<=0)return result;
    const int contacts=c.span>.18?2:1;
    struct Pair {Node x,y;double bounce,normal=0;} patches[2]{};
    for(int j=0;j<contacts;j++){
        const Node shift=t*((contacts==1?0.:j?.43:-.43)*c.span);
        auto& q=patches[j];
        q.x=ra+shift;q.y=rb+shift;
        double incoming=-dot(a.at(q.x)-b.at(q.y),n);
        q.bounce=incoming>1.3?incoming*(.055+.15*std::exp(-incoming*.11)):0.;
    }
    // Block solve both normal constraints simultaneously. The admissible
    // solution can include only the left or only the right side of a bumper.
    const auto& x=patches[0];const auto& y=patches[1];
    auto k=[&](const Pair& h,const Pair& j){
        return ma+mb+ia*cross(h.x,n)*cross(j.x,n)+ib*cross(h.y,n)*cross(j.y,n);
    };
    const double xx=k(x,x),xy=k(x,y),yy=k(y,y),det=xx*yy-xy*xy;
    const double tx=cross(ra,t),ty=cross(rb,t);
    for(int it=0;it<10;it++){
        double sx=x.bounce-dot(a.at(x.x)-b.at(x.y),n)+xx*x.normal+xy*y.normal;
        double sy=y.bounce-dot(a.at(y.x)-b.at(y.y),n)+xy*x.normal+yy*y.normal;
        double p=std::max(0.,sx/xx),q=0.;
        if(contacts==2 && det>1e-14 && sy>xy*p){
            q=std::max(0.,sy/yy);
            if(sx<=xy*q)p=0.;
            else {
                p=std::max(0.,(yy*sx-xy*sy)/det);
                q=std::max(0.,(xx*sy-xy*sx)/det);
            }
        }
        const double left=p-x.normal,right=q-y.normal;
        patches[0].normal=p;patches[1].normal=q;
        a.velocity=a.velocity+n*(ma*(left+right));b.velocity=b.velocity-n*(mb*(left+right));
        a.omega+=ia*cross(x.x*left+y.x*right,n);b.omega-=ib*cross(x.y*left+y.y*right,n);
        // The patch lies on one plane. All tangential impulses have the same lever arm.
        const double slip=dot(a.at(ra)-b.at(rb),t);
        const double bound=friction*(p+q);
        const double sum=std::clamp(result.tangentImpulse-slip/(ma+mb+tx*tx*ia+ty*ty*ib),-bound,bound);
        const double change=sum-result.tangentImpulse;
        result.normalImpulse=p+q;result.tangentImpulse=sum;
        a.velocity=a.velocity+t*(ma*change);b.velocity=b.velocity-t*(mb*change);
        a.omega+=ia*tx*change;b.omega-=ib*ty*change;
        if(std::abs(change)+std::abs(left)+std::abs(right)<1e-7)break;
    }
    result.deltaA=result.normalImpulse*ma;
    result.deltaB=result.normalImpulse*mb;
    const double correction=std::min(.14,std::max(0.,c.depth-.001)*.86+.0004)/(ma+mb);
    a.p=a.p+n*(ma*correction); b.p=b.p-n*(mb*correction);
    return result;
}
}
