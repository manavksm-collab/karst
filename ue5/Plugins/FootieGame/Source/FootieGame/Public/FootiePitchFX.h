#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FootiePitchFX.generated.h"

class AFootieMatch;
class AFootiePlayer;
class UStaticMeshComponent;
class UInstancedStaticMeshComponent;
class UTextureRenderTarget2D;
class UTexture2D;
class UMaterialInstanceDynamic;

// The living pitch. Gives the turf its material (M_Pitch) and keeps a wear map (RT_PitchWear) that the game
// paints as it is played: grass flattened where players run (springs back over ~20 s), dew knocked off in trails
// behind the ball and the players, soil torn up by slides, kicks and keeper dives (stays). Kicks, slides, dives
// and hard bounces also throw up grass chips and clods, and under close cameras a few shells of blades
// (M_PitchShell) give the grass real depth, swaying a little and flattening where it is worn.
UCLASS()
class FOOTIEGAME_API AFootiePitchFX : public AActor
{
	GENERATED_BODY()
public:
	AFootiePitchFX();
	// Surface: the pitch slab (its top at pitch Z 0). Returns false when the pitch assets are missing.
	bool Init(AFootieMatch* InMatch, UStaticMeshComponent* Surface);
	void Tick(float Dt) override;

	// pitch-space (meters) effects, also callable by the match for scripted moments
	void Spray(const FVector& At, const FVector2D& Dir, float Power, int32 Blades, int32 Clods);
	void Stamp(const FVector2D& At, float RadiusM, const FLinearColor& Add) { Pending.Add({ At, RadiusM, Add }); }

	UPROPERTY(EditAnywhere, Category = "Footie|Pitch") int32 ShellLayers = 7;
	UPROPERTY(EditAnywhere, Category = "Footie|Pitch") float GrassHeightCm = 3.f;

protected:
	void BeginPlay() override;

private:
	UPROPERTY() AFootieMatch* Match = nullptr;
	UPROPERTY() UTextureRenderTarget2D* Wear = nullptr;
	UPROPERTY() UTexture2D* Brush = nullptr;
	UPROPERTY() UTexture2D* White = nullptr;
	UPROPERTY() UMaterialInstanceDynamic* SurfaceMID = nullptr;
	UPROPERTY() UMaterialInstanceDynamic* ShellMID = nullptr;
	UPROPERTY() TArray<UStaticMeshComponent*> Shells;
	UPROPERTY() UInstancedStaticMeshComponent* Chips = nullptr;
	UPROPERTY() UInstancedStaticMeshComponent* Clods = nullptr;

	struct FStamp { FVector2D P; float R; FLinearColor C; };
	struct FBit { FVector P, V, Axis; float Spin = 0, Angle = 0, Size = 1, Life = 0, Rest = 0; bool bActive = false; };
	TArray<FStamp> Pending;
	TArray<FBit> ChipBits, ClodBits;
	int32 NextChip = 0, NextClod = 0;
	float StampAcc = 0.f, DecayAcc = 0.f, DewAcc = 0.f;
	FVector LastBallVel = FVector::ZeroVector; bool bHaveBall = false;
	TMap<TWeakObjectPtr<AFootiePlayer>, bool> WasDiving;
	TMap<TWeakObjectPtr<AFootiePlayer>, float> SlideSpray;

	void Watch(float Dt);
	void FlushWear(bool bDecay);
	void StepBits(TArray<FBit>& Bits, UInstancedStaticMeshComponent* ISM, float Dt, const FVector& Scale, bool& bWasLive);
	bool bChipsLive = false, bClodsLive = false;
	void UpdateShells();
	void Emit(TArray<FBit>& Bits, int32& Next, UInstancedStaticMeshComponent* ISM, const FVector& At, const FVector& Vel, float Size, float Shade);
	FVector ToWorld(const FVector& PitchM) const;
};
