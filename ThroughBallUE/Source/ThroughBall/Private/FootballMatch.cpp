#include "FootballMatch.h"

#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
constexpr uint32 SKIN[6] = { 0xf1c9a5, 0xd9a27a, 0xb97a4f, 0x8d5a35, 0x5f3b22, 0xe8b896 };
constexpr uint32 HAIR[6] = { 0x1b130d, 0x3a2514, 0x6b4423, 0xc9a15a, 0x0d0d0d, 0x8a3b1d };
struct FCam { float H, Back, HFov; };
constexpr FCam CAMS[3] = { { 25.f, 54.f, 50.f }, { 19.f, 41.f, 44.f }, { 13.f, 28.f, 40.f } };
constexpr float FigureScale = 1.12f;
inline float Deg(float Rad) { return FMath::RadiansToDegrees(Rad); }
} // namespace

AFootballMatch::AFootballMatch()
{
	PrimaryActorTick.bCanEverTick = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("BroadcastCamera"));
	Camera->SetupAttachment(Root);
	Camera->SetUsingAbsoluteLocation(true);
	Camera->SetUsingAbsoluteRotation(true);
	Camera->bConstrainAspectRatio = false;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BasicMat(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	CubeMesh = Cube.Object;
	SphereMesh = Sphere.Object;
	CylinderMesh = Cylinder.Object;
	PlaneMesh = Plane.Object;
	BaseMaterial = BasicMat.Object;
}

// ---------------------------------------------------------------- building blocks
UMaterialInstanceDynamic* AFootballMatch::Mat(uint32 Hex)
{
	if (TObjectPtr<UMaterialInstanceDynamic>* Found = Materials.Find(Hex)) return *Found;
	UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(BaseMaterial, this);
	M->SetVectorParameterValue(TEXT("Color"), HexColor(Hex));
	Materials.Add(Hex, M);
	return M;
}

USceneComponent* AFootballMatch::AddPivot(USceneComponent* Parent, const FVector& Loc)
{
	USceneComponent* C = NewObject<USceneComponent>(this);
	C->SetupAttachment(Parent ? Parent : Root.Get());
	C->SetRelativeLocation(Loc);
	C->RegisterComponent();
	Parts.Add(C);
	return C;
}

UStaticMeshComponent* AFootballMatch::AddPart(USceneComponent* Parent, UStaticMesh* Mesh, uint32 Hex, const FVector& Loc, const FVector& SizeCm,
	const FRotator& Rot, bool bShadow)
{
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetStaticMesh(Mesh);
	C->SetMaterial(0, Mat(Hex));
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetCastShadow(bShadow);
	C->SetupAttachment(Parent ? Parent : Root.Get());
	C->SetRelativeLocationAndRotation(Loc, Rot);
	C->SetRelativeScale3D(SizeCm / 100.0); // basic shapes are 100 cm across
	C->RegisterComponent();
	Parts.Add(C);
	return C;
}

UInstancedStaticMeshComponent* AFootballMatch::AddInstanced(uint32 Hex)
{
	UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(this);
	C->SetStaticMesh(CubeMesh);
	C->SetMaterial(0, Mat(Hex));
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetCastShadow(false);
	C->SetupAttachment(Root);
	C->RegisterComponent();
	Parts.Add(C);
	return C;
}

// Pitch markings are thin white boxes lying on the grass (sim coordinates in metres).
void AFootballMatch::AddLine(float X1, float Y1, float X2, float Y2, float Width)
{
	const FVector A = ToWorld(X1, Y1, 0), B = ToWorld(X2, Y2, 0), Mid = (A + B) / 2;
	const float Len = (float)FVector::Dist(A, B) + Width * 100.f;
	const float Yaw = Deg((float)FMath::Atan2(B.Y - A.Y, B.X - A.X));
	AddPart(nullptr, CubeMesh, 0xeef2ee, FVector(Mid.X, Mid.Y, 1.5f), FVector(Len, Width * 100.f, 1.f), FRotator(0, Yaw, 0), false);
}

void AFootballMatch::AddArc(float CenterX, float CenterY, float Radius, float A0, float A1, int Segments)
{
	for (int i = 0; i < Segments; i++)
	{
		const float a = A0 + (A1 - A0) * i / Segments, b = A0 + (A1 - A0) * (i + 1) / Segments;
		AddLine(CenterX + FMath::Cos(a) * Radius, CenterY + FMath::Sin(a) * Radius, CenterX + FMath::Cos(b) * Radius, CenterY + FMath::Sin(b) * Radius);
	}
}

// ---------------------------------------------------------------- world
void AFootballMatch::BuildLighting()
{
	// Late-afternoon sun with physically based sky; Lumen (enabled in DefaultEngine.ini) does the bounce light.
	UDirectionalLightComponent* Sun = NewObject<UDirectionalLightComponent>(this);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetupAttachment(Root);
	Sun->SetWorldRotation(FRotator(-38.f, 125.f, 0.f));
	Sun->SetIntensity(9.f);
	Sun->SetLightColor(FLinearColor(1.f, .93f, .82f));
	Sun->bAtmosphereSunLight = true;
	Sun->RegisterComponent();
	Parts.Add(Sun);

	USkyAtmosphereComponent* Atmosphere = NewObject<USkyAtmosphereComponent>(this);
	Atmosphere->SetupAttachment(Root);
	Atmosphere->RegisterComponent();
	Parts.Add(Atmosphere);

	USkyLightComponent* SkyLight = NewObject<USkyLightComponent>(this);
	SkyLight->SetMobility(EComponentMobility::Movable);
	SkyLight->bRealTimeCapture = true;
	SkyLight->SourceType = ESkyLightSourceType::SLS_CapturedScene;
	SkyLight->SetupAttachment(Root);
	SkyLight->RegisterComponent();
	Parts.Add(SkyLight);

	UExponentialHeightFogComponent* Fog = NewObject<UExponentialHeightFogComponent>(this);
	Fog->SetupAttachment(Root);
	Fog->SetFogDensity(.004f);
	Fog->RegisterComponent();
	Parts.Add(Fog);
}

void AFootballMatch::BuildPitch()
{
	using namespace TB;
	AddPart(nullptr, PlaneMesh, 0x1d2a1c, FVector(0, 0, -2), FVector(60000, 40000, 1), FRotator::ZeroRotator, false); // surroundings
	AddPart(nullptr, PlaneMesh, 0x2f6b2c, FVector(0, 0, 0), FVector(12500, 8800, 1), FRotator::ZeroRotator, false);   // apron
	for (int i = 0; i < 15; i++) // mowing stripes
		AddPart(nullptr, PlaneMesh, i % 2 ? 0x3b8a37 : 0x347c31, ToWorld((i + .5f) * 7.f, CY, .005f), FVector(700, PH * 100, 1), FRotator::ZeroRotator, false);

	AddLine(0, 0, PW, 0); AddLine(0, PH, PW, PH); AddLine(0, 0, 0, PH); AddLine(PW, 0, PW, PH);
	AddLine(PW / 2, 0, PW / 2, PH);
	AddArc(PW / 2, CY, 9.15f, 0, 2 * PI, 48);
	AddPart(nullptr, CylinderMesh, 0xeef2ee, ToWorld(PW / 2, CY, .015f), FVector(30, 30, 1), FRotator::ZeroRotator, false);
	for (int s = 0; s < 2; s++)
	{
		const float gx = s ? PW : 0, d = s ? -1.f : 1.f;
		const float bx = gx + d * 16.5f, sx = gx + d * 5.5f, px = gx + d * 11.f;
		AddLine(gx, CY - 20.16f, bx, CY - 20.16f); AddLine(gx, CY + 20.16f, bx, CY + 20.16f); AddLine(bx, CY - 20.16f, bx, CY + 20.16f);
		AddLine(gx, CY - 9.16f, sx, CY - 9.16f); AddLine(gx, CY + 9.16f, sx, CY + 9.16f); AddLine(sx, CY - 9.16f, sx, CY + 9.16f);
		AddPart(nullptr, CylinderMesh, 0xeef2ee, ToWorld(px, CY, .015f), FVector(24, 24, 1), FRotator::ZeroRotator, false);
		const float Half = FMath::Acos(5.5f / 9.15f), Facing = s ? PI : 0.f; // the "D" outside the box
		AddArc(px, CY, 9.15f, Facing - Half, Facing + Half, 14);
		BuildGoal(gx, s ? 1 : -1);
	}
	for (int c = 0; c < 4; c++) // corner flags
	{
		const float x = c % 2 ? PW : 0, y = c / 2 ? PH : 0;
		AddPart(nullptr, CylinderMesh, 0xe8e8e8, ToWorld(x, y, .75f), FVector(4, 4, 150));
		AddPart(nullptr, CubeMesh, 0xf4c542, ToWorld(x + (c % 2 ? -.2f : .2f), y, 1.35f), FVector(36, 2, 26));
	}
}

void AFootballMatch::BuildGoal(float GoalLineX, int OutDir)
{
	using namespace TB;
	const uint32 White = 0xf4f4f4, Net = 0xd8dde3;
	const float Depth = 2.f, BackH = 1.9f;
	for (int s = -1; s <= 1; s += 2)
	{
		const float y = CY + s * GW / 2;
		AddPart(nullptr, CylinderMesh, White, ToWorld(GoalLineX, y, GH / 2), FVector(12, 12, GH * 100));
		AddPart(nullptr, CylinderMesh, Net, ToWorld(GoalLineX + OutDir * Depth, y, BackH / 2), FVector(5, 5, BackH * 100), FRotator::ZeroRotator, false);
	}
	AddPart(nullptr, CylinderMesh, White, ToWorld(GoalLineX, CY, GH), FVector(12, 12, (GW + .12f) * 100), FRotator(0, 0, 90));
	// net: back, roof and sides as a grid of thin strings
	for (int i = 0; i <= 12; i++)
	{
		const float y = CY - GW / 2 + GW * i / 12;
		const FVector Top = ToWorld(GoalLineX, y, GH), Back = ToWorld(GoalLineX + OutDir * Depth, y, BackH);
		AddPart(nullptr, CubeMesh, Net, ToWorld(GoalLineX + OutDir * Depth, y, BackH / 2), FVector(2, 2, BackH * 100), FRotator::ZeroRotator, false);
		const FVector Mid = (Top + Back) / 2, Dir = Back - Top;
		AddPart(nullptr, CubeMesh, Net, Mid, FVector(Dir.Size(), 2, 2), Dir.Rotation(), false);
	}
	for (int j = 1; j <= 4; j++)
	{
		const float z = BackH * j / 4;
		AddPart(nullptr, CubeMesh, Net, ToWorld(GoalLineX + OutDir * Depth, CY, z), FVector(2, GW * 100, 2), FRotator::ZeroRotator, false);
		for (int s = -1; s <= 1; s += 2)
			AddPart(nullptr, CubeMesh, Net, ToWorld(GoalLineX + OutDir * Depth / 2, CY + s * GW / 2, z * .95f), FVector(Depth * 100, 2, 2), FRotator::ZeroRotator, false);
	}
}

void AFootballMatch::BuildStadium()
{
	using namespace TB;
	// Stands on three sides; the near side stays open for the broadcast camera.
	const uint32 Concrete = 0x3a3f48, Board = 0x10233f, Board2 = 0x0f4a52;
	const float Tilt = 28.f;
	const float Run = 30.f, Rise = Run * FMath::Tan(FMath::DegreesToRadians(Tilt));
	// far stand: rises away from the pitch (towards -y)
	AddPart(nullptr, CubeMesh, Concrete, ToWorld(PW / 2, -6.f - Run / 2, Rise / 2), FVector(150 * 100, Run / FMath::Cos(FMath::DegreesToRadians(Tilt)) * 100, 60),
		FRotator(0, 0, -Tilt), false);
	AddPart(nullptr, CubeMesh, 0x23272e, ToWorld(PW / 2, -6.f - Run - 1, Rise / 2 + 2), FVector(150 * 100, 200, (Rise + 6) * 100), FRotator::ZeroRotator, false);
	AddPart(nullptr, CubeMesh, 0x23272e, ToWorld(PW / 2, -6.f - Run / 2, Rise + 7), FVector(150 * 100, (Run + 4) * 100, 50), FRotator(0, 0, -6), false); // roof
	// end stands
	for (int s = 0; s < 2; s++)
	{
		const float d = s ? 1.f : -1.f, x = s ? PW + 8.f + Run / 2 : -8.f - Run / 2;
		AddPart(nullptr, CubeMesh, Concrete, ToWorld(x, CY - 6, Rise / 2), FVector(Run / FMath::Cos(FMath::DegreesToRadians(Tilt)) * 100, 84 * 100, 60),
			FRotator(-d * Tilt, 0, 0), false);
	}
	// crowd: rows of coloured blocks on the stands, a few instanced meshes of different colours
	const uint32 Shirts[8] = { 0x1f4fc7, 0xc8322b, 0xe6e6e6, 0x2a2a2a, 0x1f4fc7, 0xc8322b, 0xd9b44a, 0x4a6b8a };
	UInstancedStaticMeshComponent* Crowd[8];
	for (int i = 0; i < 8; i++) Crowd[i] = AddInstanced(Shirts[i]);
	FRandomStream R(7);
	const float Step = Run / 14;
	for (int row = 0; row < 14; row++)
	{
		const float rr = (row + .5f) * Step, z = rr * FMath::Tan(FMath::DegreesToRadians(Tilt)) + .75f;
		for (float x = -20; x < PW + 20; x += .8f) // far stand
			if (R.FRand() < .9f)
			{
				const int c = R.RandHelper(8);
				Crowd[c]->AddInstance(FTransform(FRotator::ZeroRotator, ToWorld(x + R.FRandRange(-.15f, .15f), -6.f - rr, z), FVector(.5, .4, .9 + R.FRand() * .2)));
			}
		for (int s = 0; s < 2; s++) // end stands
			for (float y = CY - 46; y < CY + 34; y += .8f)
				if (R.FRand() < .85f)
				{
					const int c = R.RandHelper(8);
					const float x = s ? PW + 8.f + rr : -8.f - rr;
					Crowd[c]->AddInstance(FTransform(FRotator::ZeroRotator, ToWorld(x, y, z), FVector(.4, .5, .9 + R.FRand() * .2)));
				}
	}
	// advertising boards
	for (float x = 0; x < PW; x += 10.5f)
		AddPart(nullptr, CubeMesh, (int)(x / 10.5f) % 2 ? Board : Board2, ToWorld(x + 5.25f, -3.5f, .5f), FVector(1040, 10, 100), FRotator::ZeroRotator, false);
	for (int s = 0; s < 2; s++)
		for (float y = 2; y < PH - 2; y += 10.f)
			if (FMath::Abs(y + 5 - CY) > 8)
				AddPart(nullptr, CubeMesh, (int)(y / 10.f) % 2 ? Board2 : Board, ToWorld(s ? PW + 4.5f : -4.5f, y + 5, .5f), FVector(10, 990, 100), FRotator::ZeroRotator, false);
	// floodlight towers
	for (int c = 0; c < 4; c++)
	{
		const float x = c % 2 ? PW + 30.f : -30.f, y = c / 2 ? PH + 14.f : -34.f;
		AddPart(nullptr, CylinderMesh, 0x50555e, ToWorld(x, y, 22.f), FVector(80, 80, 4400), FRotator::ZeroRotator, false);
		AddPart(nullptr, CubeMesh, 0xfff6d8, ToWorld(x, y, 45.f), FVector(900, 120, 500), FRotator(-20, Deg(FMath::Atan2(CY - y, PW / 2 - x)) + 90.f, 0), false);
	}
	// dugouts on the near side
	for (int s = -1; s <= 1; s += 2)
		AddPart(nullptr, CubeMesh, 0x2b3a52, ToWorld(PW / 2 + s * 12.f, PH + 4.5f, .9f), FVector(800, 200, 180), FRotator::ZeroRotator, false);
}

void AFootballMatch::BuildPlayers()
{
	FRandomStream R(11);
	for (int i = 0; i < 22; i++)
	{
		const TB::Player& P = Sim->players[i];
		const TB::TeamInfo& T = Sim->teams[P.team];
		const bool GK = P.idx == 0;
		const uint32 Shirt = GK ? T.gk : T.shirt, Shorts = GK ? 0x1c1c1c : T.shorts, Socks = Shirt;
		const uint32 Skin = SKIN[R.RandHelper(6)], Hair = HAIR[R.RandHelper(6)];
		FTBFigure& F = Figures[i];
		F.Root = AddPivot(nullptr, FVector::ZeroVector);
		F.Root->SetRelativeScale3D(FVector(FigureScale));
		F.Pose = AddPivot(F.Root, FVector::ZeroVector);
		F.Pelvis = AddPivot(F.Pose, FVector(0, 0, 95));
		F.Chest = AddPivot(F.Pelvis, FVector(0, 0, 5));
		AddPart(F.Chest, CubeMesh, Shirt, FVector(0, 0, 30), FVector(22, 38, 52));
		AddPart(F.Pelvis, CubeMesh, Shorts, FVector(0, 0, -2), FVector(24, 36, 22));
		AddPart(F.Chest, CylinderMesh, Skin, FVector(0, 0, 61), FVector(10, 10, 10));
		AddPart(F.Chest, SphereMesh, Skin, FVector(0, 0, 76), FVector(21, 19, 24));
		AddPart(F.Chest, SphereMesh, Hair, FVector(-1, 0, 80), FVector(21, 19, 18));
		UTextRenderComponent* Num = NewObject<UTextRenderComponent>(this);
		Num->SetupAttachment(F.Chest);
		Num->SetRelativeLocationAndRotation(FVector(-11.5f, 0, 34), FRotator(0, 180, 0));
		Num->SetText(FText::AsNumber(P.num));
		Num->SetTextRenderColor(GK ? FColor(17, 17, 17) : FColor::White);
		Num->SetHorizontalAlignment(EHTA_Center);
		Num->SetVerticalAlignment(EVRTA_TextCenter);
		Num->SetWorldSize(24.f);
		Num->RegisterComponent();
		Parts.Add(Num);
		for (int s = 0; s < 2; s++)
		{
			const float Side = s ? 1.f : -1.f;
			F.Hip[s] = AddPivot(F.Pelvis, FVector(0, Side * 9.5f, -4));
			AddPart(F.Hip[s], CylinderMesh, Skin, FVector(0, 0, -20), FVector(13, 13, 42));
			AddPart(F.Hip[s], CubeMesh, Shorts, FVector(0, 0, -6), FVector(15, 15, 16));
			F.Knee[s] = AddPivot(F.Hip[s], FVector(0, 0, -42));
			AddPart(F.Knee[s], CylinderMesh, Socks, FVector(0, 0, -20), FVector(11, 11, 42));
			AddPart(F.Knee[s], CubeMesh, 0x141414, FVector(6, 0, -45), FVector(26, 10, 8));
			F.Shoulder[s] = AddPivot(F.Chest, FVector(0, Side * 23, 55));
			AddPart(F.Shoulder[s], CylinderMesh, Shirt, FVector(0, 0, -14), FVector(10, 10, 28));
			F.Elbow[s] = AddPivot(F.Shoulder[s], FVector(0, 0, -29));
			AddPart(F.Elbow[s], CylinderMesh, GK ? Shirt : Skin, FVector(0, 0, -12), FVector(8, 8, 25));
			if (GK) AddPart(F.Elbow[s], SphereMesh, 0xf2f2f2, FVector(0, 0, -26), FVector(10, 8, 12));
		}
	}
	BallMesh = AddPart(nullptr, SphereMesh, 0xf7f7f2, FVector::ZeroVector, FVector(30, 30, 30));
	// a few dark panels so the ball's spin is visible
	for (int k = 0; k < 6; k++)
	{
		const FVector Dir = FRotator(k < 2 ? (k ? 90.f : -90.f) : 0.f, (k % 4) * 90.f, 0).Vector();
		AddPart(BallMesh, SphereMesh, 0x15181d, Dir * 42.f, FVector(32, 32, 32), FRotator::ZeroRotator, false);
	}
	Cursor = AddPart(nullptr, CylinderMesh, 0xf4c542, FVector::ZeroVector, FVector(130, 130, 2), FRotator::ZeroRotator, false);
	TargetRing = AddPart(nullptr, CylinderMesh, 0xeef2f8, FVector::ZeroVector, FVector(90, 90, 2), FRotator::ZeroRotator, false);
}

// ---------------------------------------------------------------- lifecycle
void AFootballMatch::BeginPlay()
{
	Super::BeginPlay();
	Sim = MakeUnique<TB::Sim>();
	Sim->SetSeed((unsigned)FPlatformTime::Cycles());
	Sim->ResetMatch(true, 1, 360);
	BuildLighting();
	BuildPitch();
	BuildStadium();
	BuildPlayers();
	if (CrowdLoop) CrowdAudio = UGameplayStatics::SpawnSound2D(this, CrowdLoop, .3f);
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController()) PC->SetViewTarget(this);
}

void AFootballMatch::FeedInput(const TB::Input& Held, const TB::Input& Taps)
{
	HeldInput = Held;
	// taps stay latched until a sim step has seen them, so a press shorter than a frame still counts
	TapInput.pass |= Taps.pass; TapInput.shoot |= Taps.shoot; TapInput.thru |= Taps.thru; TapInput.lob |= Taps.lob;
	TapInput.sw |= Taps.sw; TapInput.shield |= Taps.shield; TapInput.sprint |= Taps.sprint;
}

void AFootballMatch::StartMatch()
{
	Sim->ResetMatch(false, Difficulty, GetLengthMinutes() * 60.f);
	Sim->StartIntro();
	bMenu = false; bPaused = false;
}

void AFootballMatch::ContinueAfterBreak()
{
	if (Sim->state == TB::State::HalfTime) Sim->StartSecondHalf();
	else if (Sim->state == TB::State::FullTime) { Sim->ResetMatch(true, 1, 360); bMenu = true; }
}

void AFootballMatch::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Sim.IsValid()) return;
	const float Dt = FMath::Min(DeltaSeconds, .1f);
	if (!bPaused)
	{
		Accumulator += Dt;
		while (Accumulator >= TB::STEP)
		{
			TB::Input In = HeldInput;
			if (bMenu) In = TB::Input(); // the demo match plays itself
			In.pass |= TapInput.pass; In.shoot |= TapInput.shoot; In.thru |= TapInput.thru; In.lob |= TapInput.lob;
			In.sw |= TapInput.sw; In.shield |= TapInput.shield; In.sprint |= TapInput.sprint;
			TapInput = TB::Input();
			Sim->Step(In, TB::STEP);
			Accumulator -= TB::STEP;
		}
		PlayEvents();
	}

	TB::View V;
	Sim->GetView(V);
	for (int i = 0; i < 22; i++) AnimateFigure(Figures[i], V.p[i], Sim->simTime);
	BallMesh->SetRelativeLocationAndRotation(ToWorld(V.bx, V.by, V.bz + .15f), FRotator(-Deg(V.spin), Deg(V.bdir), 0));

	const TB::Player* C = Sim->ctrl;
	const bool ShowCursor = C && !Sim->autoplay && Sim->state == TB::State::Play;
	Cursor->SetVisibility(ShowCursor);
	if (ShowCursor)
	{
		Cursor->SetRelativeLocation(ToWorld(C->x, C->y, .02f));
		Cursor->SetMaterial(0, Mat(C->mode == TB::DefMode::Press ? 0xff6b4a : C->mode == TB::DefMode::Contain ? 0x7fd3ff : 0xf4c542));
	}
	const TB::Player* PT = Sim->passTarget;
	const bool ShowTarget = PT && !Sim->ball.owner && Sim->state == TB::State::Play && PT->team == 0 && !Sim->autoplay && PT != C;
	TargetRing->SetVisibility(ShowTarget);
	if (ShowTarget) TargetRing->SetRelativeLocation(ToWorld(PT->x, PT->y, .02f));

	UpdateCamera(V, Dt);
	if (CrowdAudio) CrowdAudio->SetVolumeMultiplier(FMath::Clamp(Sim->crowd * 3.f, 0.f, 1.5f));
}

void AFootballMatch::PlayEvents()
{
	for (const TB::Event& E : Sim->TakeEvents())
	{
		switch (E.type)
		{
		case TB::Event::Type::Kick:
			OnKick.Broadcast(E.value);
			if (KickSound) UGameplayStatics::PlaySound2D(this, KickSound, FMath::Clamp(E.value / 28.f, .12f, 1.f));
			break;
		case TB::Event::Type::Whistle:
			OnWhistle.Broadcast(E.value);
			if (WhistleSound) UGameplayStatics::PlaySound2D(this, WhistleSound);
			break;
		case TB::Event::Type::Roar:
			OnRoar.Broadcast(E.value);
			if (RoarSound) UGameplayStatics::PlaySound2D(this, RoarSound, E.value);
			break;
		default: break;
		}
	}
}

// ---------------------------------------------------------------- animation
// Procedural run cycle, kick, slide, dive, header jump and celebration, all driven by the sim's
// per-player phase and timers. Angles mirror the browser version; pitch swings a limb forwards.
void AFootballMatch::AnimateFigure(FTBFigure& F, const TB::View::P& V, float T)
{
	F.Root->SetRelativeLocationAndRotation(ToWorld(V.x, V.y, 0), FRotator(0, Deg(V.face), 0));
	const float Amp = FMath::Min(1.f, V.spd / 7.5f), Run = V.spd > .35f ? 1.f : 0.f, Ph = V.phase;
	const float Swing = FMath::Sin(Ph) * (.18f + .7f * Amp) * Run;
	float Lean = -.06f - .22f * Amp, Bob = FMath::Abs(FMath::Sin(Ph)) * .06f * Amp * Run, Py = 0, Roll = 0;
	float HipA[2] = { Swing, -Swing };
	float KneeA[2] = { -FMath::Max(0.f, FMath::Sin(Ph + 1.3f)) * 1.3f * Amp * Run - .05f, -FMath::Max(0.f, FMath::Sin(Ph + 1.3f + PI)) * 1.3f * Amp * Run - .05f };
	float ShA[2] = { -Swing * .8f, Swing * .8f }, ElA[2] = { .5f + .5f * Amp, .5f + .5f * Amp }, ShX[2] = { 0, 0 };
	if (Run == 0) { Lean = -.04f + FMath::Sin(T * 2 + V.x) * .02f; ShA[0] = .05f; ShA[1] = -.05f; ElA[0] = ElA[1] = .25f; }
	if (V.kickAnim > 0)
	{
		const float k = 1 - V.kickAnim / .32f;
		HipA[1] = k < .35f ? -.9f * k / .35f : -.9f + (k - .35f) / .65f * 2.3f;
		KneeA[1] = k < .35f ? -1.4f * k / .35f : -1.4f + (k - .35f) / .65f * 1.4f;
		ShA[0] = .6f; ShA[1] = -.4f; Lean = -.15f;
	}
	if (V.slideT > 0) { Lean = 1.15f; Py = -.62f; HipA[0] = 1.45f; HipA[1] = 1.2f; KneeA[0] = -.1f; KneeA[1] = -.6f; ShA[0] = -.6f; ShA[1] = .4f; ElA[0] = ElA[1] = .2f; }
	if (V.diveDir != 0)
	{
		Roll = -V.diveDir * 1.3f; Py = .35f; ShA[0] = ShA[1] = 2.9f; ElA[0] = ElA[1] = 0; ShX[0] = ShX[1] = -V.diveDir * .3f; HipA[0] = .2f; HipA[1] = -.2f;
	}
	if (V.jump > 0) { Py = FMath::Sin((1 - V.jump / .5f) * PI) * .55f; ShA[0] = ShA[1] = 1.2f; }
	if (V.celebrate) { ShA[0] = 2.7f + FMath::Sin(T * 9) * .2f; ShA[1] = 2.7f - FMath::Sin(T * 9) * .2f; ShX[0] = -.4f; ShX[1] = .4f; ElA[0] = ElA[1] = .3f; }

	F.Pose->SetRelativeLocationAndRotation(FVector(0, 0, (Py + Bob) * 100.f), FRotator(0, 0, Deg(Roll)));
	F.Pelvis->SetRelativeRotation(FRotator(Deg(Lean), 0, 0));
	F.Chest->SetRelativeRotation(FRotator(0, Deg(FMath::Sin(Ph) * .12f * Amp * Run), 0));
	for (int i = 0; i < 2; i++)
	{
		const float Out = i ? .12f : -.12f; // arms hang slightly away from the body
		F.Hip[i]->SetRelativeRotation(FRotator(Deg(HipA[i]), 0, 0));
		F.Knee[i]->SetRelativeRotation(FRotator(Deg(KneeA[i]), 0, 0));
		F.Shoulder[i]->SetRelativeRotation(FRotator(Deg(ShA[i]), 0, Deg(ShX[i] + Out)));
		F.Elbow[i]->SetRelativeRotation(FRotator(Deg(ElA[i]), 0, 0));
	}
}

// ---------------------------------------------------------------- camera
void AFootballMatch::UpdateCamera(const TB::View& V, float Dt)
{
	const FCam& Cam = CAMS[CameraIndex];
	float Fov = Cam.HFov;
	if (Sim->state == TB::State::Intro)
	{
		// sweeping pan in from the corner while the teams line up
		const float k = FMath::Min(1.f, Sim->stateT / 4.2f), e = k * k * (3 - 2 * k);
		CamPos = FVector(-70 + e * 70, 70 + e * 18, 40 - e * 14) * 100.f;
		CamLook = FVector(-30 + e * 30, -6, 0) * 100.f;
		Fov = 66.f;
	}
	else if (Sim->state == TB::State::Replay)
	{
		// low, tight angle that tracks the ball
		const float Side = V.bx < TB::PW / 2 ? 1.f : -1.f;
		const FVector B = ToWorld(V.bx, V.by, 0);
		CamPos = FMath::Lerp(CamPos, B + FVector(Side * 900.f, 1200.f, 320.f), FMath::Min(1.f, Dt * 2.5f));
		CamLook = FMath::Lerp(CamLook, B + FVector(0, 0, 80.f), FMath::Min(1.f, Dt * 4.f));
		Fov = 63.f;
	}
	else
	{
		// broadcast gantry: follows the play along the touchline, leading the ball a little
		const TB::Ball& Bl = Sim->ball;
		float Tx = V.bx + (Bl.owner ? FMath::Cos(Bl.owner->face) * 4.f : Bl.vx * .3f), Ty = V.by;
		if (Sim->ctrl && !Sim->autoplay) { Tx = Tx * .85f + Sim->ctrl->x * .15f; Ty = Ty * .85f + Sim->ctrl->y * .15f; }
		Tx = FMath::Clamp(Tx, 14.f, TB::PW - 14.f);
		const FVector Look((Tx - TB::PW / 2) * 100.f, ((Ty - TB::CY) * .55f - 2.f) * 100.f, 0.f);
		CamLook = FMath::Lerp(CamLook, Look, FMath::Min(1.f, Dt * 2.6f));
		const FVector Pos(CamLook.X * .72f, (TB::CY + Cam.Back) * 100.f + CamLook.Y * .35f, Cam.H * 100.f);
		CamPos = FMath::Lerp(CamPos, Pos, FMath::Min(1.f, Dt * 2.2f));
	}
	const float Sh = Sim->shake * Sim->shake * 35.f;
	const FVector Shake(FMath::Sin(Sim->simTime * 41.f) * Sh, 0, FMath::Cos(Sim->simTime * 37.f) * Sh);
	Camera->SetWorldLocationAndRotation(CamPos + Shake, (CamLook - CamPos).Rotation());
	Camera->SetFieldOfView(Fov);
}
