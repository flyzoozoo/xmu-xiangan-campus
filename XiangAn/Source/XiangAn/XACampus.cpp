#include "XACampus.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"

AXACampusGameMode::AXACampusGameMode()
{
    PlayerControllerClass = AXACampusController::StaticClass();
    HUDClass = AXACampusHUD::StaticClass();
    DefaultPawnClass = nullptr;
    bStartPlayersAsSpectators = false;
}

AXACampusController::AXACampusController()
{
    bAutoManageActiveCameraTarget = false;
}

void AXACampusController::BeginPlay()
{
    Super::BeginPlay();
    WalkCamera = GetWorld()->SpawnActor<ACameraActor>(FVector(0,12000,210), FRotator(4,-90,0));
    if (WalkCamera) SetViewTarget(WalkCamera);
}
void AXACampusController::PlayerTick(float DeltaSeconds) { Super::PlayerTick(DeltaSeconds); }
void AXACampusController::EndPlay(const EEndPlayReason::Type Reason) { Super::EndPlay(Reason); }
void AXACampusHUD::DrawHUD() { Super::DrawHUD(); }
