#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/HUD.h"
#include "XACampus.generated.h"

UCLASS()
class AXACampusGameMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    AXACampusGameMode();
};

class FXACampusSession;

UCLASS()
class AXACampusController : public APlayerController
{
    GENERATED_BODY()
public:
    AXACampusController();
    virtual void BeginPlay() override;
    virtual void PlayerTick(float DeltaSeconds) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void UpdateRotation(float DeltaSeconds) override {}
    TSharedPtr<FXACampusSession> Session;
    UPROPERTY(Transient) TObjectPtr<class ACameraActor> WalkCamera;
};

UCLASS()
class AXACampusHUD : public AHUD
{
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
    UPROPERTY(Transient) TMap<FString,TObjectPtr<class UTexture2D>> Panels;
};
