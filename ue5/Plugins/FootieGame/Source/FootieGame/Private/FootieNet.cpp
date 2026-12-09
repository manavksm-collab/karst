#include "FootieNet.h"
#include "ProceduralMeshComponent.h"

void FFootieNet::AddPanel(const FVector& A, const FVector& B, const FVector& C, const FVector& D, const FVector& Out, float Spacing)
{
	FPanel P; P.First = Rest.Num(); P.Out = Out.GetSafeNormal();
	const float LU = FMath::Max(FVector::Dist(A, B), FVector::Dist(D, C)), LV = FMath::Max(FVector::Dist(A, D), FVector::Dist(B, C));
	P.NU = FMath::Max(3, FMath::CeilToInt(LU / Spacing) + 1); P.NV = FMath::Max(3, FMath::CeilToInt(LV / Spacing) + 1);
	P.HU = LU / (P.NU - 1); P.HV = LV / (P.NV - 1);
	for (int32 v = 0; v < P.NV; ++v)
		for (int32 u = 0; u < P.NU; ++u)
		{
			const float FU = (float)u / (P.NU - 1), FV = (float)v / (P.NV - 1);
			const FVector X = FMath::Lerp(FMath::Lerp(A, B, FU), FMath::Lerp(D, C, FU), FV);
			Rest.Add(X); Nrm.Add(P.Out); UV.Add(FVector2D(X.Y + X.X, X.Z));
		}
	for (int32 v = 0; v + 1 < P.NV; ++v)
		for (int32 u = 0; u + 1 < P.NU; ++u)
		{
			const int32 I = P.First + v * P.NU + u;
			Tri.Append({ I, I + 1, I + P.NU + 1, I, I + P.NU + 1, I + P.NU });
		}
	Panels.Add(P);
}

void FFootieNet::Build(UProceduralMeshComponent* InMesh)
{
	Mesh = InMesh;
	Bounds = FBox(Rest).ExpandBy(0.7f);
	Disp.Init(0.f, Rest.Num()); Vel.Init(0.f, Rest.Num()); Pos.SetNum(Rest.Num());
	for (int32 i = 0; i < Rest.Num(); ++i) Pos[i] = Rest[i] * 100.f;
	if (InMesh) InMesh->CreateMeshSection(0, Pos, Tri, Nrm, UV, TArray<FColor>(), TArray<FProcMeshTangent>(), false);
}

void FFootieNet::Push(const FVector& Ball, float BallR)
{
	for (const FPanel& P : Panels)
		for (int32 v = 1; v + 1 < P.NV; ++v)
			for (int32 u = 1; u + 1 < P.NU; ++u)
			{
				const int32 I = P.First + v * P.NU + u;
				const FVector Rel = Ball - Rest[I];
				const float N = FVector::DotProduct(Rel, P.Out);
				// only a ball at the mesh from the inside, never one behind the goal
				if (N < -BallR || N > 0.6f) continue;
				const float Lat = (Rel - P.Out * N).Size();
				if (Lat > 1.2f) continue;
				// the mesh wraps the ball: flat under it, then a cone back to the rest of the net
				const float Want = (N + BallR) - FMath::Max(0.f, Lat - BallR * 0.8f) * 0.85f;
				if (Want > Disp[I]) { Vel[I] = FMath::Max(Vel[I], (Want - Disp[I]) * 30.f); Disp[I] = Want; bMoving = true; }
			}
}

void FFootieNet::Simulate(float H)
{
	// d'' = c^2 lap(d) - k d - b d'; edges stay tied
	const float C2 = 30.f, K = 55.f, B = 4.5f;
	for (const FPanel& P : Panels)
	{
		const float IU = 1.f / (P.HU * P.HU), IV = 1.f / (P.HV * P.HV);
		for (int32 v = 1; v + 1 < P.NV; ++v)
			for (int32 u = 1; u + 1 < P.NU; ++u)
			{
				const int32 I = P.First + v * P.NU + u;
				const float Lap = (Disp[I - 1] + Disp[I + 1] - 2 * Disp[I]) * IU + (Disp[I - P.NU] + Disp[I + P.NU] - 2 * Disp[I]) * IV;
				Vel[I] += (C2 * Lap - K * Disp[I] - B * Vel[I]) * H;
			}
	}
	float E = 0.f;
	for (int32 i = 0; i < Disp.Num(); ++i) { Disp[i] = FMath::Clamp(Disp[i] + Vel[i] * H, -0.25f, 0.6f); E = FMath::Max(E, FMath::Abs(Disp[i]) + FMath::Abs(Vel[i]) * 0.05f); }
	if (E < 0.002f) { bMoving = false; for (int32 i = 0; i < Disp.Num(); ++i) { Disp[i] = 0.f; Vel[i] = 0.f; } }
}

void FFootieNet::Upload()
{
	UProceduralMeshComponent* M = Mesh.Get(); if (!M) return;
	for (int32 i = 0; i < Rest.Num(); ++i) Pos[i] = (Rest[i] + Nrm[i] * Disp[i]) * 100.f;
	M->UpdateMeshSection(0, Pos, Nrm, UV, TArray<FColor>(), TArray<FProcMeshTangent>());
}

void FFootieNet::Tick(float Dt, const FVector& Ball, float BallR)
{
	const bool bWas = bMoving;
	const bool bNear = Bounds.IsInside(Ball);
	if (bNear) Push(Ball, BallR);
	if (!bMoving) { Accum = 0.f; return; }
	// stable steps for the stiffest panel spacing
	const float H = 1.f / 240.f;
	Accum = FMath::Min(Accum + Dt, 0.05f);
	while (Accum >= H) { Simulate(H); if (bNear) Push(Ball, BallR); Accum -= H; }
	if (bMoving || bWas) Upload();
}
