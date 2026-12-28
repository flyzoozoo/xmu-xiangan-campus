#include "CampusSession.h"
#include "XACampus.h"
#include "Camera/CameraActor.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "HAL/FileManager.h"
#include "InputKeyEventArgs.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

// Optional, fixed local smoke test for the packaged player. It feeds the same
// player input object as a keyboard and only writes to Saved/CampusCheck.
void FXACampusSession::report(const FString& line) const {
    if(!checkRun)return;
    const auto folder=FPaths::ProjectSavedDir()/TEXT("CampusCheck");
    IFileManager::Get().MakeDirectory(*folder,true);
    const auto file=folder/TEXT("Result.txt");
    FFileHelper::SaveStringToFile(line+LINE_TERMINATOR,*file,
        FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM,&IFileManager::Get(),
        line.StartsWith(TEXT("BEGIN "))?0:FILEWRITE_Append);
}

void FXACampusSession::script() {
    auto key=[&](const FKey& k,bool pressed){
        pc.InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),k,
            pressed?IE_Pressed:IE_Released,pressed?1.f:0.f,false,FPlatformTime::Cycles64()));
    };
    auto tap=[&](FKey k){if(testFrame<=1)key(k,testFrame==0);};
    auto chord=[&](FKey k){tap(EKeys::LeftShift);tap(k);};
    switch(testStage){
        case 1: if(testFrame==0)key(EKeys::W,true);tap(EKeys::SpaceBar);break;
        case 2: if(testFrame==0)key(EKeys::W,false);break;
        case 3: case 26: case 36: tap(EKeys::R);break;
        case 4: case 11: case 19: tap(EKeys::M);break;
        case 5: chord(EKeys::Two);break;
        case 6: tap(EKeys::G);break;
        case 7: tap(EKeys::X);break;
        case 8: case 10: tap(EKeys::F);break;
        case 9: if(testFrame==0)key(EKeys::W,true);if(testFrame==6)key(EKeys::W,false);break;
        case 12: case 14: case 20: case 21: case 22: case 30: tap(EKeys::E);break;
        case 13: tap(EKeys::B);break;
        case 15: case 25: tap(EKeys::Enter);break;
        case 16: tap(EKeys::H);break;
        case 17: case 24: case 31: tap(EKeys::Escape);break;
        case 18: tap(EKeys::Nine);break;
        case 23: tap(EKeys::One);break;
        case 27: tap(EKeys::BackSpace);break;
        case 28: tap(EKeys::T);break;
        case 29: tap(EKeys::SpaceBar);break;
        case 32: chord(EKeys::Eight);break;
        case 33: tap(EKeys::K);break;
        case 34: tap(EKeys::J);break;
        case 35: tap(EKeys::L);break;
        default: break;
    }
}

void FXACampusSession::inspect(double dt) {
    ++testFrame;
    testSeconds+=dt;testTime+=dt;
    int frames=4;
    double duration=.045;
    const TCHAR* image=nullptr;
    auto p=pos.pose.p;
    bool ok=true;
    switch(testStage){
        case 0:
            frames=42;duration=1.;image=TEXT("01-Library");
            ok=pc.GetViewTarget()==pc.WalkCamera && ground.valid(p) && arrows.IsValid() && goal.IsValid();
            if(testFrame==1){
                int total=0,bad=0;
                for(auto* pages:{&atlas,&book})for(auto& page:*pages)for(auto& v:page.views){
                    ++total;
                    if(!ground.valid(v.p))++bad;
                }
                report(FString::Printf(TEXT("LANDMARKS entries=%d invalid=%d"),total,bad));
                if(bad || total!=247 || clips.size()!=38)++errors;
            }
            break;
        case 1: duration=.23;ok=jump.feet.has_value() && eye>ground.height(p)+ground.eye+.22 && p.y> -119.91;break;
        case 2: duration=.85;ok=!jump.feet;break;
        case 3: ok=xa::distance(p,atlas[0].views[0].p)<.01;break;
        case 4: frames=11;ok=panel==Panel::Map;image=TEXT("02-Map");break;
        case 5: frames=15;ok=nav.state==Guide::Ready && nav.trail.length>140.;image=TEXT("03-Route");break;
        case 6: duration=3.1;ok=nav.automatic && nav.at>.1 && panel==Panel::World &&
                    arrows.IsValid() && arrows->GetInstanceCount()>0;image=TEXT("04-Auto");break;
        case 7: ok=nav.state==Guide::None;break;
        case 8: frames=23;ok=pos.air && eye>40.;image=TEXT("05-Air");break;
        case 9: frames=10;ok=pos.air;break;
        case 10: duration=1.;ok=!pos.air && !landing && ground.safe(p);break;
        case 11: ok=panel==Panel::Map;break;
        case 12: ok=sheet==1;break;
        case 13: frames=12;ok=panel==Panel::Directory;image=TEXT("06-Directory");break;
        case 14: ok=tab==1;break;
        case 15: ok=panel==Panel::World && xa::distance(p,book[1].views[0].p)<.02;break;
        case 16: frames=11;ok=panel==Panel::Help;image=TEXT("07-Help");break;
        case 17: ok=panel==Panel::World;break;
        case 18: frames=34;ok=xa::distance(p,atlas[0].views[8].p)<.02;image=TEXT("08-Chengqian");break;
        case 19: ok=panel==Panel::Map;break;
        case 20: case 21: case 22:ok=sheet==testStage-19;break;
        case 23: frames=36;ok=xa::distance(p,atlas[3].views[0].p)<.02;image=TEXT("09-Siyuan");break;
        case 24: frames=11;ok=panel==Panel::Pause;image=TEXT("10-Pause");break;
        case 25: ok=panel==Panel::World;break;
        case 26: ok=xa::distance(p,atlas[0].views[0].p)<.02;break;
        case 27: ok=xa::distance(p,atlas[3].views[0].p)<.02;break;
        case 28: frames=36;ok=clip==0 && clock>0.;image=TEXT("11-Tour");break;
        case 29: ok=hold;break;
        case 30: ok=clip==1;break;
        case 31: ok=clip==-1 && xa::distance(p,atlas[3].views[0].p)<.02;break;
        case 32: frames=28;ok=pos.zoom && !pos.works && fov<21.;image=TEXT("12-Photo");break;
        case 33: ok=pos.works;break;
        case 34: ok=!vivid;break;
        case 35: ok=lite!=FParse::Param(FCommandLine::Get(),TEXT("DWLite"));break;
        case 36: ok=panel==Panel::World && ground.valid(p);break;
        default:
            if(testFrame==2){
                report(FString::Printf(TEXT("END stages=%d errors=%d"),testStage,errors));
                FPlatformMisc::RequestExit(false);
            }
            return;
    }
    if(testFrame<frames || testSeconds<duration || FScreenshotRequest::IsScreenshotRequested())return;
    if(!ok)++errors;
    report(FString::Printf(TEXT("%s %02d x=%.3f y=%.3f z=%.3f az=%.2f panel=%d route=%.2f air=%d clip=%d"),
        ok?TEXT("OK"):TEXT("FAIL"),testStage,p.x,p.y,eye,pos.pose.az,int(panel),nav.at,int(pos.air),clip));
    if(image)photo(image);
    testFrame=0;testSeconds=0.;++testStage;
}
