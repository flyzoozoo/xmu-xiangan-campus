#include "XACampus.h"
#include "CampusSession.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"

namespace {
// The charts already belong to the cooked map. Display them in screen space
// to keep the printed guide legible at any camera angle and aspect ratio.
const TCHAR* const pages[]={
    TEXT("T_D_Plan8_0_540bf52bb6"),TEXT("T_D_Plan8_1_67473511e2"),TEXT("T_D_Plan8_2_d0f9e77b40"),
    TEXT("T_D_Plan8_3_21d63f2347"),TEXT("T_D_Plan8_4_05fafa84ff"),TEXT("T_D_Plan8_5_2862fb0632"),
    TEXT("T_D_Plan8_6_70fb2470c3"),TEXT("T_D_Plan8_7_c742b16da8"),TEXT("T_D_Plan8_8_0ad6d38a15"),
    TEXT("T_D_Plan8_H_2396a683a4"),TEXT("T_D_Index8_0_d570d4b5ac"),TEXT("T_D_Index8_1_8bf27882ba"),
    TEXT("T_D_Index8_2_941202b394"),TEXT("T_D_Index8_3_3e10b79207"),TEXT("T_D_Plan8_Pause_accb20ccf0")
};
}
void AXACampusHUD::DrawHUD() {
    Super::DrawHUD();
    auto* player=Cast<AXACampusController>(GetOwningPlayerController());
    if(!Canvas || !player || !player->Session)return;
    const auto& s=*player->Session;
    using xa::Panel;
    const float w=Canvas->SizeX,h=Canvas->SizeY;
    const float k=FMath::Min(w/1600.f,h/900.f);
    if(k<=0)return;
    const float x=(w-1600.f*k)*.5f,y=(h-900.f*k)*.5f;
    const FLinearColor ink(.008f,.045f,.042f,1),paper(.98f,.95f,.86f,1),orange(1.f,.184f,.032f,1);
    auto line=[&](double a,double b,double c,double d,FLinearColor color,double width){
        DrawLine(float(x+a*k),float(y+b*k),float(x+c*k),float(y+d*k),color,float(width*k));
    };
    auto circle=[&](double cx,double cy,double r,FLinearColor color,double width){
        for(int i=0;i<32;++i){
            double a=xa::pi*i/16.,b=xa::pi*(i+1)/16.;
            line(cx+std::cos(a)*r,cy+std::sin(a)*r,cx+std::cos(b)*r,cy+std::sin(b)*r,color,width);
        }
    };
    auto rect=[&](double cx,double cy,double width,double height,FLinearColor color){
        DrawRect(color,float(x+cx*k),float(y+cy*k),float(width*k),float(height*k));
    };
    auto label=[&](const FString& msg,float a,float b,float size){
        DrawText(msg,paper,x+a*k,y+b*k,GEngine->GetLargeFont(),size*k,false);
    };
    if(!s.ready){
        DrawRect(ink,0,0,w,h);label(TEXT("Missing data. Extract the entire ZIP, then restart.   [Esc]"),260,440,1.f);
        return;
    }
    if(s.panel!=Panel::World){
        const int index=s.panel==Panel::Map?s.sheet:s.panel==Panel::Help?9:s.panel==Panel::Directory?10+s.tab:14;
        const FString name=pages[index];
        auto& texture=Panels.FindOrAdd(name);
        if(!texture){
            FString path=FString::Printf(TEXT("/Game/Campus8/Charts/%s.%s"),*name,*name);
            texture=LoadObject<UTexture2D>(nullptr,*path);
            if(s.checkRun)s.report(FString::Printf(TEXT("PANEL %d texture=%d"),index,int(texture!=nullptr)));
        }
        DrawRect(ink,0,0,w,h);
        if(texture)DrawTexture(texture,x,y,1600.f*k,900.f*k,0,0,1,1,FLinearColor::White,BLEND_Opaque);
        else{label(TEXT("Missing map texture.   [Esc]"),340,440,1.f);return;}
        if(s.panel==Panel::Map){
            auto& page=s.atlas[s.sheet];
            auto& guide=s.nav;
            if(guide.state==xa::Guidance::Ready){
                const auto& path=guide.trail;
                const auto allowed=[&](FVector2D a){
                    if(!page.inside(a.X,a.Y))return false;
                    for(const auto& site:page.views)if((page.plot(site.p)-a).SizeSquared()<17.*17.)return false;
                    return true;
                };
                auto a=page.plot(path.where(guide.at));
                bool paint=allowed(a);
                double step=2.7/page.scale;
                for(double d=guide.at;d<path.length;){
                    d=std::min(path.length,d+step);
                    const auto b=page.plot(path.where(d));
                    bool next=allowed(b);
                    if(paint && next)line(a.X,a.Y,b.X,b.Y,orange,6.6);
                    a=b;paint=next;
                }
                if(page.inside(a.X,a.Y))circle(a.X,a.Y,21.,orange,5.);
            }
            if(guide.state!=xa::Guidance::None){
                rect(16,820,563,70,ink);
                FString msg;
                if(guide.state==xa::Guidance::Ready)msg=FString::Printf(TEXT("%d m     G  %s      X  Cancel"),
                    FMath::Max(1,xa::nearest(guide.trail.length-guide.at)),guide.automatic?TEXT("Pause"):TEXT("Walk"));
                else msg=guide.state==xa::Guidance::Here?TEXT("Arrived    M  Back"):TEXT("No path    X  Clear");
                label(msg,39,839,.83f);
            }
            auto p=page.plot(s.pos.pose.p);
            if(page.inside(p.X,p.Y)){
                const double u=std::sin(xa::rad(s.pos.pose.az)),v=-std::cos(xa::rad(s.pos.pose.az));
                circle(p.X,p.Y,22.,paper,7.);circle(p.X,p.Y,22.,ink,4.);
                line(p.X+u*36.,p.Y+v*36.,p.X+u*20.-v*7.,p.Y+v*20.+u*7.,orange,6.);
                line(p.X+u*36.,p.Y+v*36.,p.X+u*20.+v*7.,p.Y+v*20.-u*7.,orange,6.);
            }
            if(s.mx>1134 && s.my>155 && s.my<708)
                rect(1164,155+55*std::clamp(int((s.my-155.)/55.),0,9),403,54,FLinearColor(1.f,.85f,.55f,.13f));
        }else if(s.panel==Panel::Directory){
            const double a=48.+380.*(s.entry/10),b=219.+56.*(s.entry%10);
            rect(a,b,362.,50.,FLinearColor(.85f,.45f,.12f,.18f));rect(a,b,5.,50.,orange);
        }
        if(s.panel!=Panel::Help){
            circle(s.mx,s.my,9.,paper,6.);
            circle(s.mx,s.my,9.,ink,3.);
            rect(s.mx-2,s.my-2,4,4,orange);
        }
    }
    if(s.stats && s.panel==Panel::World){
        rect(1400,24,170,41,FLinearColor(0,0,0,.55f));
        label(FString::Printf(TEXT("%.1f FPS"),1./std::max(.0001,s.frameTime)),1417,29,.72f);
    }
    if(s.statusTime>0.){
        rect(535,756,530,52,ink);label(s.status,556,765,.8f);
    }
}
