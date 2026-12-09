#include "FootieBall.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

using namespace Footie;

AFootieBall::AFootieBall()
{
	PrimaryActorTick.bCanEverTick = false; // stepped by AFootieMatch
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetCastShadow(true);
	// the match ball (32 panels, modelled in Blender by ue5/Blender/make_ball.py), drawn a touch larger than life
	// so it reads from the broadcast camera; the engine sphere if it has not been imported
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Ball(TEXT("/Game/Footie/Ball/SM_Ball.SM_Ball"));
	if (Ball.Succeeded()) { Mesh->SetStaticMesh(Ball.Object); Mesh->SetRelativeScale3D(FVector(1.12f)); }
	else if (UStaticMesh* S = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")))
	{
		Mesh->SetStaticMesh(S);
		Mesh->SetRelativeScale3D(FVector(BallR * 2.f)); // engine sphere is 100 cm across -> 22 cm
	}
	Shadow = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Shadow"));
	Shadow->SetupAttachment(Mesh);
	Shadow->SetUsingAbsoluteLocation(true); Shadow->SetUsingAbsoluteRotation(true); Shadow->SetUsingAbsoluteScale(true);
	Shadow->SetCollisionEnabled(ECollisionEnabled::NoCollision); Shadow->SetCastShadow(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShadowMat(TEXT("/Game/Footie/Ball/M_BallShadow.M_BallShadow"));
	if (Plane.Succeeded() && ShadowMat.Succeeded()) { Shadow->SetStaticMesh(Plane.Object); Shadow->SetMaterial(0, ShadowMat.Object); }
	else Shadow->SetVisibility(false);
}

void AFootieBall::Place(float X, float Y, float Z)
{
	Pos = FVector(X, Y, Z); Vel = FVector::ZeroVector; Spin = FVector::ZeroVector; InGoal = 0;
}

void AFootieBall::Kick(const FVector& Velocity, const FVector& InSpin, AFootiePlayer* By)
{
	Vel = Velocity; Spin = InSpin; Holder = nullptr;
	if (By) LastTouch = By;
}

void AFootieBall::Step(float Dt) { Integrate(Pos, Vel, Spin, Dt, this); }

void AFootieBall::Integrate(FVector& P, FVector& V, FVector& W, float Dt, AFootieBall* Ev)
{
	const float Sp = V.Size();
	FVector A(0, 0, -Gravity);
	if (Sp > 0.1f) { A += V * (-Drag * Sp); A += FVector::CrossProduct(W, V) * Magnus; }
	const bool bAir = P.Z > BallR + 0.005f || V.Z > 0.05f;
	if (bAir) { V += A * Dt; W *= FMath::Exp(-0.25f * Dt); }
	else
	{
		V.Z = 0; P.Z = BallR;
		const float H = FVector2D(V.X, V.Y).Size();
		if (H > 0)
		{
			const float Dec = (Roll + Drag * H * H * 0.6f) * Dt, K = FMath::Max(0.f, H - Dec) / H;
			V.X *= K; V.Y *= K;
		}
		W *= FMath::Exp(-3.f * Dt);
		if (H > 1) { const FVector M = FVector::CrossProduct(W, V) * (Magnus * 0.5f); V.X += M.X * Dt; V.Y += M.Y * Dt; }
	}
	const FVector Prev = P;
	P += V * Dt;
	if (P.Z < BallR)
	{
		P.Z = BallR;
		if (V.Z < -1.2f)
		{
			// a hard landing gives back less, the grass grips and slows it, and spin bites:
			// topspin kicks it on, backspin checks it up, sidespin kicks it sideways
			const float E = FMath::Clamp(Restitution + 0.06f - 0.012f * -V.Z, 0.4f, Restitution + 0.06f);
			V.Z = -V.Z * E;
			const FVector Kick = FVector::CrossProduct(W, FVector(0, 0, 1)) * (BallR * 0.25f);
			V.X = V.X * 0.84f - Kick.X; V.Y = V.Y * 0.84f - Kick.Y;
			W *= 0.55f;
		}
		else V.Z = 0;
	}
	for (int32 S = -1; S <= 1; S += 2)
	{
		const float GX = S * (HalfL + PostR);
		if (FMath::Abs(P.X - GX) > 3.f) continue;
		// posts
		for (float PY : { -GoalHalfW - PostR, GoalHalfW + PostR })
		{
			if (P.Z > GoalH + PostR) continue;
			const float DX = P.X - GX, DY = P.Y - PY, D = FMath::Sqrt(DX * DX + DY * DY), R = BallR + PostR;
			if (D < R && D > 1e-5f)
			{
				const float NX = DX / D, NY = DY / D, VN = V.X * NX + V.Y * NY;
				if (VN < 0) { V.X -= 1.6f * VN * NX; V.Y -= 1.6f * VN * NY; if (Ev) Ev->bHitPost = true; }
				P.X = GX + NX * R; P.Y = PY + NY * R;
			}
		}
		// crossbar
		if (FMath::Abs(P.Y) < GoalHalfW + PostR)
		{
			const float DX = P.X - GX, DZ = P.Z - (GoalH + PostR), D = FMath::Sqrt(DX * DX + DZ * DZ), R = BallR + PostR;
			if (D < R && D > 1e-5f)
			{
				const float NX = DX / D, NZ = DZ / D, VN = V.X * NX + V.Z * NZ;
				if (VN < 0) { V.X -= 1.6f * VN * NX; V.Z -= 1.6f * VN * NZ; if (Ev) Ev->bHitPost = true; }
				P.X = GX + NX * R; P.Z = GoalH + PostR + NZ * R;
			}
		}
		// inside the goal: the net soaks up the ball
		const bool InX = S * P.X > HalfL && S * P.X < HalfL + GoalDepth + 0.5f, InY = FMath::Abs(P.Y) < GoalHalfW, InZ = P.Z < GoalH;
		if (InX && InY && InZ)
		{
			if (Ev && Ev->InGoal == 0 && S * Prev.X <= HalfL + 0.02f) Ev->InGoal = S;
			const float Back = HalfL + NetBackAt(P.Z) - BallR; // sloping back net
			// the mesh gives: the ball stretches the net (a stiff spring that soaks up the pace), then drops out of it
			const float NetGive = 0.42f;
			if (S * P.X > Back)
			{
				const float Pen = S * P.X - Back;
				if (Ev && Pen < 0.03f && S * V.X > 2.f) Ev->bHitNet = true;
				V.X -= S * Pen * 950.f * Dt;
				V *= FMath::Max(0.f, 1.f - (S * V.X < 0.f ? 45.f : 10.f) * Dt); // the mesh soaks it up: little comes back out
				if (Pen > NetGive) { P.X = S * (Back + NetGive); if (S * V.X > 0) V.X *= -0.1f; }
			}
			const float SideIn = GoalHalfW - BallR;
			if (FMath::Abs(P.Y) > SideIn)
			{
				const float Pen = FMath::Abs(P.Y) - SideIn, Sg = FMath::Sign(P.Y);
				if (Ev && Pen < 0.03f && Sg * V.Y > 2.f) Ev->bHitNet = true;
				V.Y -= Sg * Pen * 950.f * Dt; V *= FMath::Max(0.f, 1.f - (Sg * V.Y < 0.f ? 40.f : 10.f) * Dt);
				if (Pen > BallR * 0.85f) { P.Y = Sg * (SideIn + BallR * 0.85f); if (Sg * V.Y > 0) V.Y *= -0.1f; }
			}
			if (P.Z > GoalH - BallR)
			{
				const float Pen = P.Z - (GoalH - BallR);
				V.Z -= Pen * 950.f * Dt; V *= FMath::Max(0.f, 1.f - 9.f * Dt);
				if (Pen > BallR * 0.85f) { P.Z = GoalH - BallR * 0.15f; if (V.Z > 0) V.Z *= -0.1f; }
			}
		}
	}
}

void AFootieBall::Predict(const FVector& P0, const FVector& V0, const FVector& W0, float Secs, TArray<FVector>& Out, float StepS)
{
	FVector P = P0, V = V0, W = W0; Out.Reset(); Out.Add(P);
	const int32 Sub = 4; const float Dt = StepS / Sub;
	for (float T = StepS; T <= Secs; T += StepS)
	{
		for (int32 K = 0; K < Sub; ++K) Integrate(P, V, W, Dt, nullptr);
		Out.Add(P);
		if (V.SizeSquared() < 0.01f && P.Z <= BallR + 0.01f) break;
	}
}

FVector AFootieBall::SolveShot(const FVector& From, const FVector& Target, float Speed, const FVector& InSpin)
{
	FVector Flat(Target.X - From.X, Target.Y - From.Y, 0); const float Dist = Flat.Size(); Flat /= FMath::Max(Dist, 1e-3f);
	float Lo = -0.2f, Hi = 0.9f; FVector Best = Flat * Speed;
	for (int32 I = 0; I < 14; ++I)
	{
		const float El = (Lo + Hi) * 0.5f;
		FVector V = Flat * (FMath::Cos(El) * Speed); V.Z = FMath::Sin(El) * Speed;
		FVector P = From, VV = V, W = InSpin; float Y = -10.f;
		for (int32 K = 0; K < 600; ++K)
		{
			Integrate(P, VV, W, 1.f / 120.f, nullptr);
			if ((P.X - From.X) * Flat.X + (P.Y - From.Y) * Flat.Y >= Dist) { Y = P.Z; break; }
			if (VV.SizeSquared() < 0.5f) break;
		}
		Best = V;
		if (Y < Target.Z) Lo = El; else Hi = El;
	}
	return Best;
}

FVector AFootieBall::SolveLob(const FVector& From, const FVector& Target, float Elevation)
{
	FVector Flat(Target.X - From.X, Target.Y - From.Y, 0); const float Dist = Flat.Size(); Flat /= FMath::Max(Dist, 1e-3f);
	float Lo = 3.f, Hi = 40.f; FVector V = Flat;
	for (int32 I = 0; I < 16; ++I)
	{
		const float S = (Lo + Hi) * 0.5f;
		FVector VV = Flat * (FMath::Cos(Elevation) * S); VV.Z = FMath::Sin(Elevation) * S;
		FVector P = From, Q = VV, W = FVector::ZeroVector; float Land = 0;
		for (int32 K = 0; K < 900; ++K)
		{
			const float PZ = P.Z; Integrate(P, Q, W, 1.f / 120.f, nullptr);
			if (K > 5 && PZ > BallR + 0.003f && P.Z <= BallR + 0.003f) { Land = (P.X - From.X) * Flat.X + (P.Y - From.Y) * Flat.Y; break; }
		}
		V = VV; if (Land < Dist) Lo = S; else Hi = S;
	}
	return V;
}

void AFootieBall::SyncVisual(const FTransform& PitchToWorld, float Dt)
{
	SetActorLocation(PitchToWorld.TransformPosition(Pos * 100.f));
	// rolling: angular velocity from ground contact; airborne: stored spin
	const FVector Wv = OnGround() ? FVector(-Vel.Y, Vel.X, 0) / BallR : Spin;
	const float Ang = Wv.Size() * Dt;
	if (Ang > 1e-5f) VisualRot = FQuat(Wv.GetSafeNormal(), Ang) * VisualRot;
	SetActorRotation(PitchToWorld.GetRotation() * VisualRot);
	if (Shadow && Shadow->IsVisible())
	{
		// darker and tighter on the ground, wider and fainter as it climbs
		if (!ShadowMID) ShadowMID = Shadow->CreateAndSetMaterialInstanceDynamic(0);
		const float H = FMath::Max(0.f, Pos.Z - BallR);
		Shadow->SetWorldLocationAndRotation(PitchToWorld.TransformPosition(FVector(Pos.X, Pos.Y, 0.012f) * 100.f), PitchToWorld.GetRotation());
		Shadow->SetWorldScale3D(FVector(FMath::Lerp(0.42f, 1.1f, FMath::Clamp(H / 6.f, 0.f, 1.f))));
		if (ShadowMID) ShadowMID->SetScalarParameterValue(TEXT("Strength"), 0.6f * FMath::Clamp(1.f - H / 9.f, 0.12f, 1.f));
	}
}
