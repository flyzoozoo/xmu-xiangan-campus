#include "XACampus.h"
#include "CampusSession.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "HAL/FileManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/DateTime.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

AXACampusGameMode::AXACampusGameMode()
{
    PlayerControllerClass=AXACampusController::StaticClass();
    HUDClass=AXACampusHUD::StaticClass();
    DefaultPawnClass=nullptr;
    SpectatorClass=nullptr;
    bStartPlayersAsSpectators=false;
}

AXACampusController::AXACampusController()
{
    bAutoManageActiveCameraTarget=false;
}

void AXACampusController::BeginPlay()
{
    Super::BeginPlay();
    if(!IsLocalController())return;
    WalkCamera=GetWorld()->SpawnActor<ACameraActor>(FVector(0,12000,210),FRotator(4,-90,0));
    if(!WalkCamera)return;
    WalkCamera->GetCameraComponent()->bConstrainAspectRatio=false;
    SetViewTarget(WalkCamera);
    FInputModeGameOnly mode;
    mode.SetConsumeCaptureMouseDown(false);
    SetInputMode(mode);
    bShowMouseCursor=false;
    Session=MakeShared<FXACampusSession>(*this);
    Session->begin();
}

void AXACampusController::PlayerTick(float DeltaSeconds)
{
    if(Session && Session->ready && Session->checkRun)Session->script();
    Super::PlayerTick(DeltaSeconds);
    if(Session && WalkCamera)Session->tick(DeltaSeconds);
}

void AXACampusController::EndPlay(const EEndPlayReason::Type Reason)
{
    Session.Reset();
    Super::EndPlay(Reason);
}

void FXACampusSession::begin() {
    checkRun=FParse::Param(FCommandLine::Get(),TEXT("CampusCheck"));
    qaSweep=checkRun && FParse::Param(FCommandLine::Get(),TEXT("CampusSweep"));
    if(checkRun)report(TEXT("BEGIN XiangAn Win64"));
    ready=load();
    if(!ready){if(checkRun)report(TEXT("FAIL packaged data"));return;}
    TArray<AActor*> actors;
    auto first=[&](const TCHAR* tag)->AActor*{
        UGameplayStatics::GetAllActorsWithTag(pc.GetWorld(),FName(tag),actors);
        return actors.Num()?actors[0]:nullptr;
    };
    if(auto* a=first(TEXT("Route8_Arrow")))arrows=a->FindComponentByClass<UInstancedStaticMeshComponent>();
    if(auto* a=first(TEXT("Route8_Goal")))goal=a->FindComponentByClass<UInstancedStaticMeshComponent>();
    if(auto* a=first(TEXT("Sun8")))sun=a->FindComponentByClass<UDirectionalLightComponent>();
    if(auto* a=first(TEXT("Fill8")))sky=a->FindComponentByClass<USkyLightComponent>();
    if(auto* a=first(TEXT("Sky8")))dome=a->FindComponentByClass<UStaticMeshComponent>();
    grade=Cast<APostProcessVolume>(first(TEXT("Clear8")));
    if(sun.IsValid())sunKey=sun->Intensity;
    if(sky.IsValid())skyFill=sky->Intensity;
    UGameplayStatics::GetAllActorsWithTag(pc.GetWorld(),FName(TEXT("Worksite8")),actors);
    for(auto* a:actors)works.Add(a);
    fov=ground.fov;
    reset();
    if(FParse::Param(FCommandLine::Get(),TEXT("DWLite")))setLite(true);
    if(FParse::Param(FCommandLine::Get(),TEXT("XACTour")))startTour();
    updateCamera(.016,false);
    if(checkRun)report(FString::Printf(TEXT("READY map=%s sheets=%d index=%d clips=%d arrows=%d goal=%d light=%d works=%d lite=%d"),
        *pc.GetWorld()->GetMapName(),int(atlas.size()),int(book.size()),int(clips.size()),int(arrows.IsValid()),int(goal.IsValid()),
        int(sun.IsValid()&&sky.IsValid()&&grade.IsValid()&&dome.IsValid()),works.Num(),int(lite)));
}

void FXACampusSession::tick(float elapsed) {
    if(!ready){
        if(checkRun && ++testFrame>12)FPlatformMisc::RequestExit(false);
        else if(pc.WasInputKeyJustPressed(EKeys::Escape))FPlatformMisc::RequestExit(false);
        return;
    }
    const double dt=std::clamp(double(elapsed),.00001,.057);
    frameTime=frameTime>0?.94*frameTime+.06*elapsed:elapsed;
    statusTime=std::max(0.,statusTime-dt);
    xa::Keys keys;
    keys.read(pc);
    input(keys,dt);
    updateCamera(dt,keys.down(EKeys::RightMouseButton));
    if(checkRun)inspect(dt);
}

void FXACampusSession::updateCamera(double dt,bool lens) {
    if(panel!=Panel::World)return;
    auto& view=pos.pose;
    const auto p=view.p;
    if(clip<0){
        const double z=pos.air?ground.terrain(p)+std::max(ground.clearance(p),pos.level):ground.height(p)+ground.eye;
        if(!pos.air && jump.feet)eye=jump.tick(ground,p,dt);
        else if(cut || std::abs(z-eye)<.00025)eye=z;
        else eye=z+(eye-z)*std::exp(-(pos.air?6.:21.)*dt);
    }
    const double target=clip>=0?clips[clip].lens:((pos.zoom||lens)?19.5:ground.fov);
    if(clip>=0 || cut || std::abs(target-fov)<.0008)fov=target;
    else{
        const double a=std::log(std::tan(xa::rad(fov*.5)));
        const double b=std::log(std::tan(xa::rad(target*.5)));
        const double step=3.87*std::min(.048,dt);
        fov=2.*xa::deg(std::atan(std::exp(a+std::clamp(b-a,-step,step))));
    }
    pc.WalkCamera->SetActorLocationAndRotation(FVector(p.x*100.,-p.y*100.,eye*100.),FRotator(view.pitch,view.az-90.,0.));
    pc.WalkCamera->GetCameraComponent()->SetFieldOfView(float(fov));
    if(pc.GetViewTarget()!=pc.WalkCamera)pc.SetViewTarget(pc.WalkCamera);
    if(cut && pc.PlayerCameraManager)pc.PlayerCameraManager->SetGameCameraCutThisFrame();
    cut=false;
}

void FXACampusSession::place(View view) {
    if(!ground.valid(view.p)){
        const auto dest=ground.land(view.p,8.);
        if(!dest){notice(TEXT("No safe landing"));return;}
        view.p=*dest;
    }
    clearPath();cancelApproach();jump.reset();
    pos.air=false;pos.zoom=false;pos.pose=view;
    travel=0.;cut=true;open(Panel::World);
}
void FXACampusSession::reset() {
    fast=false;sheet=0;
    showWorks(true);place(atlas[0].views[0]);
}
void FXACampusSession::setLite(bool enabled) {
    lite=enabled;
    auto option=[](const TCHAR* name,float value){
        if(auto* cvar=IConsoleManager::Get().FindConsoleVariable(name))cvar->Set(value,ECVF_SetByCode);
    };
    option(TEXT("r.TSR.History.ScreenPercentage"),lite?100.f:200.f);
    option(TEXT("r.Shadow.Virtual.SMRT.RayCountDirectional"),lite?2.f:3.f);
    option(TEXT("r.Shadow.Virtual.SMRT.SamplesPerRayDirectional"),lite?2.f:3.f);
    option(TEXT("r.Shadow.Virtual.ResolutionLodBiasDirectional"),lite?0.f:-.65f);
    option(TEXT("r.ScreenPercentage"),lite?90.f:120.f);
}
void FXACampusSession::setVivid(bool enabled) {
    vivid=enabled;
    if(grade.IsValid())grade->BlendWeight=enabled?1.f:0.f;
    if(sun.IsValid())sun->SetIntensity(enabled?sunKey:3.52f);
    if(sky.IsValid())sky->SetIntensity(enabled?skyFill:.751f);
    if(dome.IsValid())dome->SetScalarParameterValueOnMaterials(TEXT("Vivid"),enabled?1.f:0.f);
}
void FXACampusSession::showWorks(bool enabled) {
    pos.works=enabled;
    for(auto& actor:works)if(actor.IsValid())actor->SetActorHiddenInGame(!enabled);
}
void FXACampusSession::photo(const FString& name) const {
    FString dir=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/(checkRun?TEXT("CampusCheck"):TEXT("Photos")));
    IFileManager::Get().MakeDirectory(*dir,true);
    FString file=name.IsEmpty()?FDateTime::Now().ToString(TEXT("XiangAn_%Y%m%d_%H%M%S_%s")):name;
    FScreenshotRequest::RequestScreenshot(dir/(file+TEXT(".png")),true,false);
}
