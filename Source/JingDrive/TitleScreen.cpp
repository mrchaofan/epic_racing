#include "TitleScreen.h"
#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "MediaPlayer.h"
#include "MediaTexture.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

void UJDTitleScreen::NativeConstruct(){
    Super::NativeConstruct();
    SetVisibility(ESlateVisibility::HitTestInvisible);
    ForceVolatile(true);
    StartTime=FPlatformTime::Seconds();

    // Slate displays the first frame while the platform decoder opens, or
    // indefinitely when no H.264 player is available. Both use the same crop.
    auto load=[](FSlateBrush& brush,const TCHAR* name){
        const FString path=FPaths::ProjectContentDir()/TEXT("Art/Title")/name;
        UTexture2D* texture=FImageUtils::ImportFileAsTexture2D(path);
        if(!texture){
            UE_LOG(LogTemp,Error,TEXT("JD title missing %s"),name);
            return;
        }
        brush.SetResourceObject(texture);
        brush.DrawAs=ESlateBrushDrawType::Image;
        brush.SetImageSize(FVector2f(texture->GetSizeX(),texture->GetSizeY()));
    };
    load(Poster,TEXT("FirstFrame.jpg"));
    load(Logo,TEXT("Logo.png"));
    load(Prompt,TEXT("Continue.png"));

    Movie=NewObject<UMediaPlayer>(this);
    Movie->PlayOnOpen=true;
    Movie->SetLooping(true);
    Frames=NewObject<UMediaTexture>(this);
    // Slate samples a regular 2D texture. Keep the last frame during a loop seek.
    Frames->NewStyleOutput=true;
    Frames->AutoClear=false;
    Frames->SetMediaPlayer(Movie);
    Frames->UpdateResource();
    Video.SetResourceObject(Frames);
    Video.DrawAs=ESlateBrushDrawType::Image;
    Video.SetImageSize(FVector2f(2560,1440));
    // UE stages Content/Movies as loose files for AVFoundation and WMF.
    const FString path=FPaths::ProjectContentDir()/TEXT("Movies/CapitalRacing.mp4");
    const bool opened=Movie->OpenFile(FPaths::ConvertRelativePathToFull(path));
    UE_LOG(LogTemp,Display,TEXT("JD title open %d | poster %d | logo %d | prompt %d"),
        int(opened),int(Poster.GetResourceObject()!=nullptr),
        int(Logo.GetResourceObject()!=nullptr),int(Prompt.GetResourceObject()!=nullptr));
}

bool UJDTitleScreen::IsPlayingVideo() const{
    return Movie && Frames && Movie->IsPlaying() && Frames->GetWidth()>2 && Frames->GetHeight()>2;
}

double UJDTitleScreen::VideoSeconds() const{
    return Movie?Movie->GetTime().GetTotalSeconds():0.;
}

void UJDTitleScreen::NativeDestruct(){
    if(Movie){
        UE_LOG(LogTemp,Display,TEXT("JD title close | %s | %d x %d | %.3f s"),
            *Movie->GetPlayerName().ToString(),Frames->GetWidth(),Frames->GetHeight(),VideoSeconds());
        Movie->Close();
        Frames->SetMediaPlayer(nullptr);
        Movie=nullptr;
        Frames=nullptr;
    }
    Video=Poster=Logo=Prompt=FSlateBrush();
    Super::NativeDestruct();
}

int32 UJDTitleScreen::NativePaint(const FPaintArgs& Args,const FGeometry& Area,const FSlateRect& Clip,
    FSlateWindowElementList& Out,int32 Layer,const FWidgetStyle& Style,bool Enabled) const{
    int32 top=Super::NativePaint(Args,Area,Clip,Out,Layer,Style,Enabled);
    FSlateDrawElement::MakeBox(Out,++top,Area.ToPaintGeometry(),
        FCoreStyle::Get().GetBrush("WhiteBrush"),ESlateDrawEffect::None,FLinearColor::Black);
    // Keep both the driver and the headlights in frame. Place the title in
    // the alley above the roof, with the prompt just beneath the bumper.
    const FVector2f size=Area.GetLocalSize();
    const float scale=FMath::Min(size.X/1280.f,size.Y/720.f);
    const FVector2f origin=(size-FVector2f(1280,720)*scale)*.5f;
    auto draw=[&](const FSlateBrush& brush,FVector2f pos,FVector2f span,float opacity=1.f){
        if(!brush.GetResourceObject())return;
        const auto geometry=Area.ToPaintGeometry(span,FSlateLayoutTransform(scale,origin+pos*scale));
        FSlateDrawElement::MakeBox(Out,++top,geometry,&brush,ESlateDrawEffect::None,FLinearColor(1,1,1,opacity));
    };
    const bool decoded=Frames && Frames->GetWidth()>2 && Frames->GetHeight()>2;
    draw(decoded?Video:Poster,{0,0},{1280,720});
    draw(Logo,{556,51},{600,200});
    const float pulse=.87f+.13f*FMath::Cos(float((FPlatformTime::Seconds()-StartTime)*2.4));
    draw(Prompt,{606,618},{460,72},pulse);
    return top;
}
