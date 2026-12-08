#include "FootieStadium.h"
#include "ProceduralMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/StaticMesh.h"

namespace
{
	enum ESec { Concrete, Facade, Soffit, Roof, Glass, LedSec, Light, Dark, NumSecs };
	const TCHAR* SecMat[NumSecs] = { TEXT("M_Stad_Concrete"), TEXT("M_Stad_Facade"), TEXT("M_Stad_Soffit"), TEXT("M_Stad_Roof"),
		TEXT("M_Stad_Glass"), TEXT("M_Stad_LED"), TEXT("M_Stad_Light"), TEXT("M_Stad_Dark") };
	const FLinearColor SecFallback[NumSecs] = { FLinearColor(0.32f, 0.32f, 0.33f), FLinearColor(0.55f, 0.57f, 0.6f), FLinearColor(0.08f, 0.08f, 0.09f),
		FLinearColor(0.42f, 0.44f, 0.47f), FLinearColor(0.35f, 0.3f, 0.2f), FLinearColor(0.1f, 0.2f, 0.6f), FLinearColor(1.f, 1.f, 0.95f), FLinearColor(0.01f, 0.01f, 0.01f) };

	// the bowl: a rounded rectangle around the pitch, rows following it outwards
	constexpr float Ofs = 9.f;        // pitch edge to the front wall
	constexpr float R0 = 15.f;        // corner radius at the front wall
	constexpr int32 Seg = 12;         // segments per corner
	constexpr int32 PerCorner = Seg + 1, NumSt = 4 * PerCorner;
	// lower tier
	constexpr float Z0 = 1.8f, T1 = 0.8f, R1 = 0.45f; constexpr int32 NL = 24;
	constexpr float DL = NL * T1, ZL = Z0 + (NL - 1) * R1, DB = DL + 2.3f;
	// upper tier (far side and ends)
	constexpr float DU = 18.f, ZU0 = 16.5f, T2 = 0.8f, R2 = 0.55f; constexpr int32 NU = 18;
	constexpr float DUB = DU + NU * T2, ZUT = ZU0 + (NU - 1) * R2;
	// roofs
	constexpr float ZRB = 29.f, ZRF = 31.f, DRF = 3.f;            // over the upper tier
	constexpr float ZRBN = 33.f, ZRFN = 34.5f, DRFN = 1.5f;        // over the main stand, above the TV gantry
}

AFootieStadium::AFootieStadium()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

FVector AFootieStadium::W(const FVector& P) const { return P * 100.f; }

void AFootieStadium::Quad(int32 S, const FVector& A, const FVector& B, const FVector& C, const FVector& D, const FVector& Hint, float U0, float U1, float V0, float V1)
{
	FSec& X = Secs[S];
	FVector N = FVector::CrossProduct(B - A, D - A).GetSafeNormal();
	if (N.IsNearlyZero()) N = FVector::CrossProduct(C - B, A - B).GetSafeNormal();
	if (FVector::DotProduct(N, Hint) < 0) N = -N;
	const int32 I = X.V.Num();
	X.V.Append({ W(A), W(B), W(C), W(D) });
	X.N.Append({ N, N, N, N });
	X.UV.Append({ FVector2D(U0, V0), FVector2D(U1, V0), FVector2D(U1, V1), FVector2D(U0, V1) });
	// wind towards the normal (the materials are two-sided anyway)
	if (FVector::DotProduct(FVector::CrossProduct(B - A, C - A), N) >= 0) X.T.Append({ I, I + 2, I + 1, I, I + 3, I + 2 });
	else X.T.Append({ I, I + 1, I + 2, I, I + 2, I + 3 });
}

void AFootieStadium::Tri(int32 S, const FVector& A, const FVector& B, const FVector& C, const FVector& Hint)
{
	FSec& X = Secs[S];
	FVector N = FVector::CrossProduct(B - A, C - A).GetSafeNormal();
	const bool bFlip = FVector::DotProduct(N, Hint) < 0;
	if (bFlip) N = -N;
	const int32 I = X.V.Num();
	X.V.Append({ W(A), W(B), W(C) }); X.N.Append({ N, N, N });
	X.UV.Append({ FVector2D(A.X + A.Y, A.Z), FVector2D(B.X + B.Y, B.Z), FVector2D(C.X + C.Y, C.Z) });
	if (bFlip) X.T.Append({ I, I + 1, I + 2 }); else X.T.Append({ I, I + 2, I + 1 });
}

void AFootieStadium::Box(int32 S, const FVector& From, const FVector& To, float Width, float Height, const FVector& Up)
{
	const FVector Ax = (To - From).GetSafeNormal();
	FVector Side = FVector::CrossProduct(Up, Ax).GetSafeNormal(); if (Side.IsNearlyZero()) Side = FVector::RightVector;
	const FVector U = FVector::CrossProduct(Ax, Side).GetSafeNormal();
	const FVector s = Side * Width * 0.5f, u = U * Height * 0.5f;
	const float L = FVector::Distance(From, To);
	const FVector a[4] = { From - s - u, From + s - u, From + s + u, From - s + u };
	const FVector b[4] = { To - s - u, To + s - u, To + s + u, To - s + u };
	for (int32 i = 0; i < 4; ++i)
	{
		const int32 j = (i + 1) % 4;
		Quad(S, a[i], a[j], b[j], b[i], ((a[i] + a[j]) * 0.5f - From).GetSafeNormal(), 0, L, 0, 1);
	}
	Quad(S, a[0], a[1], a[2], a[3], -Ax, 0, 1, 0, 1);
	Quad(S, b[0], b[1], b[2], b[3], Ax, 0, 1, 0, 1);
}

void AFootieStadium::Build(const FTransform& PitchToWorld, float HalfL, float HalfW, const FLinearColor& Home, const FLinearColor& Away)
{
	P2W = PitchToWorld; HL = HalfL; HW = HalfW; HomeC = Home; AwayC = Away;
	SetActorTransform(FTransform(PitchToWorld.GetRotation(), PitchToWorld.GetLocation()));
	Secs.SetNum(NumSecs);
	const float A0 = HL + Ofs - R0, B0 = HW + Ofs - R0;

	// stations round the loop (counter-clockwise from the east end), at offset d from the front wall
	auto Centre = [&](int32 C) { return FVector2D(C == 0 || C == 3 ? A0 : -A0, C < 2 ? B0 : -B0); };
	auto Ang = [&](int32 K) { const int32 C = K / PerCorner, J = K % PerCorner; return FMath::DegreesToRadians(C * 90.f + J * 90.f / Seg); };
	auto Nrm = [&](int32 K) { K = (K + NumSt) % NumSt; const float A = Ang(K); return FVector2D(FMath::Cos(A), FMath::Sin(A)); };
	auto St = [&](int32 K, float D) { K = (K + NumSt) % NumSt; return Centre(K / PerCorner) + Nrm(K) * (R0 + D); };
	auto P = [&](int32 K, float D, float Z) { const FVector2D Q = St(K, D); return FVector(Q.X, Q.Y, Z); };
	TArray<float> UAt; // arc length at each station, per offset (recomputed per strip)
	auto ArcU = [&](float D)
	{
		UAt.SetNum(NumSt + 1); UAt[0] = 0;
		for (int32 K = 0; K < NumSt; ++K) UAt[K + 1] = UAt[K] + FVector2D::Distance(St(K, D), St(K + 1, D));
	};
	auto EdgeN = [&](int32 E) { const FVector2D M = (Nrm(E) + Nrm(E + 1)).GetSafeNormal(); return FVector(M.X, M.Y, 0); };
	auto StandOf = [&](int32 E) -> uint8
	{
		const FVector M = EdgeN(E);
		if (FMath::Abs(M.Y) >= FMath::Abs(M.X)) return M.Y > 0 ? 1 : 0;
		return M.X < 0 ? 2 : 3;
	};
	TArray<bool> Upper; Upper.SetNum(NumSt);
	for (int32 E = 0; E < NumSt; ++E) Upper[E] = EdgeN(E).Y > -0.3f;

	// extrude a profile segment (D1,Z1)->(D2,Z2) round every edge in the mask
	auto Strip = [&](int32 S, int32 Mask, float D1, float Z1, float D2, float Z2, float In, float UpW, float V0, float V1)
	{
		ArcU(0.5f * (D1 + D2));
		for (int32 E = 0; E < NumSt; ++E)
		{
			if (Mask == 1 && !Upper[E]) continue;
			if (Mask == 2 && Upper[E]) continue;
			const FVector Hint = -EdgeN(E) * In + FVector::UpVector * UpW;
			Quad(S, P(E, D1, Z1), P(E + 1, D1, Z1), P(E + 1, D2, Z2), P(E, D2, Z2), Hint, UAt[E], UAt[E + 1], V0, V1);
		}
	};
	constexpr int32 All = 0, Up = 1, Main = 2;

	// ---- lower tier, all round: front wall, then tread and riser per row, then the walkway
	Strip(Concrete, All, 0, 0, 0, Z0, 1, 0, 0, Z0);
	for (int32 i = 0; i < NL; ++i)
	{
		const float Z = Z0 + i * R1, D = i * T1;
		Strip(Concrete, All, D, Z, D + T1, Z, 0, 1, Z, Z + T1);
		if (i < NL - 1) Strip(Concrete, All, D + T1, Z, D + T1, Z + R1, 1, 0, Z, Z + R1);
	}
	Strip(Concrete, All, DL, ZL, DB, ZL, 0, 1, 0, DB - DL);

	// ---- upper tier (far side and ends)
	const float ZSoffF = ZU0 - 2.f, ZSoffB = ZUT - 1.5f;
	const float ZSoffAtDB = ZSoffF + (DB - DU) / (DUB - DU) * (ZSoffB - ZSoffF);
	Strip(Glass, Up, DB, ZL, DB, ZSoffAtDB, 1, 0, 0, ZSoffAtDB - ZL);                 // glazed boxes behind the lower tier
	Strip(LedSec, Up, DU, ZSoffF, DU, ZU0, 1, 0, 0, 1);                                 // LED ribbon on the balcony
	Strip(Concrete, Up, DU, ZU0, DU, ZU0 + 0.9f, 1, 0, 0, 0.9f);                        // balcony wall
	for (int32 j = 0; j < NU; ++j)
	{
		const float Z = ZU0 + j * R2, D = DU + j * T2;
		Strip(Concrete, Up, D, Z, D + T2, Z, 0, 1, Z, Z + T2);
		if (j < NU - 1) Strip(Concrete, Up, D + T2, Z, D + T2, Z + R2, 1, 0, Z, Z + R2);
	}
	Strip(Concrete, Up, DUB, ZUT, DUB, ZUT + 1.2f, 1, 0, 0, 1.2f);                     // rear parapet
	Strip(Soffit, Up, DU, ZSoffF, DUB, ZSoffB, 0.3f, -1, 0, DUB - DU);                  // underside of the upper tier
	Strip(Facade, Up, DUB, 0, DUB, ZRB, -1, 0, 0, ZRB);                                 // facade / back wall
	Strip(Roof, Up, DUB, ZRB, DRF, ZRF, 0.2f, -1, 0, DUB - DRF);                        // cantilevered roof
	Strip(Roof, Up, DRF, ZRF - 0.9f, DRF, ZRF, 1, 0, 0, 1);                             // roof fascia
	Strip(Light, Up, DRF + 0.25f, ZRF - 0.88f, DRF + 2.2f, ZRF - 0.78f, 0, -1, 0, 1);   // light strip under the leading edge

	// ---- main stand (camera side): boxes and a tall back wall, the roof well above the TV gantry
	Strip(Glass, Main, DB, ZL, DB, 15.5f, 1, 0, 0, 15.5f - ZL);
	Strip(Facade, Main, DB, 15.5f, DB, ZRBN, 1, 0, 0, ZRBN - 15.5f);
	Strip(Roof, Main, DB, ZRBN, DRFN, ZRFN, 0.2f, -1, 0, DB - DRFN);
	Strip(Roof, Main, DRFN, ZRFN - 0.9f, DRFN, ZRFN, 1, 0, 0, 1);
	Strip(Light, Main, DRFN + 0.25f, ZRFN - 0.88f, DRFN + 2.2f, ZRFN - 0.78f, 0, -1, 0, 1);

	// ---- end caps where the upper tier stops (either side of the main stand)
	for (int32 K = 0; K < NumSt; ++K)
	{
		const bool bPrev = Upper[(K - 1 + NumSt) % NumSt], bThis = Upper[K];
		if (bPrev == bThis) continue;
		const FVector Out = FVector(Nrm(K).X, Nrm(K).Y, 0);
		const FVector Along = FVector(-Out.Y, Out.X, 0) * (bThis ? -1.f : 1.f); // away from the upper tier
		auto Q = [&](float D, float Z) { return P(K, D, Z); };
		Tri(Facade, Q(DB, 0), Q(DUB, 0), Q(DUB, ZRB), Along);
		Tri(Facade, Q(DB, 0), Q(DUB, ZRB), Q(DB, ZSoffAtDB), Along);
		Tri(Facade, Q(DB, ZSoffAtDB), Q(DUB, ZRB), Q(DU, ZU0 + 0.9f), Along);
		Tri(Facade, Q(DB, ZSoffAtDB), Q(DU, ZU0 + 0.9f), Q(DU, ZSoffF), Along);
		Tri(Roof, Q(DUB, ZRB), Q(DRF, ZRF), Q(DUB, ZRBN), Along);
	}

	// ---- roof trusses every ~12 m, and the light strip's lamps
	for (int32 E = 0; E < NumSt; ++E)
	{
		const bool bUp = Upper[E];
		const float DBack = bUp ? DUB : DB, ZBack = bUp ? ZRB : ZRBN, DFront = bUp ? DRF : DRFN, ZFront = bUp ? ZRF : ZRFN;
		const float Len = FVector2D::Distance(St(E, DFront), St(E + 1, DFront));
		const int32 N = FMath::Max(1, FMath::RoundToInt(Len / 12.f));
		for (int32 i = 0; i < N; ++i)
		{
			const float t = (i + 0.5f) / N;
			const FVector2D Back = FMath::Lerp(St(E, DBack), St(E + 1, DBack), t), Front = FMath::Lerp(St(E, DFront + 0.6f), St(E + 1, DFront + 0.6f), t);
			Box(Roof, FVector(Back.X, Back.Y, ZBack - 0.75f), FVector(Front.X, Front.Y, ZFront - 0.95f), 0.45f, 1.0f);
		}
	}

	// ---- TV gantry over the main stand, the players' tunnel and the dugouts
	{
		// the broadcast camera works about 19 m behind the front wall at 19 m: the platform sits behind it
		const float Y = -(HW + Ofs) - 20.5f;
		Box(Concrete, FVector(-28.f, Y, 17.4f), FVector(28.f, Y, 17.4f), 2.2f, 0.4f);
		Box(Roof, FVector(-28.f, Y - 1.05f, 18.1f), FVector(28.f, Y - 1.05f, 18.1f), 0.1f, 1.0f);
		const float FY = -(HW + Ofs);
		Quad(Dark, FVector(-2.4f, FY + 0.03f, 0), FVector(2.4f, FY + 0.03f, 0), FVector(2.4f, FY + 0.03f, 2.6f), FVector(-2.4f, FY + 0.03f, 2.6f), FVector(0, 1, 0), 0, 1, 0, 1);
		Box(Roof, FVector(0, FY, 2.75f), FVector(0, -(HW + 5.6f), 2.55f), 5.4f, 0.14f);
		for (float X : { -2.7f, 2.7f }) Box(Roof, FVector(X, FY, 1.3f), FVector(X, -(HW + 5.6f), 1.3f), 0.08f, 2.6f);
		for (float CX : { -12.f, 12.f })
		{
			const float BY = -(HW + 4.0f);
			Box(Roof, FVector(CX - 4.f, BY, 1.05f), FVector(CX + 4.f, BY, 1.05f), 0.1f, 2.1f);                // back panel
			Box(Glass, FVector(CX - 4.f, BY + 1.0f, 2.15f), FVector(CX + 4.f, BY + 1.0f, 2.05f), 2.1f, 0.06f); // canopy
			for (float S : { -1.f, 1.f }) Box(Glass, FVector(CX + S * 4.f, BY, 1.05f), FVector(CX + S * 4.f, BY + 2.0f, 1.05f), 0.05f, 2.1f);
			Box(Dark, FVector(CX - 3.8f, BY + 0.45f, 0.45f), FVector(CX + 3.8f, BY + 0.45f, 0.45f), 0.5f, 0.45f); // bench
		}
	}

	// ---- build the shell
	Shell = NewObject<UProceduralMeshComponent>(this, TEXT("Shell"));
	Shell->SetupAttachment(RootComponent);
	Shell->RegisterComponent();
	Shell->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Shell->bUseAsyncCooking = true;
	UMaterialInterface* Basic = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	for (int32 S = 0; S < NumSecs; ++S)
	{
		Shell->CreateMeshSection(S, Secs[S].V, Secs[S].T, Secs[S].N, Secs[S].UV, TArray<FColor>(), TArray<FProcMeshTangent>(), false);
		UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Footie/Stadium/%s.%s"), SecMat[S], SecMat[S]), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!M && Basic) { UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Basic, this); D->SetVectorParameterValue(TEXT("Color"), SecFallback[S]); M = D; }
		if (S == LedSec && M) { Led = UMaterialInstanceDynamic::Create(M, this); Led->SetVectorParameterValue(TEXT("ColorA"), HomeC); Led->SetVectorParameterValue(TEXT("ColorB"), FLinearColor(0.9f, 0.9f, 0.9f)); M = Led; }
		Shell->SetMaterial(S, M);
	}
	Shell->SetCastShadow(true);
	Secs.Empty();

	// ---- the two big screens stand on the lower tier in the far corners, under the roof (no seats beneath them)
	TArray<FVector2D> ScreenAt;
	for (int32 C : { 0, 1 })
	{
		const float A = FMath::DegreesToRadians(C == 0 ? 45.f : 135.f), D = 6.5f;
		const FVector2D Q = Centre(C) + FVector2D(FMath::Cos(A), FMath::Sin(A)) * (R0 + D);
		const FVector WP = GetActorTransform().TransformPosition(W(FVector(Q.X, Q.Y, Z0 + FMath::FloorToFloat(D / T1) * R1)));
		ScreenSpots.Add(FTransform(FRotator(0, (GetActorLocation() - WP).GetSafeNormal2D().Rotation().Yaw, 0), WP));
		ScreenAt.Add(Q);
	}

	// ---- seats: every row, aisles every 11 m; the west end is the away section
	UStaticMesh* SeatAsset = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Footie/Stadium/SM_Seat.SM_Seat"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	UMaterialInterface* SeatMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Footie/Stadium/M_Stad_Seat.M_Stad_Seat"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (SeatAsset)
	{
		SeatMesh = NewObject<UInstancedStaticMeshComponent>(this, TEXT("Seats"));
		SeatMesh->SetupAttachment(RootComponent);
		SeatMesh->SetStaticMesh(SeatAsset);
		SeatMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		SeatMesh->SetCastShadow(false);
		SeatMesh->SetNumCustomDataFloats(3);
		SeatMesh->bAffectDynamicIndirectLighting = false; SeatMesh->bAffectDistanceFieldLighting = false; SeatMesh->bReceivesDecals = false;
		SeatMesh->SetVisibleInRayTracing(false);
		if (SeatMat) SeatMesh->SetMaterial(0, SeatMat);
		SeatMesh->RegisterComponent();
	}
	FRandomStream Rand(1878);
	const float Yaw0 = P2W.Rotator().Yaw;
	TArray<FTransform> SeatXf;
	auto Row = [&](int32 Mask, float D, float Z, uint8 Tier, float Row01, int32 RowIdx)
	{
		float S = 0.f;
		for (int32 E = 0; E < NumSt; ++E)
		{
			if (Mask == Up && !Upper[E]) { S += FVector2D::Distance(St(E, D), St(E + 1, D)); continue; }
			const FVector2D A = St(E, D), B = St(E + 1, D);
			const float L = FVector2D::Distance(A, B);
			const uint8 Stand = StandOf(E);
			for (float t = FMath::Fmod(0.55f - FMath::Fmod(S, 0.55f), 0.55f); t < L; t += 0.55f)
			{
				const float Arc = S + t;
				if (FMath::Fmod(Arc, 11.f) < 1.2f) continue; // aisle
				const FVector2D Q = FMath::Lerp(A, B, t / L);
				if (Tier == 0 && Stand == 0 && FMath::Abs(Q.X) < 4.5f && RowIdx < 7) continue; // above the tunnel
				if (Tier == 0 && ScreenAt.ContainsByPredicate([&](const FVector2D& Sc) { return FVector2D::Distance(Sc, Q) < 9.5f; })) continue;
				const FVector2D In = -FMath::Lerp(Nrm(E), Nrm(E + 1), t / L).GetSafeNormal();
				const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(In.Y, In.X));
				const FVector Local(Q.X, Q.Y, Z);
				SeatXf.Add(FTransform(FRotator(0, Yaw, 0), W(Local)));
				const int32 Block = FMath::FloorToInt(Arc / 11.f);
				SeatKind.Add(Tier == 0 ? (Stand == 2 ? 1 : 0) : ((Block + RowIdx / 6) % 2 ? 2 : 3));
				SeatShade.Add(Rand.FRandRange(0.92f, 1.f));
				FFootieSeat Seat;
				Seat.At = GetActorTransform().TransformPosition(W(Local)); Seat.Yaw = Yaw + Yaw0; Seat.Tier = Tier; Seat.Stand = Stand; Seat.Row01 = Row01;
				Seats.Add(Seat);
			}
			S += L;
		}
	};
	for (int32 i = 0; i < NL; ++i) Row(All, i * T1 + 0.42f, Z0 + i * R1, 0, i / float(NL - 1), i);
	for (int32 j = 0; j < NU; ++j) Row(Up, DU + j * T2 + 0.42f, ZU0 + j * R2, 1, j / float(NU - 1), j);
	if (SeatMesh) SeatMesh->AddInstances(SeatXf, false, false);
	PaintSeats();

	UE_LOG(LogTemp, Log, TEXT("Footie: stadium built, %d seats"), Seats.Num());
}

void AFootieStadium::PaintSeats()
{
	if (!SeatMesh) return;
	const FLinearColor Grey(0.62f, 0.63f, 0.65f), Dim = HomeC * 0.55f;
	for (int32 i = 0; i < SeatKind.Num() && i < SeatMesh->GetInstanceCount(); ++i)
	{
		const uint8 K = SeatKind[i];
		const FLinearColor C = (K == 0 ? HomeC : K == 1 ? AwayC : K == 2 ? Grey : Dim) * SeatShade[i];
		const float D[3] = { C.R, C.G, C.B };
		SeatMesh->SetCustomData(i, TArrayView<const float>(D, 3), false);
	}
	SeatMesh->MarkRenderInstancesDirty();
}

void AFootieStadium::SetTeams(const FLinearColor& Home, const FLinearColor& Away)
{
	if (Home.Equals(HomeC) && Away.Equals(AwayC)) return;
	HomeC = Home; AwayC = Away;
	PaintSeats();
	if (Led) Led->SetVectorParameterValue(TEXT("ColorA"), HomeC);
}

void AFootieStadium::Celebrate(const FLinearColor& Color, float Seconds)
{
	FlashC = Color; FlashTime = Seconds;
	if (Led) Led->SetVectorParameterValue(TEXT("FlashColor"), Color);
}

void AFootieStadium::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!Led) return;
	FlashTime = FMath::Max(0.f, FlashTime - Dt);
	Led->SetScalarParameterValue(TEXT("Flash"), FMath::Clamp(FlashTime / 1.5f, 0.f, 1.f));
}
