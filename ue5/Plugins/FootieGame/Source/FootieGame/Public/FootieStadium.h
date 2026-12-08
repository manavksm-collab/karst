#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FootieStadium.generated.h"

class UProceduralMeshComponent;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;

// One seat of the bowl: where a fan stands, which way they face, and who they are likely to support.
struct FFootieSeat
{
	FVector At;          // world, on the tread (floor of the row)
	float Yaw = 0.f;     // world yaw facing the pitch
	uint8 Tier = 0;      // 0 lower, 1 upper
	uint8 Stand = 0;     // 0 main (camera side), 1 far side, 2 west end (away fans), 3 east end
	float Row01 = 0.f;   // 0 front row .. 1 back row of its tier
};

// A two-tier football stadium built around the pitch at runtime: concrete terraces with seats in every row and
// aisles between blocks, a walkway and glazed boxes behind the lower tier, an upper tier with an LED ribbon on its
// balcony (far side and both ends), a cantilevered roof with a light strip on its leading edge, the facade, a
// single-tier main stand under the TV gantry (the broadcast camera sits above it), the players' tunnel and dugouts.
// All in pitch space (meters, origin at the centre spot); materials come from Tools/make_stadium_assets.py.
UCLASS()
class FOOTIEGAME_API AFootieStadium : public AActor
{
	GENERATED_BODY()
public:
	AFootieStadium();
	void Build(const FTransform& PitchToWorld, float HalfL, float HalfW, const FLinearColor& Home, const FLinearColor& Away);
	const TArray<FFootieSeat>& GetSeats() const { return Seats; }
	// where the two big screens hang (world), facing the centre spot
	TArray<FTransform> ScreenSpots;
	// the LED ribbon: team colours scrolling; Celebrate flashes a colour for a few seconds
	void Celebrate(const FLinearColor& Color, float Seconds = 8.f);
	// repaint seats and the LED ribbon for the clubs actually playing
	void SetTeams(const FLinearColor& Home, const FLinearColor& Away);
	void Tick(float Dt) override;

private:
	UPROPERTY() UProceduralMeshComponent* Shell = nullptr;
	UPROPERTY() UInstancedStaticMeshComponent* SeatMesh = nullptr;
	UPROPERTY() UMaterialInstanceDynamic* Led = nullptr;
	TArray<FFootieSeat> Seats;
	TArray<uint8> SeatKind; TArray<float> SeatShade; // 0 home, 1 away, 2 grey, 3 dim home
	void PaintSeats();
	FTransform P2W; float HL = 52.5f, HW = 34.f;
	FLinearColor HomeC, AwayC, FlashC; float FlashTime = 0.f;

	// section buffers (one per material)
	struct FSec { TArray<FVector> V; TArray<int32> T; TArray<FVector> N; TArray<FVector2D> UV; };
	TArray<FSec> Secs;
	FVector W(const FVector& P) const; // pitch -> component space (cm)
	void Quad(int32 S, const FVector& A, const FVector& B, const FVector& C, const FVector& D, const FVector& Hint, float U0, float U1, float V0, float V1);
	void Tri(int32 S, const FVector& A, const FVector& B, const FVector& C, const FVector& Hint);
	void Box(int32 S, const FVector& From, const FVector& To, float Width, float Height, const FVector& Up = FVector::UpVector);
};
