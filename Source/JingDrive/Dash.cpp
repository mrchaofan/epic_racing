#include "Dash.h"
#include "Driver.h"
#include "ImageUtils.h"
#include "Engine/Texture2D.h"
#include "ServiceZones.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Fonts/FontMeasure.h"
#include "Fonts/CompositeFont.h"
#include "Misc/Paths.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include "Misc/ConfigCacheIni.h"
#include <cmath>
#include <algorithm>

namespace jd_dash {
using Pt=FVector2f;
using Ink=FLinearColor;
using Draw=FSlateDrawElement;
constexpr float Pi=3.14159265f;
constexpr auto FX=ESlateDrawEffect::None;
const Ink Paper=Ink::FromSRGBColor(FColor(248,248,249)),
    Quiet=Ink::FromSRGBColor(FColor(171,184,191)),
    Lime=Ink::FromSRGBColor(FColor(125,239,39)),
    ActiveArc=Ink::FromSRGBColor(FColor(155,249,91)),
    Route=Ink::FromSRGBColor(FColor(110,232,46)),
    Service=Ink::FromSRGBColor(FColor(68,237,196)),
    Amber=Ink::FromSRGBColor(FColor(255,188,93)),
    Cool=Ink::FromSRGBColor(FColor(97,172,242)),
    Hot=Ink::FromSRGBColor(FColor(255,84,94)),
    InkBlack=Ink::FromSRGBColor(FColor(15,21,25)),
    Panel(.012f,.031f,.022f,.65f), Grid(.34f,.51f,.42f,.32f);
constexpr float CornerWidth=214.f, CornerInset=36.f, CornerTop=32.f;
const TCHAR* const Places[]={TEXT("三里屯"),TEXT("望京"),TEXT("长城观景台"),TEXT("798 艺术区"),
    TEXT("漂移练习场"),TEXT("东环高架入口"),TEXT("西城立交 · 北环"),TEXT("西城立交 · 南环")};
struct EventLabels { const TCHAR* name; const TCHAR* place; };
const EventLabels Events[]={{TEXT("北上望京"),Places[0]},{TEXT("燕山逐峰"),Places[1]},
    {TEXT("归城下坡"),Places[2]},{TEXT("东环高架冲刺"),TEXT("798 东口")},
    {TEXT("西城立交北环"),TEXT("2 圈")},{TEXT("西城立交南环"),TEXT("2 圈")}};
static_assert(UE_ARRAY_COUNT(Places)==jd::destinationCount);
static_assert(UE_ARRAY_COUNT(Events)==jd::meetingCount);
Pt ray(float r,float a) {return Pt(std::cos(a)*r,std::sin(a)*r);}
Ink alpha(Ink c,float a) { c.A=a; return c; }
FString raceTime(double d) {
    int t=FMath::Max(0,int(d*100));
    return FString::Printf(TEXT("%02d:%02d.%02d"),t/6000,(t/100)%60,t%100);
}
FString distance(double m) {
    return m>=1000 ? FString::Printf(TEXT("%.2f km"),m*.001):FString::Printf(TEXT("%.0f m"),m);
}
struct Surface {
    const FGeometry& geo;
    FSlateWindowElementList& list;
    int32 layer;
    float scale,w,h;
    const AJDDriver& driver;
    const jd::Street& street;
    const jd::Sim& car;
    const jd::Node pos;
    TSharedRef<FSlateFontMeasure> fonts;
    Surface(const FGeometry& g,FSlateWindowElementList& l,int32 initial,const AJDDriver& owner)
    :geo(g),list(l),layer(initial),driver(owner),street(owner.Street),car(owner.Car),
     pos{car.x,car.y},fonts(FSlateApplication::Get().GetRenderer()->GetFontMeasureService()) {
        const auto size=geo.GetLocalSize();
        scale=FMath::Max(.01f,float(std::min(size.X/1440.,size.Y/810.)));
        w=float(size.X)/scale; h=float(size.Y)/scale;
    }
    FPaintGeometry geom(float x,float y,float width,float height) const {
        return geo.ToPaintGeometry(Pt(width,height),FSlateLayoutTransform(scale,Pt(x*scale,y*scale)));
    }
    void box(float x,float y,float width,float height,Ink colour,bool round=false) {
        if(width<=0 || height<=0)return;
        static const FSlateRoundedBoxBrush soft(Ink::White,8.f);
        static const FSlateRoundedBoxBrush square(Ink::White,0.f);
        Draw::MakeBox(list,layer,geom(x,y,width,height),round ? &soft:&square,FX,colour);
    }
    void disc(Pt p,float r,Ink colour){
        static const FSlateRoundedBoxBrush circle(Ink::White);
        Draw::MakeBox(list,layer,geom(p.X-r,p.Y-r,r*2,r*2),&circle,FX,colour);
    }
    float rightEdge() const { return w-CornerInset; }
    float cornerLeft() const { return rightEdge()-CornerWidth; }
    bool raceCard() const {
        return street.racing || (street.report>0. && street.result!=jd::Result::Caught);
    }
    float heatTop() const { return CornerTop+(raceCard()?120.f:0.f); }
    float timeTop() const { return heatTop()+(street.heat==jd::Heat::Free?0.f:49.f); }
    float patrolTop() const { return timeTop()+(driver.TimeNotice>0?43.f:0.f); }
    void path(TArray<Pt> points,Ink colour,float stroke=1) {
        if (points.Num()<2) return;
        Draw::MakeLines(list,layer,geom(0,0,w,h),MoveTemp(points),FX,colour,true,stroke);
    }
    void line(Pt p,Pt q,Ink colour,float stroke=1) {path({p,q},colour,stroke);}
    void arc(Pt p,float r,float a,float b,Ink colour,float stroke=1) {
        const int segments=1+int(std::abs(b-a)*r*.21f);
        TArray<Pt> pts;
        pts.Reserve(segments+1);
        for(int i=0;i<=segments;++i) pts.Add(p+ray(r,a+(b-a)*i/segments));
        path(MoveTemp(pts),colour,stroke);
    }
    void fill(Pt center,const TArray<Pt>& outline,Ink colour){
        const auto* brush=FCoreStyle::Get().GetBrush("WhiteBrush");
        const auto handle=FSlateApplication::Get().GetRenderer()->GetResourceHandle(*brush);
        const auto transform=geom(0,0,w,h).GetAccumulatedRenderTransform();
        TArray<FSlateVertex> verts;
        TArray<SlateIndex> indices;
        verts.Reserve(outline.Num()+1);
        indices.Reserve(outline.Num()*3);
        const auto tint=colour.ToFColor(true);
        auto vertex=[&](Pt p){
            verts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(transform,p,Pt(.5f,.5f),tint));
        };
        vertex(center);
        for(const auto& point:outline)vertex(point);
        for(int i=0;i<outline.Num();++i){
            indices.Add(0);
            indices.Add(SlateIndex(i+1));
            indices.Add(SlateIndex((i+1)%outline.Num()+1));
        }
        Draw::MakeCustomVerts(list,layer,handle,verts,indices,nullptr,0,0);
    }
    // Text is positioned by typographic centre, with 0 / .5 / 1 for left / centre / right.
    void label(float x,float y,const FString& text,float size,Ink colour=Paper,float align=0,
               const TCHAR* face=TEXT("Regular"),float maxWidth=0) {
        static const TSharedPtr<const FCompositeFont> Timing=MakeShared<FCompositeFont>(
            FName(TEXT("Time")),FPaths::ProjectContentDir()/TEXT("Type/BarlowCondensed-SemiBold.ttf"),
            EFontHinting::Default,EFontLoadingPolicy::LazyLoad);
        static const TSharedPtr<const FCompositeFont> Dial=MakeShared<FCompositeFont>(
            FName(TEXT("Dial")),FPaths::ProjectContentDir()/TEXT("Type/BarlowCondensed-BoldItalic.ttf"),
            EFontHinting::Default,EFontLoadingPolicy::LazyLoad);
        const bool clock=FCString::Strcmp(face,TEXT("Time"))==0;
        const bool dial=FCString::Strcmp(face,TEXT("Dial"))==0;
        FSlateFontInfo style=dial?FSlateFontInfo(Dial,size):clock?FSlateFontInfo(Timing,size):
            FCoreStyle::GetDefaultFontStyle(FName(face),size);
        Pt extent=fonts->Measure(FStringView(text),style);
        if(maxWidth>0 && extent.X>maxWidth){
            style.Size*=maxWidth/extent.X;
            extent=fonts->Measure(FStringView(text),style);
        }
        if(clock||dial)
            Draw::MakeText(list,layer,geom(x-extent.X*align+1,y-extent.Y*.5f+1.5f,extent.X+6,extent.Y+4),
                text,style,FX,alpha(InkBlack,.85f));
        Draw::MakeText(list,layer,geom(x-extent.X*align,y-extent.Y*.5f,extent.X+6,extent.Y+4),text,style,FX,colour);
    }
    void key(float x,float y,const TCHAR* k,const TCHAR* pad,float width=27,const TCHAR* binding=nullptr) {
        box(x,y-11,width,22,Paper,true);
        ++layer;
        // Resolve the same user-configured binding as AJDPilot. Compact face
        // button labels follow the Xbox layout used in the control reference.
        const TCHAR* action=binding?binding:(*k=='F'?TEXT("Confirm"):*k=='X'?TEXT("Cancel"):TEXT("Garage"));
        FString keyName;
        GConfig->GetString(TEXT("JingDrive.Bindings"),
            *(FString(action)+(driver.Pad?TEXT(".Pad"):TEXT(".Key"))),keyName,GInputIni);
        FKey remap{FName(*keyName)};
        FString value=driver.Pad ? pad:k;
        if(remap.IsValid()){
            if(remap==EKeys::Gamepad_FaceButton_Left)value=TEXT("X");
            else if(remap==EKeys::Gamepad_FaceButton_Right)value=TEXT("B");
            else if(remap==EKeys::Gamepad_FaceButton_Top)value=TEXT("Y");
            else if(remap==EKeys::Gamepad_FaceButton_Bottom)value=TEXT("A");
            else if(remap==EKeys::Gamepad_RightShoulder)value=TEXT("RB");
            else if(remap==EKeys::Gamepad_LeftShoulder)value=TEXT("LB");
            else if(remap==EKeys::Up || remap==EKeys::Gamepad_DPad_Up)value=TEXT("↑");
            else if(remap==EKeys::Down || remap==EKeys::Gamepad_DPad_Down)value=TEXT("↓");
            else value=remap.GetDisplayName().ToString();
        }
        label(x+width*.5f,y,value,11,InkBlack,.5f,TEXT("Bold"),width-5);
    }
    void checkIcon(Pt p,Ink colour){
        path({p+Pt(-7,0),p+Pt(-2,5),p+Pt(7,-5)},colour,1.9f);
    }
    void crossIcon(Pt p,Ink colour){
        line(p+Pt(-6,-6),p+Pt(6,6),colour,1.8f);
        line(p+Pt(-6,6),p+Pt(6,-6),colour,1.8f);
    }
    void backIcon(Pt p,Ink colour){
        path({p+Pt(0,-7),p+Pt(-7,0),p+Pt(0,7)},colour,1.9f);
        line(p+Pt(-7,0),p+Pt(7,0),colour,1.9f);
    }
    void trophyIcon(Pt p,Ink colour){
        path({p+Pt(-5,-7),p+Pt(5,-7),p+Pt(4,-1),p+Pt(0,2),
              p+Pt(-4,-1),p+Pt(-5,-7)},colour,1.55f);
        path({p+Pt(-5,-5),p+Pt(-8,-5),p+Pt(-7,-1),p+Pt(-4,0)},colour,1.4f);
        path({p+Pt(5,-5),p+Pt(8,-5),p+Pt(7,-1),p+Pt(4,0)},colour,1.4f);
        line(p+Pt(0,2),p+Pt(0,6),colour,1.55f);
        line(p+Pt(-4,6),p+Pt(4,6),colour,1.55f);
    }
    void flag(Pt p,Ink colour,float size=1.f) {
        line(p+Pt(0,-11)*size,p+Pt(0,13)*size,colour,1.7f*size);
        for(int row=0;row<3;row++)for(int i=0;i<4;i++) if ((row+i)%2==0)
            box(p.X+(1+i*5)*size,p.Y+(-10+row*5)*size,5*size,5*size,colour);
    }
    void galleryIcon(Pt p,Ink colour){
        path({p+Pt(-10,8),p+Pt(-10,-3),p+Pt(-3,-9),p+Pt(-3,-3),p+Pt(4,-9),p+Pt(4,-3),
              p+Pt(10,-9),p+Pt(10,8),p+Pt(-10,8)},colour,1.9f);
        line(p+Pt(-4,3),p+Pt(4,3),colour,2.4f);
    }
    void driftIcon(Pt p,Ink colour){
        arc(p,9.f,.2f,Pi*1.75f,colour,2.f);
        arc(p,5.f,.2f,Pi*1.75f,colour,1.5f);
        line(p+Pt(3,-9),p+Pt(10,-9),colour,2.f);
    }
    void garageIcon(Pt p,Ink colour) {
        path({p+Pt(-10,9),p+Pt(-10,-3),p+Pt(0,-10),p+Pt(10,-3),p+Pt(10,9)},colour,2);
        for(int i=0;i<3;i++) line(p+Pt(-6,-1+4*i),p+Pt(6,-1+4*i),colour,1.9f);
    }
    #include "DamageUI.inl"
    void paintIcon(Pt p,Ink tone){
        path({p+Pt(0,-11),p+Pt(7,-1),p+Pt(7,4),p+Pt(4,8),p+Pt(0,9),
              p+Pt(-4,8),p+Pt(-7,4),p+Pt(-7,-1),p+Pt(0,-11)},tone,1.7f);
        path({p+Pt(-4,2),p+Pt(-3,5),p+Pt(0,6)},tone,1.5f);
    }
    void wingIcon(Pt p,Ink tone){
        path({p+Pt(-13,-6),p+Pt(13,-6),p+Pt(10,-1),p+Pt(-10,-1),p+Pt(-13,-6)},tone,1.7f);
        line(p+Pt(-6,-1),p+Pt(-6,6),tone,1.7f);
        line(p+Pt(6,-1),p+Pt(6,6),tone,1.7f);
        line(p+Pt(-12,6),p+Pt(12,6),tone,1.7f);
    }
    void arrow(Pt p,float az,float size,Ink colour) {
        auto nose=p+ray(size,az);
        auto l=p+ray(size*.87f,az-2.38f),r=p+ray(size*.87f,az+2.38f);
        auto mid=p-ray(size*.24f,az);
        auto hull=TArray<Pt>({l,nose,r,mid,l});
        path(hull,alpha(InkBlack,.90f),4.f);
        ++layer;
        hull.Pop();
        fill(p,hull,colour);
    }
    void dial() {
        const float redline=FMath::Max(1000.f,float(car.setup.redline));
        const float fraction=FMath::Clamp(float(car.rpm)/redline,0.f,1.f);
        constexpr float warning=.88f;
        const Pt start(w-352,h-91),controlA(w-263,h-219),
            controlB(w-130,h-229),end(w-38,h-180);
        auto at=[&](float t){
            const float v=1.f-t;
            return start*(v*v*v)+controlA*(3.f*v*v*t)+controlB*(3.f*v*t*t)+end*(t*t*t);
        };
        auto inward=[&](float t){
            const float v=1.f-t;
            const auto along=(controlA-start)*(v*v)+(controlB-controlA)*(2.f*v*t)
                +(end-controlB)*(t*t);
            return Pt(-along.Y,along.X).GetSafeNormal();
        };
        auto sweep=[&](float from,float to,Ink colour,float stroke){
            if(to<=from)return;
            const int count=FMath::Max(1,FMath::CeilToInt((to-from)*40.f));
            TArray<Pt> points;
            points.Reserve(count+1);
            for(int i=0;i<=count;i++)points.Add(at(FMath::Lerp(from,to,float(i)/count)));
            path(MoveTemp(points),colour,stroke);
        };
        sweep(0.f,1.f,alpha(InkBlack,.68f),8.f);
        sweep(0.f,warning,alpha(Lime,.18f),3.f);
        sweep(warning,1.f,alpha(Hot,.27f),2.f);
        const float live=FMath::Min(fraction,warning);
        sweep(0.f,live,alpha(Lime,.10f),19.f);
        sweep(0.f,live,alpha(Lime,.23f),10.f);
        sweep(0.f,live,ActiveArc,4.f);
        sweep(warning,fraction,alpha(Hot,.21f),13.f);
        sweep(warning,fraction,Hot,4.f);
        ++layer;
        for(int rpm=0;rpm<=redline;rpm+=250){
            const bool major=rpm%1000==0;
            const float progress=rpm/redline;
            const Pt p=at(progress),normal=inward(progress);
            const Ink tone=progress>=warning?Hot:progress<=live?Lime:Quiet;
            line(p+normal*5.f,p+normal*(major?13.f:9.f),
                 alpha(tone,major?.80f:.32f),major?1.45f:.85f);
            if(major){
                const Pt k=p+normal*22.f;
                label(k.X,k.Y,FString::FromInt(rpm/1000),14.f,
                    alpha(tone,.81f),.5f,TEXT("Dial"));
            }
        }
        const Pt needle=at(fraction),normal=inward(fraction);
        line(needle-normal*4.f,needle+normal*5.f,fraction>=warning?Hot:Paper,2.4f);
        ++layer;
        const int speed=FMath::RoundToInt(std::hypot(car.u,car.v)*3.6);
        const float y=h-106.f;
        label(w-220,y,FString::Printf(TEXT("%03d"),speed),62.f,Paper,.5f,TEXT("Dial"),113.f);
        label(w-153,y+15,TEXT("km/h"),15.f,Paper,0,TEXT("Dial"));
        box(w-96,y-22,54,49,alpha(Lime,.58f),true);
        ++layer;
        box(w-94.5f,y-20.5f,51,46,alpha(InkBlack,.89f),true);
        ++layer;
        const FString gear=car.gear<0?FString(TEXT("R")):car.gear==0?FString(TEXT("N")):FString::FromInt(car.gear);
        label(w-69,y+1.f,gear,29.f,ActiveArc,.5f,TEXT("Dial"));
        assistIcons();
    }
    void assistIcon(int assist,Pt p,Ink tone){
        switch(assist){
        case 0:
            arc(p,9.f,0.f,2*Pi,tone,1.55f);
            path({p+Pt(1,-6),p+Pt(-4,0),p+Pt(1,0),p+Pt(-1,6),p+Pt(5,-1),
                p+Pt(1,-1),p+Pt(1,-6)},tone,1.35f);
            break;
        case 1:
            bodyIcon(p+Pt(0,-4),tone);
            for(float x:{-8.f,8.f})path({p+Pt(x,6),p+Pt(x-2,9),p+Pt(x+1,12)},tone,1.5f);
            break;
        case 2:
            brakeIcon(p,tone);
            break;
        }
    }
    void assistIcons(){
        const bool enabled[]={car.tc.enabled,car.escEnabled,car.absEnabled};
        const bool active[]={car.tc.reduction>.025 || *std::max_element(car.tcBrakeNm,car.tcBrakeNm+4)>8.,
            *std::max_element(car.escBrakeNm,car.escBrakeNm+4)>8.,
            *std::max_element(car.absReleaseNm,car.absReleaseNm+4)>8.};
        for(int i=0;i<UE_ARRAY_COUNT(enabled);++i){
            if(!enabled[i] && driver.AssistNotice<=0.)continue;
            const Pt p(w-242.f+39.f*i,h-49.f);
            const Ink tone=enabled[i]?(active[i]?Amber:Lime):Quiet;
            disc(p,15.f,alpha(InkBlack,.62f));
            ++layer;
            assistIcon(i,p,tone);
            if(!enabled[i])line(p+Pt(-10,10),p+Pt(10,-10),tone,1.8f);
        }
    }
    // Clip to the circular lens in screen space so even a long link with both
    // endpoints offscreen correctly appears while passing the player's position.
    bool clip(Pt& a,Pt& b,Pt centre,float radius) const {
        Pt v=b-a,offset=a-centre;
        float q=v.SizeSquared(),proj=Pt::DotProduct(v,offset);
        float d=proj*proj-q*(offset.SizeSquared()-radius*radius);
        if(d<=0 || q<.0001f)return false;
        const float root=std::sqrt(d);
        float left=FMath::Max(0.f,(-proj-root)/q),right=FMath::Min(1.f,(-proj+root)/q);
        if(left>=right)return false;
        b=a+v*right; a+=v*left;
        return true;
    }
    void lapIcon(Pt p,Ink tone){
        arc(p,9.f,-Pi*.32f,Pi*1.42f,tone,1.9f);
        path({p+Pt(-5,-13),p+Pt(1,-9),p+Pt(-5,-5)},tone,1.9f);
    }
    static constexpr int ClearRoute=jd::destinationCount+jd::roadsideServiceCount;
    void placeIcon(int i,Pt p,Ink tone){
        if(i==ClearRoute)crossIcon(p,tone);
        else if(i>=jd::destinationCount)wrench(p,tone);
        else if(i==jd::northLoopDestination || i==jd::southLoopDestination)lapIcon(p,tone);
        else if(i==4)driftIcon(p,tone);
        else if(i==3)galleryIcon(p,tone);
        else flag(p-Pt(7,0),tone,.76f);
    }
    jd::Node waypoint(int i) const {
        if(i<jd::destinationCount)return jd::place(jd::navigationNode(i));
        return jd::serviceZones()[jd::meetingCount+i-jd::destinationCount].centre;
    }
    FString placeName(int i) const {
        if(i==ClearRoute)return TEXT("清除导航");
        if(i<jd::destinationCount)return i==3?TEXT("798 艺术区 · 刺猬咖啡"):Places[i];
        return UTF8_TO_TCHAR(jd::serviceZones()[jd::meetingCount+i-jd::destinationCount].name);
    }
    int navCount() const {return int(street.nav.size())+int(street.serviceTarget>=0);}
    jd::Node navPoint(int i) const {
        return i<int(street.nav.size())?jd::place(street.nav[i]):waypoint(jd::destinationCount+street.serviceTarget);
    }
    void map(bool full) {
        const Pt center(full?w*.43f:139.f,full?h*.5f:h-153.f);
        constexpr float radius=100.f;
        float zoom=full ? FMath::Min((h-130)/3480.f,(w-700.f)/3060.f):.42f;
        float spin=full ? 0.f:float(-car.yaw)-Pi*.5f;
        Pt ex=ray(zoom,spin),ey(-ex.Y,ex.X);
        jd::Node origin=full ? jd::Node{200,-1160}:pos;
        auto project=[&](jd::Node p){return center+ex*float(p.x-origin.x)+ey*float(p.y-origin.y);};
        auto road=[&](Pt a,Pt b,Ink c,float size) {
            if(full || clip(a,b,center,radius-size*.5f)) line(a,b,c,size);
        };
        auto inside=[&](Pt p,float border){return full || (p-center).Size()<radius-border;};
        if(full){
            box(0,0,w,h,alpha(Panel,.91f));
            ++layer;
            for(int i=-4;i<=6;i++)
                line(project({i*250.,-2860}),project({i*250.,524}),alpha(Quiet,.065f));
            for(int i=-11;i<=1;i++)
                line(project({-960,i*250.}),project({1500,i*250.}),alpha(Quiet,.065f));
            label(project({-840,-820}).X,project({-840,-820}).Y,TEXT("老城"),12,Quiet);
            label(project({-610,-2680}).X,project({-610,-2680}).Y,TEXT("燕山"),12,Quiet);
            float x=73,y=h-88;
            line(Pt(x,y),Pt(x+500*zoom,y),Paper,2);
            for(int i=0;i<=2;i++)line(Pt(x+i*250*zoom,y-4),Pt(x+i*250*zoom,y+4),Paper,2);
            label(x,y+23,TEXT("0"),10,Quiet);
            label(x+500*zoom,y+23,TEXT("500 m"),10,Quiet,1);
            label(x,58,TEXT("北 京"),23,Paper,0,TEXT("Bold"));
            label(x,151,TEXT("N"),10,Paper,.5f,TEXT("Bold"));
            arrow(Pt(x,185),-Pi*.5f,12,Paper);
        } else {
            disc(center,radius+1,alpha(InkBlack,.58f));
            ++layer;
            arc(center,radius+2.f,0,2*Pi,alpha(Lime,.06f),4.f);
            arc(center,radius+1,0,2*Pi,alpha(Paper,.23f),1.f);
            arc(center,radius+1,-1.68f,.97f,alpha(Lime,.71f),1.5f);
        }
        ++layer;
        for(const auto& r:jd::roads()) {
            auto a=jd::place(r.a),b=jd::place(r.b);
            if(!full && (std::min(a.x,b.x)>pos.x+260 || std::max(a.x,b.x)<pos.x-260 ||
                         std::min(a.y,b.y)>pos.y+260 || std::max(a.y,b.y)<pos.y-260))continue;
            const bool overpass=r.elevated && r.run!=jd::BridgeRun::East;
            const bool otherLayer=!full && overpass!=street.westDeck;
            const Ink tone=r.elevated?alpha(Paper,full?.86f:otherLayer?.19f:.64f):
                alpha(Quiet,full?.55f:otherLayer?.11f:r.width>=14?.36f:.25f);
            const float thickness=float(r.width)*(full?.152f:.38f);
            const int pieces=r.curved?5:1;
            Pt last=project(a);
            for(int k=1;k<=pieces;++k){
                const Pt next=project(k==pieces?b:jd::roadPoint(r,double(k)/pieces));
                road(last,next,tone,thickness);
                last=next;
            }
        }
        ++layer;
        auto route=[&](Ink colour,float width){
            Pt previous=project(pos);
            for(int i=0;i<navCount();++i){
                Pt target=project(navPoint(i));
                road(previous,target,colour,width);
                previous=target;
            }
        };
        if(!full)route(alpha(Route,.19f),9.f);
        route(Route,full?3.2f:4.1f);
        ++layer;
        const int chosen=full?driver.MapTarget:street.serviceTarget>=0?
            jd::destinationCount+street.serviceTarget:street.destination;
        if(full && (chosen==jd::northLoopDestination || chosen==jd::southLoopDestination)){
            const auto& lap=jd::loopCourse(chosen==jd::northLoopDestination?jd::northLoopMeet:jd::southLoopMeet);
            for(int i=1;i<int(lap.size());++i)
                line(project(jd::place(lap[i-1])),project(jd::place(lap[i])),Lime,3.f);
        }
        for(int i=0;i<ClearRoute;++i){
            Pt q=project(waypoint(i));
            const bool selected=i==chosen,service=i>=jd::destinationCount;
            if(!inside(q,14) || (!full && (q-center).Size()<23))continue;
            const bool upper=i==jd::northLoopDestination || i==jd::southLoopDestination;
            if(!full && !selected && upper!=street.westDeck)continue;
            const Ink tone=selected?Lime:service?Service:Paper;
            if(selected)arc(q,full?20.f:15.f,0,2*Pi,Lime,1.9f);
            const bool occupied=(project(pos)-q).Size()<19;
            if(!occupied){
                disc(q,service?11.5f:13.f,InkBlack);
                ++layer;
                placeIcon(i,q,tone);
            }
        }
        // Keep unselected pins compact. Only the highlighted destination
        // gets a callout, leaving the closely spaced junctions legible.
        if(full && chosen>=0 && chosen<ClearRoute){
            const Pt q=project(waypoint(chosen));
            const bool west=chosen==jd::northLoopDestination || chosen==jd::southLoopDestination ||
                            chosen==jd::destinationCount+1;
            const float dx=chosen==3?-201.f:west?-154.f:26.f;
            const float width=chosen==3?175.f:128.f;
            ++layer;
            box(q.X+dx,q.Y-15,width,30,alpha(InkBlack,.94f),true);
            ++layer;
            label(q.X+dx+width*.5f,q.Y,placeName(chosen),14,Lime,.5f,TEXT("Regular"),width-10);
        }
        ++layer;
        for(int i=0;i<jd::Street::firstCivilian;i++) {
            const auto& bot=street.cars[i];
            if(!bot.visible || (i>0 && (!street.wanted()|| i>street.policeCount)))continue;
            Pt q=project(bot.p);
            if(!inside(q,8))continue;
            const Ink tone=i==0?Cool:bot.outOfService?Quiet:bot.stun>0.?Amber:Hot;
            disc(q,8,alpha(tone,.17f));
            disc(q,5,InkBlack);
            if(i>0 && !bot.outOfService){
                path({q+Pt(-4,-3),q+Pt(0,-5),q+Pt(4,-3),q+Pt(3,2),
                    q+Pt(0,5),q+Pt(-3,2),q+Pt(-4,-3)},tone,1.4f);
                disc(q,1.65f,tone);
            }else disc(q,3.3f,tone);
            if(i>0 && bot.outOfService)line(q+Pt(-4,4),q+Pt(4,-4),InkBlack,1.8f);
        }
        ++layer;
        arrow(project(pos),float(car.yaw)+spin,full ? 12:13,Paper);
        if(full) {
            const float x=w-405,y=h*.5f-335;
            constexpr float stride=34.f;
            const float footer=y+117.f+stride*ClearRoute;
            label(x,y,TEXT("目的地"),20,Paper);
            label(x+129,y,clockText(),17,Quiet,.5f,TEXT("Time"));
            label(x+327,y,FString::Printf(TEXT("%d CR"),street.credits),14,Lime,1,TEXT("Bold"));
            line(Pt(x,y+28),Pt(x+327,y+28),Grid);
            for(int i=0;i<=ClearRoute;i++){
                const bool selected=i==driver.MapTarget;
                const bool service=i>=jd::destinationCount && i<ClearRoute;
                const float k=y+53+stride*i+(i>=jd::destinationCount?12.f:0.f);
                if(i==jd::destinationCount)line(Pt(x,k-23),Pt(x+327,k-23),Grid);
                if(selected){box(x-10,k-16,350,32,alpha(Lime,.12f),true);box(x-10,k-16,3,32,Lime);}
                ++layer;
                placeIcon(i,Pt(x+17,k),selected?Lime:service?Service:Quiet);
                label(x+48,k,placeName(i),15,selected?Paper:Quiet,0,TEXT("Regular"),205);
                if(i!=ClearRoute)label(x+323,k,distance(jd::dist(pos,waypoint(i))),13,Quiet,1);
            }
            line(Pt(x,footer-29),Pt(x+327,footer-29),Grid);
            if(!street.racing){
                key(x,footer,TEXT("F"),TEXT("X")); checkIcon(Pt(x+43,footer),Lime);
            }else flag(Pt(x+10,footer),Lime,.74f);
            key(x+86,footer,TEXT("X"),TEXT("B")); backIcon(Pt(x+129,footer),Paper);
            wrench(Pt(84,h-238),Service);
            flag(Pt(75,h-200),Paper);
            lapIcon(Pt(84,h-162),Lime);
            label(112,h-238,TEXT("驶过自动维修"),13,Quiet);
            label(112,h-200,TEXT("冲刺起点"),13,Quiet);
            label(112,h-162,TEXT("立交环赛"),13,Quiet);
        } else {
            Pt north=center-ray(radius-12,spin+Pi*.5f);
            disc(north,10,InkBlack); ++layer;
            label(north.X,north.Y,TEXT("N"),9,Paper,.5f,TEXT("Bold"));
        }
    }
    void turnIcon(Pt c,float angle){
        const float sign=angle<0.f?-1.f:1.f;
        auto at=[&](float x,float y){return c+Pt(x*sign,y);};
        if(std::abs(angle)>2.3f){
            path({at(-9,12),at(-9,-2),at(-7,-7),at(0,-10),
                at(7,-7),at(9,-2),at(9,9)},Lime,3.f);
            path({at(3,2),at(9,9),at(15,2)},Lime,3.f);
        }else{
            path({at(-9,12),at(-9,1),at(-7,-3),at(-3,-5),at(12,-5)},Lime,3.f);
            path({at(6,-11),at(12,-5),at(6,1)},Lime,3.f);
        }
    }
    void navigation(){
        if(!navCount() || street.countdown>0)return;
        // Keep straight approach segments until the first turn the driver needs.
        jd::Node prev=pos;
        float heading=0.f,turn=0.f;
        double meters=0.;
        bool finish=true;
        for(int i=0;i<navCount();++i){
            const auto p=navPoint(i);
            const double span=jd::dist(prev,p);
            if(span<1.)continue;
            const float next=float(jd::bearing(prev,p));
            if(meters<1.){
                heading=next;
                if(std::abs(jd::wrap(next-car.yaw))>1.25){
                    turn=float(jd::wrap(next-car.yaw));finish=false;
                    meters=span;break;
                }
            }else if(std::abs(jd::wrap(next-heading))>.36){
                turn=float(jd::wrap(next-heading));finish=false;
                break;
            }
            meters+=span;prev=p;
        }
        const float x=w*.5f,y=CornerTop+25.f;
        box(x-80,CornerTop,160,50,Panel,true);
        ++layer;
        if(finish && street.serviceTarget>=0)wrench(Pt(x-53,y),Service);
        else if(finish)flag(Pt(x-59,y),Lime,.97f);
        else turnIcon(Pt(x-53,y),turn);
        label(x+17,y,distance(meters),23.f,Paper,.5f,TEXT("Bold"),101.f);
    }
    void timingIcon(Pt p,Ink tone){
        arc(p,6.f,0,2*Pi,tone,1.6f);
        line(p+Pt(-2,-8),p+Pt(2,-8),tone,1.5f);
        line(p,p+Pt(2.7f,-3.5f),tone,1.5f);
    }
    void event(){
        const float x=cornerLeft(),right=rightEdge(),y=CornerTop;
        if(street.racing){
            const int total=int(street.course.size())-1;
            const int done=FMath::Clamp(street.checkpoint-1,0,total);
            double remaining=jd::dist(pos,jd::place(street.course[street.checkpoint]));
            double length=0.;
            for(int i=1;i<=total;++i){
                const double span=jd::dist(jd::place(street.course[i-1]),jd::place(street.course[i]));
                length+=span;
                if(i>street.checkpoint)remaining+=span;
            }
            const float progress=FMath::Clamp(float(1.-remaining/FMath::Max(1.,length)),0.f,1.f);
            box(x,y,CornerWidth,108,Panel,true);
            ++layer;
            trophyIcon(Pt(x+19,y+22),Lime);
            label(x+34,y+23,FString::FromInt(street.rank),25.f,Paper,0,TEXT("Dial"));
            label(x+52,y+26,TEXT("/2"),15.f,Quiet,0,TEXT("Dial"));
            const bool circuit=street.lapCount()>1;
            if(circuit)lapIcon(Pt(right-76,y+22),Lime);
            else flag(Pt(right-88,y+22),Lime,.59f);
            label(right-14,y+22,FString::Printf(TEXT("%d / %d"),circuit?street.currentLap():done,
                  circuit?street.lapCount():total),16.f,Paper,1,TEXT("Bold"));
            timingIcon(Pt(x+21,y+53),Lime);
            label(right-15,y+55,raceTime(street.timer),28.f,Paper,1,TEXT("Dial"));
            const double best=street.best[street.event];
            trophyIcon(Pt(x+21,y+81),Quiet);
            label(right-15,y+81,best>0.?raceTime(best):FString(TEXT("—")),16.f,Quiet,1,TEXT("Time"));
            box(x+14,y+99,CornerWidth-28,2,Grid);
            box(x+14,y+99,(CornerWidth-28)*progress,2,Lime);
            if(driver.QuitHold>0.){
                constexpr float prompt=36.f;
                ++layer;
                box(prompt,y,95,46,Panel,true);
                key(prompt+13,y+23,TEXT("X"),TEXT("B"));
                crossIcon(Pt(prompt+67,y+23),Amber);
                arc(Pt(prompt+26.5f,y+23),17,-Pi*.5f,
                    2*Pi*FMath::Clamp(float(driver.QuitHold),0.f,1.f)-Pi*.5f,Lime,2.1f);
            }
            if(street.countdown>0. || street.timer<.72){
                const Pt mid(w*.5f,h*.245f);
                const bool go=street.countdown<=0.;
                const int stage=int(std::ceil(street.countdown));
                ++layer;
                box(mid.X-46,mid.Y-36,92,74,Panel,true);
                ++layer;
                label(mid.X,mid.Y,go?FString(TEXT("GO")):FString::FromInt(stage),
                      go?36.f:50.f,go?Lime:Paper,.5f,TEXT("Bold"));
            }
        }else if(raceCard()){
            const bool finished=street.result==jd::Result::Finished;
            box(x,y,CornerWidth,finished?98:51,Panel,true);
            ++layer;
            if(finished){
                trophyIcon(Pt(x+22,y+23),Lime);
                label(x+40,y+24,FString::FromInt(street.rank),23.f,Paper,0,TEXT("Dial"));
                label(right-14,y+24,FString::Printf(TEXT("+%d CR"),street.winnings),15.f,Lime,1,TEXT("Bold"));
                timingIcon(Pt(x+22,y+68),Lime);
                label(right-14,y+68,raceTime(street.timer),26.f,Paper,1,TEXT("Dial"));
            }else crossIcon(Pt(x+29,y+25),Amber);
        }else if(street.nearby>=0 && !street.wanted() && street.heat!=jd::Heat::Busted){
            constexpr float left=36.f;
            const int i=street.nearby;
            box(left,y,271,83,Panel,true);
            ++layer;
            if(i==jd::northLoopMeet || i==jd::southLoopMeet)lapIcon(Pt(left+25,y+25),Lime);
            else flag(Pt(left+18,y+25),Lime,.78f);
            if(i==jd::northLoopMeet || i==jd::southLoopMeet){
                const auto& lap=jd::loopCourse(i);
                const double offset=jd::wrap(jd::bearing(jd::place(lap[0]),jd::place(lap[1]))-car.yaw);
                arrow(Pt(left+239,y+64),float(offset)-Pi*.5f,9.f,std::abs(offset)>1.57?Amber:Lime);
            }
            label(left+45,y+24,Events[i].name,17.f);
            label(left+254,y+25,Events[i].place,12.f,Quiet,1.f);
            line(Pt(left+16,y+45),Pt(left+254,y+45),Grid);
            if(std::abs(car.u)<2.){
                key(left+16,y+64,TEXT("F"),TEXT("X"));
                flag(Pt(left+56,y+64),Lime,.66f);
            }else brakeIcon(Pt(left+32,y+64),Quiet);
            if(std::abs(car.u)<.6){
                key(left+87,y+64,TEXT("G"),TEXT("RB"),29.f);
                garageIcon(Pt(left+131,y+64),Lime);
            }
        }
    }
    void star(Pt p,float radius,Ink colour,bool lit){
        TArray<Pt> outline;
        outline.Reserve(11);
        for(int i=0;i<10;i++)outline.Add(p+ray(radius*(i%2?.44f:1.f),-Pi*.5f+i*Pi*.2f));
        if(lit)fill(p,outline,colour);
        const Pt first=outline[0];
        outline.Add(first);
        if(lit)path(outline,alpha(colour,.13f),7.f);
        else path(outline,alpha(InkBlack,.66f),3.1f);
        path(MoveTemp(outline),alpha(colour,lit?.80f:.78f),lit?1.f:1.15f);
    }
    void heat(){
        using Heat=jd::Heat;
        if(street.heat==Heat::Free)return;
        const float x=cornerLeft(),y=heatTop();
        const bool searching=street.heat==Heat::Search;
        const bool escaped=street.heat==Heat::Escaped;
        // Read-only intensity: detection = 1, pursuit = 2, backup = +1,
        // sustained pursuit after 24 s = +1, peak near arrest or after 36 s = 5.
        const int active=escaped?0:street.heat==Heat::Alert?1:
            street.arrest>=1.5||street.heatTime>=36.?5:
            2+(street.policeCount>1?1:0)+(street.heatTime>=24.?1:0);
        const Ink accent=searching?alpha(Lime,.54f):Lime;
        for(int i=0;i<5;++i)
            star(Pt(rightEdge()-15.f-34.f*(4-i),y+15.f),14.f,i<active?accent:Quiet,i<active);
        if(escaped)checkIcon(Pt(x+29,y+15),Lime);
        const float progress=searching?FMath::Clamp(float((11.-street.hidden)/8.5),0.f,1.f):
            FMath::Clamp(float(street.arrest/3.),0.f,1.f);
        const float trackWidth=168.f;
        const float start=rightEdge()-trackWidth;
        line(Pt(start,y+36),Pt(rightEdge(),y+36),alpha(InkBlack,.57f),3.f);
        line(Pt(start,y+36),Pt(rightEdge(),y+36),alpha(Lime,.43f),1.f);
        if(progress>0.f)
            line(Pt(start,y+36),Pt(start+trackWidth*progress,y+36),accent,1.8f);
    }
    void gameMenu(){
        constexpr float width=430.f,height=459.f;
        const float left=(w-width)*.5f,top=(h-height)*.5f,right=left+width;
        box(0,0,w,h,alpha(InkBlack,.61f));
        ++layer;
        box(left+2,top+7,width,height,alpha(InkBlack,.58f),true);
        box(left,top,width,height,alpha(Lime,.32f),true);
        ++layer;
        box(left+1,top+1,width-2,height-2,alpha(Panel,.94f),true);
        ++layer;
        box(left+28,top+28,4,18,Lime);
        box(left+37,top+28,4,18,Lime);
        label(left+55,top+37,TEXT("暂停"),25,Paper,0,TEXT("Bold"));
        line(Pt(left+24,top+64),Pt(right-24,top+64),Grid);

        const TCHAR* const rows[]={TEXT("继续游戏"),TEXT("运动牵引力控制 (TC)"),TEXT("车身稳定控制 (ESC)"),
            TEXT("防抱死制动 (ABS)"),TEXT("返回集结中心"),TEXT("退出游戏")};
        const bool enabled[]={car.tc.enabled,car.escEnabled,car.absEnabled};
        for(int i=0;i<UE_ARRAY_COUNT(rows);++i){
            const float y=top+97.f+53.f*i;
            const bool selected=driver.GameMenuRow==i;
            const bool exit=i==5;
            const Ink accent=exit?Hot:Lime;
            const Ink tone=selected?accent:Quiet;
            if(selected){
                box(left+13,y-22,width-26,44,alpha(accent,.14f),true);
                box(left+13,y-18,3,36,accent);
            }
            const Pt p(left+43,y);
            disc(p,17.f,alpha(InkBlack,.69f));
            if(i>0 && i<4){
                const bool on=enabled[i-1];
                const Ink switchTone=on?Lime:Quiet;
                box(right-64,y-9,39,18,alpha(switchTone,on?.23f:.14f),true);
                ++layer;
                assistIcon(i-1,p,tone);
                disc(Pt(right-(on?35.f:54.f),y),5.5f,switchTone);
                label(right-77,y,on?TEXT("开启"):TEXT("关闭"),12,switchTone,1.f);
            }else{
                ++layer;
                if(exit){
                    path({p+Pt(-1,-9),p+Pt(-8,-9),p+Pt(-8,9),p+Pt(-1,9)},tone,1.7f);
                    line(p+Pt(-3,0),p+Pt(10,0),tone,1.7f);
                    path({p+Pt(5,-5),p+Pt(10,0),p+Pt(5,5)},tone,1.7f);
                }else if(i==4){
                    garageIcon(p,tone);
                    if(!driver.Pad)key(right-83,y,TEXT("Home"),TEXT(""),56.f,TEXT("ReturnToMeet"));
                }else path({p+Pt(-4,-8),p+Pt(8,0),p+Pt(-4,8),p+Pt(-4,-8)},tone,1.8f);
            }
            label(left+74,y,rows[i],17,selected?Paper:Quiet,0,selected?TEXT("Bold"):TEXT("Regular"));
        }

        line(Pt(left+24,top+394),Pt(right-24,top+394),Grid);
        const float footer=top+426.f;
        key(left+25,footer,TEXT("↑"),TEXT("↑"),23,TEXT("Up"));
        key(left+52,footer,TEXT("↓"),TEXT("↓"),23,TEXT("Down"));
        label(left+86,footer,TEXT("选择"),12,Quiet);
        key(left+159,footer,TEXT("F"),TEXT("X"));
        label(left+197,footer,TEXT("确认"),12,Quiet);
        key(left+270,footer,TEXT("X"),TEXT("B"));
        label(left+308,footer,TEXT("返回"),12,Quiet);
    }
    void respawnNotice(const FSlateBrush& card){
        const bool wreck=driver.Wrecked();
        box(0,0,w,h,Ink::Black);
        ++layer;
        if(!card.GetResourceObject()){
            label(w*.5f,h*.44f,wreck?TEXT("WRECKED"):TEXT("BUSTED"),64,Lime,.5f,TEXT("Dial"));
            label(w*.5f,h*.53f,TEXT("即将返回集结中心"),18,Paper,.5f);
            box(w*.38f,h*.58f,w*.24f*driver.RespawnProgress(),4,Lime);
            return;
        }
        // Both supplied images are 1672 x 941. Keep the title and the car
        // intact even on tall windows. Only replace the baked progress strip.
        constexpr float width=1672.f,height=941.f;
        const float ratio=FMath::Min(w/width,h/height);
        const float left=.5f*(w-width*ratio),top=.5f*(h-height*ratio);
        Draw::MakeBox(list,layer,geom(left,top,width*ratio,height*ratio),&card);
        const float x=left+(wreck?666.f:168.f)*ratio;
        const float y=top+(wreck?357.f:450.f)*ratio;
        const float span=(wreck?340.f:306.f)*ratio;
        ++layer;
        box(x-2*ratio,y-2*ratio,span+4*ratio,12*ratio,Ink::FromSRGBColor(wreck?FColor(27,29,29):FColor(7,9,10)));
        ++layer;
        box(x,y,span,8*ratio,Ink::FromSRGBColor(FColor(104,108,106)),true);
        ++layer;
        box(x+1.6f*ratio,y+1.6f*ratio,span-3.2f*ratio,4.8f*ratio,Ink::FromSRGBColor(FColor(23,26,25)),true);
        ++layer;
        box(x,y,span*driver.RespawnProgress(),8*ratio,Ink::FromSRGBColor(FColor(113,249,0)),true);
    }
    void garage(){
        const auto& look=driver.Look;
        const auto& spec=jd::Sim::spec(look.model);
        const TCHAR* const paint[]={TEXT("金属银"),TEXT("朱红"),TEXT("石青")};
        const TCHAR* const rim[]={TEXT("亮银"),TEXT("石墨"),TEXT("香槟金")};
        FString values[]={FString(UTF8_TO_TCHAR(jd::Sim::name(look.model))),
             paint[look.paint],rim[look.rim],!driver.WingCompatible ? TEXT("—"):look.wing ? TEXT("安装"):TEXT("拆下")};
        float left=44,top=h*.5f-230;
        box(left,top,383,455,alpha(Panel,.85f),true); ++layer;
        float x=left+24;
        garageIcon(Pt(x+12,top+37),Lime);
        if(driver.RepairNotice>0.){
            const float a=FMath::Clamp(float(driver.RepairNotice)*2.2f,0.f,1.f);
            wrench({x+60,top+37},alpha(Lime,a));
            checkIcon({x+87,top+37},alpha(Lime,a));
        }
        label(x+333,top+37,FString::Printf(TEXT("%02d   /   %02d"),look.model+1,jd::Sim::count()),13,Quiet,1,TEXT("Bold"));
        line(Pt(x,top+69),Pt(x+333,top+69),Grid);
        for (int i=0;i<4;i++){
            const float y=top+103+i*53;
            const bool current=driver.MenuRow==i;
            if(current){
                box(left+10,y-23,363,46,alpha(Lime,.10f),true);
                box(left+10,y-21,3,42,Lime);
                if(i!=3 || driver.WingCompatible) for (int sign:{-1,1}) {
                    Pt q(sign<0 ? x+65:x+330,y);
                    path({q+Pt(-sign*5,-6),q,q+Pt(-sign*5,6)},Lime,2);
                }
            }
            ++layer;
            const Pt icon(x+12,y);
            const Ink tone=current?Lime:Quiet;
            switch(i){
            case 0: bodyIcon(icon,tone); break;
            case 1: paintIcon(icon,tone); break;
            case 2: tyreIcon(icon,tone); break;
            case 3: wingIcon(icon,tone); break;
            }
            label(x+194,y,values[i],14,Paper,.5f,TEXT("Bold"),232);
        }
        line(Pt(x,top+298),Pt(x+333,top+298),Grid);
        label(x,top+327,spec.frontDrive<=0 ? TEXT("后驱") : spec.frontDrive>=1 ? TEXT("前驱"):TEXT("四驱"),14,Quiet);
        label(x+172,top+327,FString::Printf(TEXT("%.0f kW"),spec.powerKW),14,Paper,.5f,TEXT("Bold"));
        label(x+333,top+327,FString::Printf(TEXT("%.0f kg"),spec.mass),14,Paper,1,TEXT("Bold"));
        key(x,top+400,TEXT("F"),TEXT("X")); checkIcon(Pt(x+43,top+400),Lime);
        key(x+104,top+400,TEXT("X"),TEXT("B")); backIcon(Pt(x+147,top+400),Paper);
    }
#if !UE_BUILD_SHIPPING
    void telemetry() {
        constexpr float Deg=Pi/180.f;
        const float x=55.f,y=street.nearby>=0 || driver.QuitHold>0?144.f:66.f;
        box(x-18,y-23,368,392,alpha(InkBlack,.91f),true);
        ++layer;
        label(x,y,TEXT("车辆遥测"),14,Lime);
        label(x+331,y,FString::Printf(TEXT("%.1f FPS"),driver.FPS),13,Paper,1,TEXT("Bold"));
        auto row=[&](const TCHAR* name,const FString& value,float dy){
            label(x,y+dy,name,11,Quiet);
            label(x+331,y+dy,value,11,Paper,1,TEXT("Bold"));
        };
        const auto raw=driver.Raw;
        row(TEXT("输入  /  油 · 刹 · 舵"),FString::Printf(TEXT("%3.0f%%     %3.0f%%     %+.2f"),
            raw.throttle*100,raw.brake*100,raw.steer),32);
        row(TEXT("实际  /  油 · 刹 · 转角"),FString::Printf(TEXT("%3.0f%%     %3.0f%%     %+.1f°"),
            car.throttle*100,car.brake*100,car.steer/Deg),55);
        row(TEXT("侧偏  /  车 · 前 · 后"),FString::Printf(TEXT("%+.1f°     %+.1f°     %+.1f°"),
             car.beta/Deg,car.frontSlip/Deg,car.rearSlip/Deg),78);
        row(TEXT("横摆  /  转速"),FString::Printf(TEXT("%+.1f°/s     %.0f rpm"),car.r/Deg,car.rpm),101);
        line(Pt(x,y+119),Pt(x+331,y+119),Grid);
        label(x,y+136,TEXT("轮位"),11,Quiet);
        label(x+103,y+136,TEXT("载荷 N"),11,Quiet,1);
        label(x+169,y+136,TEXT("滑移率"),11,Quiet,1);
        label(x+234,y+136,TEXT("侧偏角"),11,Quiet,1);
        label(x+331,y+136,car.absEnabled?TEXT("ABS 卸压 N·m"):TEXT("ABS 关闭"),11,Quiet,1);
        const TCHAR* const wheel[]={TEXT("FL"),TEXT("FR"),TEXT("RL"),TEXT("RR")};
        for (int k=0;k<4;k++){
            float v=y+159+20*k;
            label(x,v,wheel[k],11,Paper);
            label(x+103,v,FString::Printf(TEXT("%.0f"),car.load[k]),11,Paper,1);
            label(x+169,v,FString::Printf(TEXT("%+.1f%%"),car.slip[k]*100),11,Paper,1);
            label(x+234,v,FString::Printf(TEXT("%+.1f°"),car.angle[k]/Deg),11,Paper,1);
            const FString release=car.absEnabled?FString::Printf(TEXT("%.0f"),car.absReleaseNm[k]):FString(TEXT("—"));
            label(x+331,v,release,11,car.absEnabled && car.absReleaseNm[k]>8.?Amber:Paper,1);
        }
        line(Pt(x,y+237),Pt(x+331,y+237),Grid);
        row(driver.Pad ? TEXT("手柄"):TEXT("键盘"),driver.Rumbling ? TEXT("震动开启"):TEXT("震动关闭"),259);
        const auto& d=car.damage;
        row(TEXT("可用动力  /  引擎损伤  /  冷却损伤"),
            FString::Printf(TEXT("%.0f%%   %.0f%%   %.0f%%"),d.power*100,d.engine*100,d.cooling*100),282);
        row(TEXT("轮损  /  左前 · 右前 · 左后 · 右后"),
            FString::Printf(TEXT("%.0f%%  %.0f%%  %.0f%%  %.0f%%"),
                d.wheel[0]*100,d.wheel[1]*100,d.wheel[2]*100,d.wheel[3]*100),305);
        const auto* tc=std::max_element(car.tcBrakeNm,car.tcBrakeNm+4);
        FString traction=FString::Printf(TEXT("%.0f%%"),car.tc.reduction*100.);
        if(*tc>.01)traction+=FString::Printf(TEXT("   %s %.0f N·m"),wheel[tc-car.tcBrakeNm],*tc);
        row(TEXT("TC 限扭  /  轮端制动"),car.tc.enabled?traction:FString(TEXT("关闭")),327);
        const auto* esc=std::max_element(car.escBrakeNm,car.escBrakeNm+4);
        const FString wheelBrake=*esc>.01?FString::Printf(TEXT("%s  %.0f N·m"),wheel[esc-car.escBrakeNm],*esc):FString(TEXT("0 N·m"));
        row(TEXT("ESC 单轮制动"),car.escEnabled?wheelBrake:FString(TEXT("关闭")),348);
    }
#endif
    FString clockText() const {
        int minutes=int(driver.LocalHour*60.)%1440;
        return FString::Printf(TEXT("%02d:%02d"),minutes/60,minutes%60);
    }
    void render(){
        if(driver.GameMenu){gameMenu();return;}
        if(driver.Garage){garage();return;}
        if(driver.Map){map(true);return;}
        nearbyHealth();
        ++layer; map(false);
        ++layer; dial();
        ++layer; condition();
        ++layer; event();
        ++layer; heat();
        ++layer; unitCondition();
        ++layer; navigation();
        if(driver.TimeNotice>0.){
            ++layer;
            const float x=cornerLeft(),y=timeTop();
            box(x,y,CornerWidth,36,Panel,true);
            ++layer;
            timingIcon(Pt(x+18,y+18),Lime);
            label(rightEdge()-38,y+18,clockText(),17,Lime,1,TEXT("Bold"));
            if(driver.TimeHeld){
                box(rightEdge()-23,y+13,2,10,Quiet);
                box(rightEdge()-17,y+13,2,10,Quiet);
            }
        }
#if !UE_BUILD_SHIPPING
        if(driver.Telemetry){++layer; telemetry();}
#endif
    }
};
}
void UJDDash::NativeConstruct(){
    Super::NativeConstruct();
    // Art is staged as UFS. Decode once before driving, never on collision.
    auto prepare=[](FSlateBrush& brush,const TCHAR* file){
        if(brush.GetResourceObject())return;
        const FString path=FPaths::ProjectContentDir()/TEXT("Art/Respawn")/file;
        UTexture2D* texture=FImageUtils::ImportFileAsTexture2D(path);
        if(!texture){
            UE_LOG(LogTemp,Error,TEXT("JD respawn image missing %s"),file);
            return;
        }
        brush.SetResourceObject(texture);
        brush.DrawAs=ESlateBrushDrawType::Image;
        brush.SetImageSize(FVector2f(texture->GetSizeX(),texture->GetSizeY()));
        UE_LOG(LogTemp,Display,TEXT("JD respawn image %s %d x %d"),file,texture->GetSizeX(),texture->GetSizeY());
    };
    prepare(WreckedCard,TEXT("Wrecked.png"));
    prepare(BustedCard,TEXT("Busted.png"));
    SetVisibility(ESlateVisibility::HitTestInvisible);
    ForceVolatile(true);
}
int32 UJDDash::NativePaint(const FPaintArgs& Args,const FGeometry& Area,const FSlateRect& Clip,
        FSlateWindowElementList& Out,int32 Layer,const FWidgetStyle& Style,bool Enabled) const {
    int32 top=Super::NativePaint(Args,Area,Clip,Out,Layer,Style,Enabled);
    const auto* d=Cast<AJDDriver>(GetOwningPlayerPawn());
    if(!d || d->OnTitle() || (d->Clean && !d->GameMenu && !d->Respawning()))return top;
    jd_dash::Surface hud(Area,Out,top+1,*d);
    if(d->Respawning())hud.respawnNotice(d->Wrecked()?WreckedCard:BustedCard);
    else hud.render();
    return hud.layer;
}
