#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FootieBigScreen.generated.h"

class AFootieMatch;
class UStaticMeshComponent;
class USceneCaptureComponent2D;
class UTextureRenderTarget2D;

// A stadium big screen (SM_BigScreen, modelled in Blender by ue5/Blender/make_bigscreen.py). One screen, the
// director, renders the picture into RT_BigScreen and every screen shows it: a live camera that follows the
// ball with the score strip and clock under it, and takeovers for goals (team colours, GOAL!, the scorer),
// replays, half / full time with stats, cards and the line-ups before kick-off.
UCLASS()
class FOOTIEGAME_API AFootieBigScreen : public AActor
{
	GENERATED_BODY()
public:
	AFootieBigScreen();
	void Init(AFootieMatch* InMatch, bool bDirector);
	void Tick(float Dt) override;

	UPROPERTY(VisibleAnywhere) UStaticMeshComponent* Mesh;
	UPROPERTY(VisibleAnywhere) USceneCaptureComponent2D* Feed;
	UPROPERTY(EditAnywhere, Category = "Footie|Screen") bool bLiveFeed = true;
	UPROPERTY(EditAnywhere, Category = "Footie|Screen") float FeedFps = 20.f;

private:
	UPROPERTY() AFootieMatch* Match = nullptr;
	UPROPERTY() UTextureRenderTarget2D* Screen = nullptr;
	UPROPERTY() UTextureRenderTarget2D* FeedRT = nullptr;
	bool bDirector = false;
	float DrawAcc = 0.f, FeedAcc = 0.f, T = 0.f;
	FVector CamPos = FVector::ZeroVector; bool bCamInit = false;
	int32 PrevScore[2] = { 0, 0 }; float GoalAt = -100.f; int32 GoalTeam = 0;
	FString PrevBanner; float BannerAt = -100.f;
	void MoveFeedCamera(float Dt);
	void Draw();
};
