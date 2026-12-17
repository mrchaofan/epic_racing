// Included inside jdcar. Patrol.jdmesh uses four separate body charts.
// Both sides read left-to-right from the corresponding curb.
static FVector2D patrolUV(const FString& part,const float* point)
{
    const double x=point[0],y=point[1],z=point[2];
    if(part==TEXT("Hood")) return FVector2D(128.-y,320.+x-52.)/512.;
    if(part==TEXT("Hatch")) return FVector2D(384.+y,496.-z)/512.;
    if(part==TEXT("Driver")) return FVector2D(256.-x,160.-z)/512.;
    return FVector2D(256.+x,320.-z)/512.;
}

static void patrolFinishes(Factory& f,int style)
{
    auto apply=[&](Finish slot,const TCHAR* name,C tint,float metal,float rough,float reflection){
        MID* m=f.material[slot];
        color(m,tint);
        m->SetScalarParameterValue(TEXT("Metallic"),metal);
        m->SetScalarParameterValue(TEXT("Roughness"),rough);
        m->SetScalarParameterValue(TEXT("SkyReflection"),reflection);
        if(name){
            FString key=FString::Printf(TEXT("/Game/Art/T_JDPatrol%s.T_JDPatrol%s"),name,name);
            if(auto* texture=LoadObject<UTexture2D>(nullptr,*key))
                m->SetTextureParameterValue(TEXT("Surface"),texture);
        }
    };
    apply(Paint,TEXT("Body"),{.93,.94,.95},.13f,.29f,.12f);
    apply(Plate,style==5?nullptr:style==4?TEXT("Plate2"):TEXT("Plate1"),{.85,.85,.84},.05f,.36f,.04f);
    apply(Window,nullptr,{.012,.026,.034},.39f,.13f,.25f);
    apply(Rim,nullptr,{.37,.40,.43},.63f,.28f,.14f);
    apply(Lamp,TEXT("Lamp"),{.76,.84,.93},.21f,.17f,.11f);
    glow(f.material[Lamp],1.57f);
    apply(Red,TEXT("LED"),{.96,.018,.011},.07f,.19f,.09f);
    apply(Blue,TEXT("LED"),{.013,.14,.99},.07f,.19f,.09f);
}

static void patrolBar(Factory& f,double z)
{
    // Surveyed roof at X=-23 cm: centre 142.1 cm, outer feet 139.7 cm.
    // A single rounded housing with separate gaskets and curved reflector caps.
    constexpr double x=-23., half=42.;
    auto outline=[](double u,double r,double h){
        const double a=u*Tau;
        return V(x+r*cos(a),FMath::Clamp(16.*sin(a),-1.,1.)*half+r*sin(a),h);
    };
    for(double side:{-1.,1.}){
        f[Ink].box({x,41.*side,z-4.3},{7.9,4.7,3.25});
        f[Alloy].box({x,41.*side,z-1.55},{8.5,5.2,.53});
    }
    auto band=[&](Finish slot,double a,double b,double r,double end){
        f[slot].grid(V(x,0,z),48,1,[&](double u,double v){
            return outline(u,mix(r,end,v),z+mix(a,b,v));
        },true);
    };
    band(Ink,-1.2,.5,10.08,10.21);
    band(Alloy,.5,.88,10.21,10.12);
    band(Ink,.88,6.89,9.64,9.64);
    band(Ink,6.89,7.55,10.03,10.2);
    band(Alloy,7.55,8.1,10.2,9.15);
    for(double s:{-1.,1.}){
        const double h=z+(s>0?8.1:-1.2);
        f[s>0?Alloy:Ink].grid(s*Z,48,1,[&](double u,double v){
            const V mid(x,0,h);
            return mid+(outline(u,s>0?9.15:10.08,h)-mid)*(.0001+.9999*v);
        });
        Finish light=s<0?Red:Blue;
        for(double face:{-1.,1.}){
            for(int i=0;i<4;i++){
                const double y=s*(4.3+i*9.48);
                f[light].grid(face*X,4,2,[&](double u,double v){
                    return V(x+face*(9.87+.27*sin(u*Tau*.5)+.12*sin(v*Tau*.5)),
                             y+s*u*9.04,z+1.06+5.61*v);
                });
            }
            f[light].grid(V(x,half*s,z+3.86),9,2,[&](double u,double v){
                const double a=.018+u*1.53;
                return V(x+face*9.93*cos(a),s*(half+9.93*sin(a)),z+1.13+5.54*v);
            },true);
        }
        f[Ink].rod({x,34.*s,z+8.11},{x,34.*s,z+8.42},.67,8);
    }
}

// The patrol cars batch a single tread, disc and 10-spoke wheel per upright.
// Curved spoke sections share the same dimensions as the audited wheel hull.
static void patrolWheel(Factory& f,double s)
{
    const double r=f.radius-9.;
    const V out=Y*s;
    f[Ink].grid(V::ZeroVector,40,1,[&](double u,double v){
        return radial(u)*(r-.41)+out*(12.-v*22.);
    },true);
    f[Rim].grid(out,40,4,[&](double u,double v){
        return radial(u)*(r-1.62+v*2.58)+out*(12.14+.76*sin(v*Tau*.5));
    });
    f[Alloy].rod(out*6.8,out*7.65,17.8,36);
    f[Rim].rod(out*8.1,out*12.84,5.64,28);
    f[Ink].rod(out*12.85,out*13.06,2.48,20);
    for(int i=0;i<10;i++) {
        const V axis=radial(i*.1), tangent=radial(i*.1+.25);
        for(double face:{-1.,1.}){
            f[Rim].grid(out*face,5,4,[&](double u,double v){
                const double a=Tau*((face<0?.25:-.25)+v*.5);
                return axis*(4.45+u*(r-4.98))+out*(10.45+1.22*u+cos(a)*1.21)
                    +tangent*(1.68*sin(a)*(1.-.3*u)+.76*sin(Tau*.5*u));
            });
        }
        if(!(i%2))f[Alloy].rod(axis*4.1+out*12.7,axis*4.1+out*13.36,.78,6);
    }
}
