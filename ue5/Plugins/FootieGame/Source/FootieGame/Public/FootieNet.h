#pragma once
#include "CoreMinimal.h"

class UProceduralMeshComponent;

// A goal net that gives. Each panel (roof, back, sides) is a grid of points that move along the
// panel's outward normal: the ball pushes them out where it meets the mesh, and when it drops away
// the mesh springs back and ripples (a damped wave equation, edges tied to the frame).
// Positions are in pitch space, meters; the mesh component sits on the pitch transform.
class FOOTIEGAME_API FFootieNet
{
public:
	// corners A-B-C-D in order around the panel; Out = outward normal (away from the goal mouth)
	void AddPanel(const FVector& A, const FVector& B, const FVector& C, const FVector& D, const FVector& Out, float Spacing = 0.15f);
	void Build(UProceduralMeshComponent* InMesh);
	// Ball: ball centre in pitch space (the visual ball, so replays ripple too)
	void Tick(float Dt, const FVector& Ball, float BallR);
	bool IsMoving() const { return bMoving; }

private:
	struct FPanel { int32 First = 0, NU = 0, NV = 0; float HU = 0.f, HV = 0.f; FVector Out = FVector::UpVector; };
	TArray<FPanel> Panels;
	TArray<FVector> Rest, Nrm, Pos;
	TArray<FVector2D> UV;
	TArray<int32> Tri;
	TArray<float> Disp, Vel;
	TWeakObjectPtr<UProceduralMeshComponent> Mesh;
	FBox Bounds = FBox(ForceInit);
	float Accum = 0.f;
	bool bMoving = false;
	void Push(const FVector& Ball, float BallR);
	void Simulate(float H);
	void Upload();
};
