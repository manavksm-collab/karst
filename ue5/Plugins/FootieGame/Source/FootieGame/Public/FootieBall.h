#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FootieTypes.h"
#include "FootieBall.generated.h"

class AFootiePlayer;

// Kinematic football. Physics runs in pitch space (meters) with gravity, quadratic drag,
// Magnus lift from spin, bounces, rolling friction, posts, crossbar and nets.
UCLASS()
class FOOTIEGAME_API AFootieBall : public AActor
{
	GENERATED_BODY()
public:
	AFootieBall();

	UPROPERTY(VisibleAnywhere) UStaticMeshComponent* Mesh;
	// soft contact shadow on the turf: tells you how high the ball is at a glance
	UPROPERTY(VisibleAnywhere) UStaticMeshComponent* Shadow;
	UPROPERTY() class UMaterialInstanceDynamic* ShadowMID = nullptr;

	FVector Pos = FVector(0, 0, Footie::BallR);  // pitch space, meters
	FVector Vel = FVector::ZeroVector;
	FVector Spin = FVector::ZeroVector;           // rad/s
	UPROPERTY() AFootiePlayer* Holder = nullptr;  // dribbling / holding player
	UPROPERTY() AFootiePlayer* LastTouch = nullptr;
	int32 InGoal = 0;      // +1 / -1 once the whole ball crossed that goal line under the bar
	bool bHitPost = false, bHitNet = false;

	void Place(float X, float Y, float Z = Footie::BallR);
	void Kick(const FVector& Velocity, const FVector& InSpin, AFootiePlayer* By);
	void Step(float Dt);
	bool OnGround() const { return Pos.Z <= Footie::BallR + 0.02f && FMath::Abs(Vel.Z) < 0.8f; }
	void SyncVisual(const FTransform& PitchToWorld, float Dt);

	// shared integrator (live ball and predictor)
	static void Integrate(FVector& P, FVector& V, FVector& W, float Dt, AFootieBall* Events);
	// launch velocity of a given speed (and spin) that passes through Target; elevation search
	static FVector SolveShot(const FVector& From, const FVector& Target, float Speed, const FVector& InSpin);
	// lofted ball that first lands at Target (ground) with the given elevation angle (rad)
	static FVector SolveLob(const FVector& From, const FVector& Target, float Elevation);
	// sampled future path
	static void Predict(const FVector& P0, const FVector& V0, const FVector& W0, float Secs, TArray<FVector>& OutPos, float Step = 1.f / 30.f);

private:
	FQuat VisualRot = FQuat::Identity;
};
