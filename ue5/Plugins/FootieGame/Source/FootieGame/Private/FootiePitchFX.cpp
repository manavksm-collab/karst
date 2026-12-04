#include "FootiePitchFX.h"
#include "FootieMatch.h"
#include "FootieBall.h"
#include "FootiePlayer.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/Canvas.h"
#include "CanvasItem.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "Camera/PlayerCameraManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TextureResource.h"

using namespace Footie;

namespace
{
	const FVector2D Ext(HalfL + 8.f, HalfW + 7.f); // the wear map covers the slab: pitch + run-off
	constexpr int32 MaxChips = 360, MaxClods = 48;

	UTexture2D* MakeTexture(UObject* Outer, int32 N, TFunctionRef<float(float, float)> Fn)
	{
		UTexture2D* T = UTexture2D::CreateTransient(N, N, PF_B8G8R8A8);
		if (!T) return nullptr;
		T->SRGB = false; T->Filter = TF_Bilinear; T->AddressX = T->AddressY = TA_Clamp;
		FColor* Px = static_cast<FColor*>(T->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE));
		for (int32 y = 0; y < N; ++y) for (int32 x = 0; x < N; ++x)
		{
			const uint8 V = (uint8)FMath::Clamp(FMath::RoundToInt(Fn((x + 0.5f) / N * 2 - 1, (y + 0.5f) / N * 2 - 1) * 255.f), 0, 255);
			Px[y * N + x] = FColor(V, V, V, V);
		}
		T->GetPlatformData()->Mips[0].BulkData.Unlock();
		T->UpdateResource();
		return T;
	}
}

AFootiePitchFX::AFootiePitchFX()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork; // after the match moved players and ball
	PrimaryActorTick.bTickEvenWhenPaused = true;     // the blades still follow the camera in the pause menu
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AFootiePitchFX::BeginPlay()
{
	Super::BeginPlay();
	// soft round brush (rgb and alpha carry the falloff, for additive stamping) and a flat white for the fade
	Brush = MakeTexture(this, 64, [](float X, float Y) { const float R = FMath::Sqrt(X * X + Y * Y); return R >= 1 ? 0.f : FMath::Square(1 - R * R); });
	White = MakeTexture(this, 4, [](float, float) { return 1.f; });
}

FVector AFootiePitchFX::ToWorld(const FVector& P) const { return Match ? Match->PitchToWorldPos(P) : P * 100.f; }

bool AFootiePitchFX::Init(AFootieMatch* InMatch, UStaticMeshComponent* Surface)
{
	Match = InMatch;
	UMaterialInterface* Turf = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Footie/Stadium/M_Pitch.M_Pitch"));
	UMaterialInterface* Shell = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Footie/Stadium/M_PitchShell.M_PitchShell"));
	Wear = LoadObject<UTextureRenderTarget2D>(nullptr, TEXT("/Game/Footie/Stadium/RT_PitchWear.RT_PitchWear"));
	if (!Turf || !Wear || !Surface) return false;
	UKismetRenderingLibrary::ClearRenderTarget2D(this, Wear, FLinearColor::Black);

	const FTransform& PW = Match->PitchToWorld;
	const FVector Axis = PW.GetRotation().GetForwardVector();
	auto Setup = [&](UMaterialInstanceDynamic* M)
	{
		M->SetVectorParameterValue(TEXT("Origin"), FLinearColor(PW.GetLocation()));
		M->SetVectorParameterValue(TEXT("Axis"), FLinearColor(Axis.X, Axis.Y, 0.f));
		M->SetScalarParameterValue(TEXT("HalfL"), HalfL); M->SetScalarParameterValue(TEXT("HalfW"), HalfW);
		M->SetVectorParameterValue(TEXT("GrassA"), Match->GrassA); M->SetVectorParameterValue(TEXT("GrassB"), Match->GrassB);
		M->SetTextureParameterValue(TEXT("Wear"), Wear);
	};
	SurfaceMID = UMaterialInstanceDynamic::Create(Turf, this); Setup(SurfaceMID);
	Surface->SetMaterial(0, SurfaceMID);

	// shells of blades: a 36 m patch that follows close cameras
	UStaticMesh* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
	if (Shell && Plane)
	{
		ShellMID = UMaterialInstanceDynamic::Create(Shell, this); Setup(ShellMID);
		for (int32 i = 0; i < ShellLayers; ++i)
		{
			UStaticMeshComponent* S = NewObject<UStaticMeshComponent>(this);
			S->SetupAttachment(RootComponent); S->RegisterComponent();
			S->SetStaticMesh(Plane); S->SetMaterial(0, ShellMID);
			S->SetCollisionEnabled(ECollisionEnabled::NoCollision); S->SetCastShadow(false);
			S->SetCustomPrimitiveDataFloat(0, (i + 1.f) / ShellLayers);
			S->SetWorldScale3D(FVector(36.f, 36.f, 1.f));
			S->SetVisibility(false);
			Shells.Add(S);
		}
	}
	// grass chips (two-sided slivers) and soil clods
	UMaterialInterface* BitMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Footie/Stadium/M_GrassBit.M_GrassBit"));
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	auto MakeISM = [&](UStaticMesh* Mesh, int32 N)
	{
		UInstancedStaticMeshComponent* I = NewObject<UInstancedStaticMeshComponent>(this);
		I->SetupAttachment(RootComponent); I->RegisterComponent();
		I->SetStaticMesh(Mesh); if (BitMat) I->SetMaterial(0, BitMat);
		I->SetCollisionEnabled(ECollisionEnabled::NoCollision); I->SetCastShadow(false);
		I->SetMobility(EComponentMobility::Movable);
		I->NumCustomDataFloats = 1;
		TArray<FTransform> Hidden; Hidden.Init(FTransform(FQuat::Identity, FVector(0, 0, -100000), FVector::ZeroVector), N);
		I->AddInstances(Hidden, false, true);
		return I;
	};
	if (Plane) { Chips = MakeISM(Plane, MaxChips); ChipBits.SetNum(MaxChips); }
	if (Cube) { Clods = MakeISM(Cube, MaxClods); ClodBits.SetNum(MaxClods); }
	return true;
}

void AFootiePitchFX::Emit(TArray<FBit>& Bits, int32& Next, UInstancedStaticMeshComponent* ISM, const FVector& At, const FVector& Vel, float Size, float Shade)
{
	if (!ISM || Bits.Num() == 0) return;
	const int32 I = Next; Next = (Next + 1) % Bits.Num();
	FBit& B = Bits[I];
	B.P = At; B.V = Vel; B.Axis = FMath::VRand(); B.Spin = FMath::FRandRange(8.f, 25.f) * (FMath::RandBool() ? 1 : -1);
	B.Angle = FMath::FRandRange(0.f, 6.28f); B.Size = Size; B.Life = 0; B.Rest = 0; B.bActive = true;
	ISM->SetCustomDataValue(I, 0, Shade, true);
}

void AFootiePitchFX::Spray(const FVector& At, const FVector2D& Dir, float Power, int32 NumChips, int32 NumClods)
{
	const FVector2D D = Dir.IsNearlyZero() ? FVector2D(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f)).GetSafeNormal() : Dir.GetSafeNormal();
	auto Launch = [&](float Speed, float Up)
	{
		const FVector2D J = (D + FVector2D(FMath::FRandRange(-0.7f, 0.7f), FMath::FRandRange(-0.7f, 0.7f))).GetSafeNormal();
		return FVector(J.X * Speed, J.Y * Speed, Up);
	};
	const FVector Base(At.X, At.Y, 0.02f);
	for (int32 i = 0; i < NumChips; ++i)
		Emit(ChipBits, NextChip, Chips, Base + FVector(FMath::FRandRange(-0.12f, 0.12f), FMath::FRandRange(-0.12f, 0.12f), 0),
			Launch(FMath::FRandRange(0.8f, 3.5f) * (0.6f + Power), FMath::FRandRange(1.5f, 4.5f) * (0.6f + Power * 0.8f)), FMath::FRandRange(0.7f, 1.3f), FMath::FRandRange(0.f, 0.25f));
	for (int32 i = 0; i < NumClods; ++i)
		Emit(ClodBits, NextClod, Clods, Base, Launch(FMath::FRandRange(0.6f, 2.5f) * (0.5f + Power), FMath::FRandRange(1.f, 3.f) * (0.5f + Power * 0.6f)), FMath::FRandRange(0.6f, 1.4f), FMath::FRandRange(0.55f, 1.f));
}

void AFootiePitchFX::Watch(float Dt)
{
	if (!Match || !Match->Ball) return;
	const EFootieState S = Match->State;
	if (S == EFootieState::Menu) { bHaveBall = false; return; }
	const bool bLive = S != EFootieState::Replay;
	AFootieBall* B = Match->Ball;
	const FVector2D BP(B->Pos.X, B->Pos.Y);
	if (bHaveBall && bLive)
	{
		const FVector DV = B->Vel - LastBallVel;
		const bool bBounce = LastBallVel.Z < -2.5f && B->Vel.Z > 1.f && B->Pos.Z < 0.4f;
		if (bBounce)
		{
			const float Hard = FMath::Clamp(-LastBallVel.Z / 10.f, 0.f, 1.f);
			Spray(B->Pos, FVector2D(B->Vel.X, B->Vel.Y), Hard * 0.5f, 3 + FMath::RoundToInt(Hard * 8), 0);
			Stamp(BP, 0.3f, FLinearColor(0.15f, 0, 0.35f));
		}
		else if (DV.Size() > 4.f && B->Pos.Z < 0.6f)
		{
			// a kick off the turf: chips fly with the ball, the planted foot tears a little
			const float Power = FMath::Clamp(DV.Size() / 30.f, 0.f, 1.f);
			const FVector2D Dir(B->Vel.X, B->Vel.Y);
			Spray(B->Pos, Dir, Power, 5 + FMath::RoundToInt(Power * 16), Power > 0.55f ? 1 + FMath::RoundToInt(Power * 2) : 0);
			const FVector2D Foot = BP - Dir.GetSafeNormal() * 0.35f;
			Stamp(Foot, 0.22f + Power * 0.12f, FLinearColor(0.35f, 0.12f + Power * 0.25f, 0.3f));
		}
	}
	LastBallVel = B->Vel; bHaveBall = true;
	if (!bLive) return;

	StampAcc += Dt; DewAcc += Dt;
	const bool bDoStamp = StampAcc >= 0.08f;
	if (bDoStamp) StampAcc = 0.f;
	// the ball rolling through the dew
	if (DewAcc >= 0.04f)
	{
		DewAcc = 0.f;
		const float H = FVector2D(B->Vel.X, B->Vel.Y).Size();
		if (B->Pos.Z < BallR + 0.03f && H > 1.2f) Stamp(BP, 0.11f, FLinearColor(0.03f, 0, 0.22f * FMath::Min(1.f, H / 8.f)));
	}
	for (int32 t = 0; t < 2; ++t)
		for (AFootiePlayer* P : Match->Teams[t].Players)
		{
			if (!P) continue;
			const float Sp = P->Vel.Size();
			// slides: a long scuff and a spray of turf for as long as the lunge carries
			const bool bSlide = P->bKicking && Sp > 6.f;
			if (bSlide)
			{
				Stamp(P->Pos, 0.38f, FLinearColor(0.5f * Dt * 10.f, 0.35f * Dt * 10.f, 0.4f * Dt * 10.f));
				float& Acc = SlideSpray.FindOrAdd(P);
				Acc += Dt;
				if (Acc > 0.05f) { Acc = 0; Spray(FVector(P->Pos.X, P->Pos.Y, 0), P->Vel, 0.6f, 4, FMath::FRand() < 0.4f ? 1 : 0); }
			}
			// keeper dives: a scuffed landing patch
			bool& Was = WasDiving.FindOrAdd(P);
			if (Was && !P->bDiving)
			{
				Stamp(P->Pos, 0.9f, FLinearColor(0.6f, 0.f, 0.5f)); Stamp(P->Pos, 0.45f, FLinearColor(0.f, 0.35f, 0.f));
				Spray(FVector(P->Pos.X, P->Pos.Y, 0), P->Vel, 0.5f, 14, 2);
			}
			Was = P->bDiving;
			// footfalls: flattened grass and a trail through the dew
			if (bDoStamp && Sp > 1.5f)
				Stamp(P->Pos, 0.4f, FLinearColor(0.018f * FMath::Min(Sp, 9.f) / 4.f, 0.f, 0.1f));
		}
}

void AFootiePitchFX::FlushWear(bool bDecay)
{
	if (!Wear || !Brush || (Pending.Num() == 0 && !bDecay)) return;
	UCanvas* C = nullptr; FVector2D Size; FDrawToRenderTargetContext Ctx;
	UKismetRenderingLibrary::BeginDrawCanvasToRenderTarget(this, Wear, C, Size, Ctx);
	if (C)
	{
		if (bDecay && White)
		{
			// trampled grass springs back, dew settles again; scuffed soil (green) stays
			FCanvasTileItem T(FVector2D::ZeroVector, White->GetResource(), Size, FLinearColor(0.97f, 1.f, 0.985f, 1.f));
			T.BlendMode = SE_BLEND_Modulate;
			C->DrawItem(T);
		}
		for (const FStamp& S : Pending)
		{
			const FVector2D UV(0.5f + S.P.X / (2 * Ext.X), 0.5f + S.P.Y / (2 * Ext.Y));
			const FVector2D R(S.R / (2 * Ext.X) * Size.X, S.R / (2 * Ext.Y) * Size.Y);
			FCanvasTileItem T(UV * Size - R, Brush->GetResource(), R * 2, S.C);
			T.BlendMode = SE_BLEND_Additive;
			C->DrawItem(T);
		}
	}
	UKismetRenderingLibrary::EndDrawCanvasToRenderTarget(this, Ctx);
	Pending.Reset();
}

void AFootiePitchFX::StepBits(TArray<FBit>& Bits, UInstancedStaticMeshComponent* ISM, float Dt, const FVector& Scale, bool& bWasLive)
{
	if (!ISM) return;
	bool bAny = false;
	for (const FBit& B : Bits) bAny |= B.bActive;
	if (!bAny && !bWasLive) return; // nothing flying: leave the instances alone
	bWasLive = bAny;
	TArray<FTransform> X; X.SetNum(Bits.Num());
	for (int32 i = 0; i < Bits.Num(); ++i)
	{
		FBit& B = Bits[i];
		if (!B.bActive) { X[i] = FTransform(FQuat::Identity, FVector(0, 0, -100000), FVector::ZeroVector); continue; }
		B.Life += Dt;
		if (B.Rest <= 0)
		{
			B.V.Z -= Gravity * Dt;
			B.V *= FMath::Exp(-(Scale.Z < 0.03f ? 2.2f : 0.6f) * Dt); // chips flutter, clods drop
			B.P += B.V * Dt; B.Angle += B.Spin * Dt;
			if (B.P.Z <= 0.005f && B.V.Z < 0) { B.P.Z = 0.005f; B.Rest = 0.001f; }
		}
		else B.Rest += Dt;
		const float Fade = B.Rest > 0 ? FMath::Clamp(1.f - (B.Rest - 1.2f) / 0.8f, 0.f, 1.f) : 1.f;
		if (Fade <= 0 || B.Life > 6.f) { B.bActive = false; X[i] = FTransform(FQuat::Identity, FVector(0, 0, -100000), FVector::ZeroVector); continue; }
		const FQuat Q = Match ? Match->PitchToWorld.GetRotation() * FQuat(B.Axis, B.Angle) : FQuat(B.Axis, B.Angle);
		X[i] = FTransform(Q, ToWorld(B.P), Scale * B.Size * Fade);
	}
	ISM->BatchUpdateInstancesTransforms(0, X, true, true, true);
}

void AFootiePitchFX::UpdateShells()
{
	if (Shells.Num() == 0 || !Match) return;
	APlayerCameraManager* PCM = UGameplayStatics::GetPlayerCameraManager(this, 0);
	if (!PCM) return;
	const FTransform& PW = Match->PitchToWorld;
	const FVector Cam = PW.InverseTransformPosition(PCM->GetCameraLocation()) / 100.f;
	const FVector Fwd = PW.InverseTransformVectorNoScale(PCM->GetCameraRotation().Vector());
	// blades only read from a few metres; past that the turf material alone carries the look
	FVector2D Centre(Cam.X, Cam.Y);
	if (Fwd.Z < -0.05f) { const float T = FMath::Min(Cam.Z / -Fwd.Z, 14.f); Centre += FVector2D(Fwd.X, Fwd.Y) * T * 0.8f; }
	const bool bShow = Cam.Z < 9.f && FMath::Abs(Centre.X) < Ext.X + 5 && FMath::Abs(Centre.Y) < Ext.Y + 5;
	for (int32 i = 0; i < Shells.Num(); ++i)
	{
		Shells[i]->SetVisibility(bShow);
		if (bShow) Shells[i]->SetWorldLocationAndRotation(ToWorld(FVector(Centre.X, Centre.Y, GrassHeightCm / 100.f * (i + 1.f) / Shells.Num())), PW.GetRotation());
	}
}

void AFootiePitchFX::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!Match) return;
	if (GetWorld()->IsPaused()) { UpdateShells(); return; }
	Watch(Dt);
	DecayAcc += Dt;
	const bool bDecay = DecayAcc >= 0.25f && Match->State != EFootieState::Replay;
	if (bDecay) DecayAcc = 0.f;
	FlushWear(bDecay);
	StepBits(ChipBits, Chips, Dt, FVector(0.045f, 0.012f, 0.01f), bChipsLive);
	StepBits(ClodBits, Clods, Dt, FVector(0.06f, 0.05f, 0.04f), bClodsLive);
	UpdateShells();
}
