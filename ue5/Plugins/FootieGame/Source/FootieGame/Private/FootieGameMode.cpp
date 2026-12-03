#include "FootieGameMode.h"
#include "FootieMatch.h"
#include "FootiePlayerController.h"
#include "FootieHUD.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"

AFootieGameMode::AFootieGameMode()
{
	PlayerControllerClass = AFootiePlayerController::StaticClass();
	HUDClass = AFootieHUD::StaticClass();
	DefaultPawnClass = nullptr;
}

void AFootieGameMode::BeginPlay()
{
	Super::BeginPlay();
	UWorld* W = GetWorld();
	for (TActorIterator<AFootieMatch> It(W); It; ++It) return; // one already placed in the level
	FVector At = FVector::ZeroVector; FRotator Rot = FRotator::ZeroRotator;
	for (TActorIterator<APlayerStart> It(W); It; ++It) { At = It->GetActorLocation(); Rot = FRotator(0, It->GetActorRotation().Yaw, 0); break; }
	FActorSpawnParameters SP; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	W->SpawnActor<AFootieMatch>(AFootieMatch::StaticClass(), At, Rot, SP);
}
