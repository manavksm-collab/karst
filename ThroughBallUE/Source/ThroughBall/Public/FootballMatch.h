// AFootballMatch: owns the match simulation and everything you see.
// It runs TB::Sim at a fixed 60 Hz, builds the pitch, stadium, players and ball from engine
// basic shapes at BeginPlay, animates the players procedurally and drives the broadcast camera.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FootballSim.h"
#include "FootballMatch.generated.h"

class UCameraComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UInstancedStaticMeshComponent;
class USoundBase;
class UAudioComponent;

// Scene components of one jointed player figure (owned and kept alive by AFootballMatch::Parts).
struct FTBFigure
{
	USceneComponent* Root = nullptr;
	USceneComponent* Pose = nullptr;
	USceneComponent* Pelvis = nullptr;
	USceneComponent* Chest = nullptr;
	USceneComponent* Hip[2] = {};
	USceneComponent* Knee[2] = {};
	USceneComponent* Shoulder[2] = {};
	USceneComponent* Elbow[2] = {};
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FTBMatchSound, float, Value);

UCLASS()
class THROUGHBALL_API AFootballMatch : public AActor
{
	GENERATED_BODY()

public:
	AFootballMatch();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	// --- called by AFootballPlayerController ---
	// Held = buttons down now; Taps = buttons pressed since the last frame (kept until the next sim step).
	void FeedInput(const TB::Input& Held, const TB::Input& Taps);
	void StartMatch();
	void ContinueAfterBreak();   // half time -> second half, full time -> menu
	void TogglePause() { bPaused = !bPaused; }
	void CycleCamera() { CameraIndex = (CameraIndex + 1) % 3; }
	void ChangeDifficulty(int Delta) { Difficulty = FMath::Clamp(Difficulty + Delta, 0, 2); }
	void ChangeLength(int Delta) { LengthIndex = FMath::Clamp(LengthIndex + Delta, 0, 2); }

	// --- read by AFootballHUD ---
	bool HasSim() const { return Sim.IsValid(); }
	const TB::Sim& GetSim() const { return *Sim; }
	bool IsInMenu() const { return bMenu; }
	bool IsPaused() const { return bPaused; }
	int GetDifficulty() const { return Difficulty; }
	int GetLengthMinutes() const { return LengthIndex == 0 ? 4 : LengthIndex == 1 ? 6 : 10; }
	const TCHAR* GetCameraName() const { return CameraIndex == 0 ? TEXT("Wide") : CameraIndex == 1 ? TEXT("Broadcast") : TEXT("Close"); }
	static FVector ToWorld(float X, float Y, float Z) { return FVector((X - TB::PW / 2) * 100.f, (Y - TB::CY) * 100.f, Z * 100.f); }
	static FLinearColor HexColor(uint32 Hex) { return FLinearColor(FColor((Hex >> 16) & 255, (Hex >> 8) & 255, Hex & 255)); }

	// Optional sounds. Leave empty for a silent match, or set them in a Blueprint subclass
	// (and point AFootballGameMode::MatchClass at it).
	UPROPERTY(EditAnywhere, Category = "Through Ball|Audio") TObjectPtr<USoundBase> KickSound;
	UPROPERTY(EditAnywhere, Category = "Through Ball|Audio") TObjectPtr<USoundBase> WhistleSound;
	UPROPERTY(EditAnywhere, Category = "Through Ball|Audio") TObjectPtr<USoundBase> RoarSound;
	UPROPERTY(EditAnywhere, Category = "Through Ball|Audio") TObjectPtr<USoundBase> CrowdLoop;

	UPROPERTY(BlueprintAssignable, Category = "Through Ball|Audio") FTBMatchSound OnKick;    // kick speed in m/s
	UPROPERTY(BlueprintAssignable, Category = "Through Ball|Audio") FTBMatchSound OnWhistle; // number of blasts
	UPROPERTY(BlueprintAssignable, Category = "Through Ball|Audio") FTBMatchSound OnRoar;    // 0..1

private:
	TUniquePtr<TB::Sim> Sim;
	TB::Input HeldInput, TapInput;
	float Accumulator = 0.f;
	bool bMenu = true, bPaused = false;
	int Difficulty = 1, LengthIndex = 1, CameraIndex = 1;
	FVector CamPos = FVector(0, 8000, 3000), CamLook = FVector::ZeroVector;
	FTBFigure Figures[22];

	UPROPERTY() TObjectPtr<USceneComponent> Root;
	UPROPERTY() TObjectPtr<UCameraComponent> Camera;
	UPROPERTY() TObjectPtr<UStaticMesh> CubeMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> SphereMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> CylinderMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> PlaneMesh;
	UPROPERTY() TObjectPtr<UMaterialInterface> BaseMaterial;
	UPROPERTY() TMap<uint32, TObjectPtr<UMaterialInstanceDynamic>> Materials;
	UPROPERTY() TArray<TObjectPtr<USceneComponent>> Parts; // keeps runtime components referenced
	UPROPERTY() TObjectPtr<UStaticMeshComponent> BallMesh;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Cursor;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> TargetRing;
	UPROPERTY() TObjectPtr<UAudioComponent> CrowdAudio;

	UMaterialInstanceDynamic* Mat(uint32 Hex);
	USceneComponent* AddPivot(USceneComponent* Parent, const FVector& Loc);
	UStaticMeshComponent* AddPart(USceneComponent* Parent, UStaticMesh* Mesh, uint32 Hex, const FVector& Loc, const FVector& SizeCm,
		const FRotator& Rot = FRotator::ZeroRotator, bool bShadow = true);
	void AddLine(float X1, float Y1, float X2, float Y2, float Width = .12f);
	void AddArc(float CenterX, float CenterY, float Radius, float A0, float A1, int Segments);
	UInstancedStaticMeshComponent* AddInstanced(uint32 Hex);

	void BuildLighting();
	void BuildPitch();
	void BuildGoal(float GoalLineX, int OutDir);
	void BuildStadium();
	void BuildPlayers();
	void AnimateFigure(FTBFigure& F, const TB::View::P& V, float T);
	void UpdateCamera(const TB::View& V, float Dt);
	void PlayEvents();
};
