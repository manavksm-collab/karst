#include "FootiePlayer.h"
#include "FootieMatch.h"
#include "FootieBall.h"
#include "AIController.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Misc/Paths.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimSequenceBase.h"
#include "Engine/SkinnedAsset.h"
#include "ReferenceSkeleton.h"
#include "Engine/Texture.h"
#include "GroomComponent.h"
#include "GroomAsset.h"

namespace
{
	// body height relative to the reference build (head bone at 169.75 cm in the bind pose); kit regions scale with it
	float BodyScale(const USkinnedMeshComponent* C)
	{
		const USkinnedAsset* A = C ? C->GetSkinnedAsset() : nullptr;
		if (!A) return 1.f;
		const FReferenceSkeleton& R = A->GetRefSkeleton();
		int32 I = R.FindBoneIndex(TEXT("head"));
		if (I == INDEX_NONE) return 1.f;
		FTransform T = FTransform::Identity;
		for (; I != INDEX_NONE; I = R.GetParentIndex(I)) T = T * R.GetRefBonePose()[I];
		return FMath::Clamp(static_cast<float>(T.GetLocation().Z) / 169.75f, 0.85f, 1.15f);
	}

	// The candidate that stands out best against every one of the background colours (by perceived lightness).
	FLinearColor Contrasting(std::initializer_list<FLinearColor> Background, std::initializer_list<FLinearColor> Candidates)
	{
		FLinearColor Best = FLinearColor::White; float BestScore = -1.f;
		for (const FLinearColor& C : Candidates)
		{
			float Score = 1.f;
			for (const FLinearColor& B : Background) Score = FMath::Min(Score, FMath::Abs(FMath::Sqrt(C.GetLuminance()) - FMath::Sqrt(B.GetLuminance())));
			if (Score > BestScore + 0.02f) { BestScore = Score; Best = C; }
		}
		return Best;
	}
}

AFootiePlayer::AFootiePlayer()
{
	PrimaryActorTick.bCanEverTick = true;
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	AIControllerClass = AAIController::StaticClass();
	GetCapsuleComponent()->InitCapsuleSize(34.f, 90.f);
	bUseControllerRotationYaw = false;
	UCharacterMovementComponent* M = GetCharacterMovement();
	M->bOrientRotationToMovement = true;
	M->RotationRate = FRotator(0, 720, 0);
	M->MaxAcceleration = 1300.f;
	M->BrakingDecelerationWalking = 1400.f;
	M->GroundFriction = 6.f;
	M->bRunPhysicsWithNoController = true;
	M->bUseRVOAvoidance = true;
	M->AvoidanceConsiderationRadius = 120.f;
	GetMesh()->SetRelativeLocation(FVector(0, 0, -90.f));
	GetMesh()->SetRelativeRotation(FRotator(0, -90.f, 0)); // UE5 mannequin faces +Y
	TeamRing = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TeamRing"));
	TeamRing->SetupAttachment(RootComponent);
	TeamRing->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	TeamRing->SetCastShadow(false);
	TeamRing->SetRelativeLocation(FVector(0, 0, -88.f));
	TeamRing->SetRelativeScale3D(FVector(0.75f, 0.75f, 0.01f));
	if (UStaticMesh* Cyl = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"))) TeamRing->SetStaticMesh(Cyl);
}

void AFootiePlayer::BeginPlay() { Super::BeginPlay(); }

void AFootiePlayer::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Appearance) { Appearance->Destroy(); Appearance = nullptr; }
	Super::EndPlay(Reason);
}

void AFootiePlayer::ApplyAppearance(UClass* AppearanceClass, const FFootieKit& Kit)
{
	if (Boots) { Boots->DestroyComponent(); Boots = nullptr; }
	if (!AppearanceClass || !GetWorld()) return;
	if (Appearance) { Appearance->Destroy(); Appearance = nullptr; }
	FActorSpawnParameters SP; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn; SP.Owner = this;
	Appearance = GetWorld()->SpawnActor<AActor>(AppearanceClass, PoseDriver()->GetComponentTransform(), SP);
	if (!Appearance) return;
	Appearance->SetActorEnableCollision(false);
	Appearance->AttachToComponent(PoseDriver(), FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	// the mannequin keeps animating (kicks, dives, locomotion) but is not drawn; the character follows its pose
	USkeletalMeshComponent* Driver = PoseDriver();
	Driver->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	// invisible, not just undrawn: no scene proxy work or bone uploads for it, while its pose still updates every frame
	Driver->SetCastShadow(false); Driver->SetVisibility(false, false);
	Driver->KinematicBonesUpdateType = EKinematicBonesUpdateToPhysics::SkipAllBones; Driver->bUpdateOverlapsOnAnimationFinalize = false;
	// not cached in a static: the asset can be re-created in the editor between Play sessions
	UMaterialInterface* Overlay = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Footie/Stadium/M_KitOverlay.M_KitOverlay"));
	auto SetKitColour = [](UMaterialInstanceDynamic* MID, const FLinearColor& C)
	{
		for (const TCHAR* Param : { TEXT("C_color"), TEXT("diffuse_color_1"), TEXT("diffuse_color_2"), TEXT("B_diffuse_color_1"), TEXT("BaseColor"), TEXT("Tint"), TEXT("Color") })
			MID->SetVectorParameterValue(Param, C);
	};
	// match-shirt fabric: a fine pinhole mesh with a soft sheen instead of the cotton tee's knit and fuzz
	UTexture* JerseyMesh = LoadObject<UTexture>(nullptr, TEXT("/Game/Footie/Kits/T_JerseyMesh_N.T_JerseyMesh_N"));
	auto SetFabric = [JerseyMesh](UMaterialInstanceDynamic* MID, bool bShorts)
	{
		if (JerseyMesh) MID->SetTextureParameterValue(TEXT("detailTex_normal"), JerseyMesh);
		MID->SetScalarParameterValue(TEXT("DetailTex_UVTtiling"), 45.f);
		MID->SetScalarParameterValue(TEXT("DetailTex_NormalStrength"), bShorts ? 0.5f : 1.f);
		MID->SetScalarParameterValue(TEXT("detailColor_txOverlay"), 0.f);
		MID->SetScalarParameterValue(TEXT("A_FuzzAmount"), bShorts ? 0.3f : 0.15f);
		MID->SetScalarParameterValue(TEXT("pilling_diffuse_strength"), 0.f);
		MID->SetScalarParameterValue(TEXT("RoughnessMap_MultValue"), 0.75f);
		MID->SetScalarParameterValue(TEXT("SpecLow"), 0.3f); MID->SetScalarParameterValue(TEXT("specHigh"), 0.6f);
	};
	// printing colours: numbers, name and sponsor stand out against the shirt (both colours of a patterned one)
	const FLinearColor White(0.9f, 0.9f, 0.9f), Black(0.012f, 0.012f, 0.014f);
	const bool bTwoTone = Kit.Pattern > 0;
	const FLinearColor Print = bTwoTone ? Contrasting({ Kit.Shirt, Kit.Alt }, { Black, White, Kit.Shorts })
		: Contrasting({ Kit.Shirt }, { White, Black, Kit.Alt, Kit.Shorts });
	const FLinearColor PrintOutline = bTwoTone ? Contrasting({ Print }, { White, Black }) : Kit.Shirt;
	const FLinearColor Trim = FMath::Abs(Kit.Alt.GetLuminance() - Kit.Shirt.GetLuminance()) > 0.05f || bTwoTone ? Kit.Alt : Print;
	const FLinearColor ShortsPrint = Contrasting({ Kit.Shorts }, { White, Black, Kit.Shirt, Kit.Alt });
	const FLinearColor ShortsTrim = Contrasting({ Kit.Shorts }, { Kit.Shirt, Kit.Alt });
	TArray<USkinnedMeshComponent*> Parts; Appearance->GetComponents<USkinnedMeshComponent>(Parts);
	float Scale = 1.f;
	for (const USkinnedMeshComponent* C : Parts) if (C->GetName().Contains(TEXT("Body"))) Scale = BodyScale(C);
	for (USkinnedMeshComponent* C : Parts)
	{
		// drive every part (body, face, outfit) straight from the mannequin by bone name; no anim graphs to run
		if (USkeletalMeshComponent* SK = Cast<USkeletalMeshComponent>(C)) SK->SetAnimInstanceClass(nullptr);
		C->SetLeaderPoseComponent(Driver, true);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->bEnableUpdateRateOptimizations = true;
		// 22 players x 5 skinned parts: keep them out of the ray-tracing rebuild, the physics sync and per-frame bounds
		C->SetVisibleInRayTracing(false);
		C->bComponentUseFixedSkelBounds = true;
		if (USkeletalMeshComponent* SKP = Cast<USkeletalMeshComponent>(C)) { SKP->KinematicBonesUpdateType = EKinematicBonesUpdateToPhysics::SkipAllBones; SKP->bUpdateOverlapsOnAnimationFinalize = false; }
		const FString N = C->GetName() + TEXT("|") + (C->GetSkinnedAsset() ? C->GetSkinnedAsset()->GetName() : FString());
		const bool bBody = N.Contains(TEXT("Body")), bFace = N.Contains(TEXT("Face"));
		if (bFace) continue;
		if (bBody)
		{
			// socks, boots (and keeper gloves) painted over the bare legs / hands
			if (Overlay)
			{
				UMaterialInstanceDynamic* O = UMaterialInstanceDynamic::Create(Overlay, this);
				O->SetScalarParameterValue(TEXT("Mode"), 0.f); O->SetScalarParameterValue(TEXT("Gloves"), Kit.bGloves ? 1.f : 0.f);
				O->SetVectorParameterValue(TEXT("SockColor"), Kit.Socks); O->SetVectorParameterValue(TEXT("SockStripe"), Kit.SockStripe);
				O->SetVectorParameterValue(TEXT("BootColor"), Kit.Boots); O->SetVectorParameterValue(TEXT("GloveColor"), Kit.Gloves);
				O->SetVectorParameterValue(TEXT("ShirtColor"), Kit.Shirt); O->SetVectorParameterValue(TEXT("ShortsColor"), Kit.Shorts);
				O->SetScalarParameterValue(TEXT("Scale"), Scale);
				C->SetOverlayMaterial(O);
			}
			continue;
		}
		// outfit: shirt and shorts take the kit colours; the shirt pattern goes on as an overlay
		for (int32 i = 0; i < C->GetNumMaterials(); ++i)
		{
			UMaterialInterface* Orig = C->GetMaterial(i);
			const FString MatName = Orig ? Orig->GetName() : FString();
			UMaterialInstanceDynamic* MID = C->CreateAndSetMaterialInstanceDynamic(i);
			if (!MID) continue;
			const bool bShorts = MatName.Contains(TEXT("Short")) || MatName.Contains(TEXT("short"));
			SetKitColour(MID, bShorts ? Kit.Shorts : Kit.Shirt);
			SetFabric(MID, bShorts);
		}
		// pattern, collar and cuffs, crest, sponsor, name and number, sleeve patches, shorts stripe and number
		if (Overlay)
		{
			UMaterialInstanceDynamic* O = UMaterialInstanceDynamic::Create(Overlay, this);
			O->SetScalarParameterValue(TEXT("Mode"), 1.f); O->SetScalarParameterValue(TEXT("Pattern"), (float)Kit.Pattern);
			O->SetVectorParameterValue(TEXT("PatternColor"), Kit.Alt); O->SetScalarParameterValue(TEXT("Scale"), Scale);
			O->SetVectorParameterValue(TEXT("TrimColor"), Trim); O->SetVectorParameterValue(TEXT("PrintColor"), Print);
			O->SetVectorParameterValue(TEXT("PrintOutline"), PrintOutline);
			O->SetVectorParameterValue(TEXT("ShortsPrint"), ShortsPrint); O->SetVectorParameterValue(TEXT("ShortsTrim"), ShortsTrim);
			O->SetScalarParameterValue(TEXT("Number"), (float)FMath::Clamp(Kit.Number, 0, 99));
			O->SetScalarParameterValue(TEXT("NameSlot"), (float)Kit.NameSlot);
			O->SetScalarParameterValue(TEXT("Club"), (float)Kit.Club);
			C->SetOverlayMaterial(O);
		}
	}
	SetHairDetail(false);
	// boots: a shell made from this body's own feet (Tools/make_ball_and_boots.py), skinned like the feet,
	// in the player's boot colour with a contrasting sole, side stripe and laces
	const FString Dir = FPaths::GetPath(AppearanceClass->GetPathName()), N = FPaths::GetCleanFilename(Dir);
	if (USkeletalMesh* BootMesh = LoadObject<USkeletalMesh>(nullptr, *FString::Printf(TEXT("%s/SKM_%s_Boots.SKM_%s_Boots"), *Dir, *N, *N)))
	{
		USceneComponent* BodyComp = nullptr;
		for (USkinnedMeshComponent* C : Parts) if (C->GetName().Contains(TEXT("Body"))) BodyComp = C;
		Boots = NewObject<USkeletalMeshComponent>(Appearance, TEXT("Boots"));
		Boots->SetSkeletalMesh(BootMesh);
		Boots->SetupAttachment(BodyComp ? BodyComp : Appearance->GetRootComponent());
		Boots->RegisterComponent();
		Boots->SetLeaderPoseComponent(Driver, true);
		Boots->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Boots->SetVisibleInRayTracing(false); Boots->bComponentUseFixedSkelBounds = true;
		if (UMaterialInstanceDynamic* M = Boots->CreateAndSetMaterialInstanceDynamic(0))
		{
			M->SetVectorParameterValue(TEXT("BootColor"), Kit.Boots);
			M->SetVectorParameterValue(TEXT("SoleColor"), Contrasting({ Kit.Boots }, { White, Kit.Alt, Kit.Shirt }));
			M->SetVectorParameterValue(TEXT("StripeColor"), Contrasting({ Kit.Boots }, { Kit.Alt, Kit.Shirt, White, Black }));
			M->SetVectorParameterValue(TEXT("LaceColor"), Kit.Boots.GetLuminance() > 0.35f ? Black : White);
			M->SetScalarParameterValue(TEXT("Scale"), Scale);
		}
	}
}

void AFootiePlayer::EnableMotionMatching(USkeletalMesh* MotionMesh, UClass* MotionAnim, USkeletalMesh* PoseAsset, UClass* RetargetAnim, FName RetargetTag)
{
	if (!MotionMesh || !MotionAnim || !PoseAsset || !RetargetAnim) return;
	USkeletalMeshComponent* Src = GetMesh();
	Src->SetSkeletalMesh(MotionMesh);
	Src->SetAnimationMode(EAnimationMode::AnimationBlueprint);
	Src->SetAnimInstanceClass(MotionAnim);
	Src->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	Src->SetCastShadow(false); Src->SetVisibility(false, false);
	Src->KinematicBonesUpdateType = EKinematicBonesUpdateToPhysics::SkipAllBones; Src->bUpdateOverlapsOnAnimationFinalize = false;
	if (!PoseMesh)
	{
		PoseMesh = NewObject<USkeletalMeshComponent>(this, TEXT("PoseMesh"));
		PoseMesh->ComponentTags.Add(RetargetTag);     // ABP_GenericRetarget picks its IK Retargeter by this tag
		PoseMesh->SetupAttachment(Src);               // ... and copies the pose of the mesh it is attached to
		PoseMesh->SetSkeletalMesh(PoseAsset);
		PoseMesh->SetAnimationMode(EAnimationMode::AnimationBlueprint);
		PoseMesh->SetAnimInstanceClass(RetargetAnim);
		PoseMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		PoseMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		PoseMesh->KinematicBonesUpdateType = EKinematicBonesUpdateToPhysics::SkipAllBones; PoseMesh->bUpdateOverlapsOnAnimationFinalize = false;
		PoseMesh->RegisterComponent();
		PoseMesh->AddTickPrerequisiteComponent(Src);
	}
}

void AFootiePlayer::SetHairDetail(bool bClose)
{
	if (!Appearance) return;
	TArray<UGroomComponent*> Grooms; Appearance->GetComponents<UGroomComponent>(Grooms);
	for (UGroomComponent* G : Grooms)
	{
		if (!G) continue;
		int32 Lod = -1;
		if (!bClose && G->GroomAsset)
		{
			// prefer the rigid hair mesh (skinned, nothing to interpolate), else cards; a groom with neither keeps strands
			for (const EGroomGeometryType Want : { EGroomGeometryType::Meshes, EGroomGeometryType::Cards })
			{
				for (int32 L = 0; L < G->GroomAsset->GetLODCount() && Lod < 0; ++L)
					if (G->GroomAsset->GetGeometryType(0, L) == Want) Lod = L;
				if (Lod >= 0) break;
			}
		}
		G->SetForcedLOD(Lod);
		G->SetVisibleInRayTracing(false); // hair rebuilt into the ray-tracing scene every frame cost ~1 ms
	}
}

UCharacterMovementComponent* UFootieAnimLib::FootieMovement(const AActor* Owner)
{
	const ACharacter* C = Cast<ACharacter>(Owner);
	return C ? C->GetCharacterMovement() : nullptr;
}

bool UFootieAnimLib::FootieSprinting(const AActor* Owner)
{
	const AFootiePlayer* P = Cast<AFootiePlayer>(Owner);
	return P && P->IsMotionSprint();
}

bool UFootieAnimLib::FootieWalking(const AActor* Owner)
{
	const AFootiePlayer* P = Cast<AFootiePlayer>(Owner);
	return P && P->IsMotionWalk();
}

bool UFootieAnimLib::FootieFacesMovement(const AActor* Owner)
{
	const ACharacter* C = Cast<ACharacter>(Owner);
	const AFootiePlayer* P = Cast<AFootiePlayer>(Owner);
	if (P && (P->bKicking || P->bDiving)) return true;
	return !C || C->GetCharacterMovement()->bOrientRotationToMovement;
}

FVector2D AFootiePlayer::Forward() const
{
	return Match ? Match->WorldDirToPitch(GetActorForwardVector()) : FVector2D(1, 0);
}

float AFootiePlayer::MaxSpeed(bool bWithBall) const
{
	const float Pace = 0.84f + Data.Pace / 100.f * 0.22f, St = 0.8f + 0.2f * Stamina;
	float S = bSprinting ? 8.3f * Pace * (1.f + 0.02f * Data.Style(EFootieStyle::Burst)) : 5.6f + Pace * 0.3f;
	if (bWithBall) S *= bSprinting ? 0.88f + Data.Dribbling / 1000.f + 0.02f * Data.Style(EFootieStyle::Burst) : 0.95f;
	if (IsGK() && !bSprinting) S *= 0.9f;
	return S * St;
}

void AFootiePlayer::ApplySteering(float Dt)
{
	UCharacterMovementComponent* M = GetCharacterMovement();
	const bool bBall = Match && Match->BallHolder() == this;
	M->MaxWalkSpeed = FMath::Max(100.f, MaxSpeed(bBall) * 100.f);
	// acceleration from pace and agility (Burst adds a kick), dulled by tiredness and by the ball at the feet
	const float Acc01 = (Data.Pace * 0.55f + Data.Agility * 0.45f) / 100.f;
	float Accel = FMath::Lerp(900.f, 1750.f, Acc01) * (0.72f + 0.28f * Stamina) * (1.f + 0.22f * Data.Style(EFootieStyle::Burst));
	if (bBall) Accel *= 0.9f;
	M->MaxAcceleration = Accel;
	M->BrakingDecelerationWalking = Accel * 1.25f;
	FVector2D Want = WantVel;
	if (bKicking || bDiving) Want *= 0.2f;
	if (Stun > 0) Want *= 0.45f;
	// momentum: a running player can only bend his run so fast; a hard turn means planting and braking first
	const float CS = Vel.Size(), WS0 = Want.Size();
	if (CS > 2.5f && WS0 > 0.1f && !bKicking && !bDiving)
	{
		const FVector2D CD = Vel / CS, WD = Want / WS0;
		const float Ang = FMath::RadiansToDegrees(FMath::Atan2(CD.X * WD.Y - CD.Y * WD.X, FVector2D::DotProduct(CD, WD)));
		float Rate = FMath::Lerp(620.f, 200.f, FMath::Clamp((CS - 2.5f) / 6.f, 0.f, 1.f)) * FMath::Lerp(0.8f, 1.22f, Data.Agility / 100.f);
		if (bBall) Rate *= FMath::Lerp(0.78f, 1.05f, Data.Dribbling / 100.f);
		if (FMath::Abs(Ang) > 115.f) Want = CD * FMath::Min(WS0, CS) * 0.15f;          // plant: bleed speed before turning back
		else { const float Step = FMath::Clamp(Ang, -Rate * Dt, Rate * Dt); Want = CD.GetRotated(Step) * WS0; }
	}
	const float WS = Want.Size();
	if (WS > 0.05f && Match)
	{
		const FVector Dir = Match->PitchDirToWorld(Want / WS);
		AddMovementInput(Dir, FMath::Clamp(WS / (M->MaxWalkSpeed / 100.f), 0.f, 1.f));
	}
	M->RotationRate = FRotator(0, bBall ? 560.f : 720.f, 0);
	// explicit facing (jockeying, receiving, keeper) overrides "face movement"
	M->bOrientRotationToMovement = !WantFaceYaw.IsSet() && !bKicking;
	if ((WantFaceYaw.IsSet() || bKicking) && Match)
	{
		// a kick turns the body into the strike quickly but smoothly (no snapping)
		const bool bKickTurn = bKicking && KickFaceYaw.IsSet();
		const float TargetYaw = bKickTurn ? KickFaceYaw.GetValue() : WantFaceYaw.IsSet() ? Match->PitchYawToWorldYaw(WantFaceYaw.GetValue()) : GetActorRotation().Yaw;
		const FRotator R = FMath::RInterpConstantTo(GetActorRotation(), FRotator(0, TargetYaw, 0), Dt, bKickTurn ? 1000.f : 540.f);
		SetActorRotation(R);
	}
	// stamina: sprints drain it, it comes back at a jog; over the match the legs tire (Fitness caps the recovery)
	const float Eng = 1.f - 0.35f * Data.Style(EFootieStyle::Engine) / 1.6f * 1.6f;
	if (Match)
	{
		const float DClock = FMath::Max(0.f, Match->Clock - LastClock); LastClock = Match->Clock;
		if (DClock < 5.f) Fitness = FMath::Max(0.35f, Fitness - DClock * 0.0042f * FMath::Clamp(Eng, 0.4f, 1.f) * (bSprinting ? 1.4f : 1.f));
	}
	bSprinting = bSprinting && Stamina > 0.05f;
	if (bSprinting && Speed() > 6.f) Stamina = FMath::Max(0.f, Stamina - Dt * 0.03f * FMath::Clamp(Eng, 0.4f, 1.f));
	else Stamina = FMath::Min(Fitness, Stamina + Dt * (Speed() < 3.f ? 0.03f : 0.012f));
}

void AFootiePlayer::StartKick(EFootieKick Kind, float Lead, bool bLeftFoot, TFunction<void()> OnHit)
{
	bKicking = true; bKickLeft = bLeftFoot; KickTimer = Lead; PendingHit = MoveTemp(OnHit);
	if (!Match) return;
	// Measured from the clips (right foot; the _L clips mirror X): where the boot meets the ball at the contact
	// frame, and when the backswing starts. The ball is set up on that spot during the wind-up, and the clip plays
	// from the start of its backswing, its tempo stretched or squeezed so the contact frame lands on the hit.
	FVector C(-64.f, 13.f, 0.f); float Wind = 0.45f;
	switch (Kind)
	{
	case EFootieKick::Through: C = FVector(-61.f, 2.f, 0.f); Wind = 0.45f; break;
	case EFootieKick::Shot: C = FVector(-68.f, 25.f, 0.f); Wind = 0.38f; break;
	case EFootieKick::Power: C = FVector(-53.f, 30.f, 0.f); Wind = 0.33f; break;
	case EFootieKick::Cross: C = FVector(-69.f, 33.f, 0.f); Wind = 0.38f; break;
	case EFootieKick::Clear: case EFootieKick::Tackle: C = FVector(-62.f, 18.f, 0.f); Wind = Kind == EFootieKick::Tackle ? 0.55f : 0.42f; break;
	default: break;
	}
	C.X *= 0.88f;                 // the game mannequin stands a little narrower than the mocap actor
	if (bLeftFoot) C.X = -C.X;
	KickContact = C;
	const float Contact = Match->KickContactTime;
	const float Rate = FMath::Clamp((Contact - Wind) / FMath::Max(Lead, 0.05f), 0.85f, 1.6f);
	if (UAnimSequenceBase* Anim = Match->KickAnimFor(Kind, bLeftFoot)) PlayOneShot(Anim, FMath::Max(0.f, Contact - Lead * Rate + Rate / 60.f), true, Rate); // a montage shows from the next frame
}

void AFootiePlayer::PlayOneShot(UAnimSequenceBase* Anim, float StartAt, bool bRecord, float Rate)
{
	if (!Anim || !Match) return;
	if (UAnimInstance* AI = GetMesh()->GetAnimInstance())
	{
		AI->PlaySlotAnimationAsDynamicMontage(Anim, Match->AnimSlot, 0.12f, 0.3f, Rate, 1, -1.f, FMath::Clamp(StartAt, 0.f, Anim->GetPlayLength() - 0.05f));
		if (bRecord) Match->NoteAnim(this, Anim, StartAt, Rate);
	}
}

void AFootiePlayer::ApplyLean(float Dt)
{
	// acceleration in the body's own frame: sideways leans into the turn, forwards pitches the chest
	const FVector V = GetVelocity();
	const FVector A = Dt > 0.f ? (V - LeanVel) / Dt / 100.f : FVector::ZeroVector; LeanVel = V;
	const FVector L = GetActorTransform().InverseTransformVectorNoScale(A);
	const float Sp = V.Size2D() / 100.f;
	const float WantRoll = FMath::Clamp(L.Y * 1.3f, -11.f, 11.f) * FMath::Clamp(Sp / 4.f, 0.f, 1.f);
	const float WantPitch = FMath::Clamp(-L.X * 0.7f, -6.f, 5.f) - (bSprinting && Sp > 6.f ? 3.f : 0.f);
	LeanRoll = FMath::FInterpTo(LeanRoll, WantRoll, Dt, 6.f); LeanPitch = FMath::FInterpTo(LeanPitch, WantPitch, Dt, 5.f);
	GetMesh()->SetRelativeRotation(FRotator(LeanPitch, 0, LeanRoll).Quaternion() * FRotator(0, -90.f, 0).Quaternion());
}

void AFootiePlayer::StartDive(float Side, float Height)
{
	bDiving = true; DiveTimer = 1.35f; DiveHeight = FMath::Clamp(Height, 0.f, 1.f);
	if (!Match) return;
	const FVector Lateral = Match->PitchDirToWorld(FVector2D(0, Side));
	// head leads: roll the top of the body towards the dive side
	DiveRollSign = FVector::DotProduct(Lateral, GetActorRightVector()) >= 0.f ? -1.f : 1.f;
	LaunchCharacter(Lateral * (480.f + 120.f * (1.f - DiveHeight)) + FVector(0, 0, 230.f + DiveHeight * 300.f), true, true);
	if (UAnimSequenceBase* A = Match->DiveAnimation(DiveHeight)) PlayOneShot(A, 0.f);
}

void AFootiePlayer::ApplyBodyRoll()
{
	// roll the whole mesh about the capsule centre (the keeper flies sideways), lowering it as it lies flat
	const float Rad = FMath::DegreesToRadians(DiveRoll * DiveRollSign);
	const FQuat Roll(FVector::ForwardVector, Rad);
	USkeletalMeshComponent* M = GetMesh();
	M->SetRelativeRotation(Roll * FRotator(0, -90.f, 0).Quaternion());
	M->SetRelativeLocation(Roll.RotateVector(FVector(0, 0, -90.f)) + FVector(0, 0, -62.f * FMath::Abs(FMath::Sin(Rad)) * (GetCharacterMovement()->IsFalling() ? 0.35f : 1.f)));
}

void AFootiePlayer::Tick(float Dt)
{
	Super::Tick(Dt);
	Cooldown = FMath::Max(0.f, Cooldown - Dt); Stun = FMath::Max(0.f, Stun - Dt);
	if (bKicking)
	{
		KickTimer -= Dt;
		if (KickTimer <= 0.f && PendingHit)
		{
			// contact check (-LogCmds="LogTemp Verbose"): how close the boot really came to the ball
			if (Match && Match->Ball && UE_LOG_ACTIVE(LogTemp, Verbose))
			{
				const FTransform MT = GetMesh()->GetComponentTransform();
				const FVector FootM = MT.InverseTransformPositionNoScale(GetMesh()->GetSocketLocation(bKickLeft ? FName("ball_l") : FName("ball_r")));
				const FVector BallM = MT.InverseTransformPositionNoScale(Match->PitchToWorld.TransformPosition(Match->Ball->Pos * 100.f));
				UAnimInstance* AI = GetMesh()->GetAnimInstance();
				UE_LOG(LogTemp, Verbose, TEXT("Footie: kick contact, boot to ball %.2f m  foot(%.0f,%.0f,%.0f) ball(%.0f,%.0f,%.0f) want(%.0f,%.0f) montage %d holder %d"),
					FVector2D::Distance(Match->FootPitch(this, bKickLeft), FVector2D(Match->Ball->Pos.X, Match->Ball->Pos.Y)),
					FootM.X, FootM.Y, FootM.Z, BallM.X, BallM.Y, BallM.Z, KickContact.X, KickContact.Y, AI && AI->IsAnyMontagePlaying() ? 1 : 0, Match->Ball->Holder == this ? 1 : 0);
			}
			auto Fn = MoveTemp(PendingHit); PendingHit = nullptr; Fn();
		}
		if (KickTimer < -0.35f) { bKicking = false; KickFaceYaw.Reset(); }
	}
	if (bDiving) { DiveTimer -= Dt; if (DiveTimer <= 0.f) bDiving = false; }
	// dive body roll: tip over fast, stay down, then get back up
	const float T = 1.35f - DiveTimer;
	const float Want = bDiving && T < 1.0f ? FMath::Lerp(84.f, 66.f, DiveHeight) : 0.f;
	if (Want != 0.f || DiveRoll != 0.f)
	{
		DiveRoll = FMath::FInterpConstantTo(DiveRoll, Want, Dt, Want > DiveRoll ? 420.f : 240.f);
		ApplyBodyRoll();
	}
	SkillCool = FMath::Max(0.f, SkillCool - Dt);
	if (!bDiving && DiveRoll == 0.f) ApplyLean(Dt);
}

void AFootiePlayer::SetTeamLook(const FLinearColor& Shirt, const FLinearColor& Shorts, const FLinearColor& RingColor)
{
	if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
	{
		RingMat = UMaterialInstanceDynamic::Create(Base, this);
		RingMat->SetVectorParameterValue(TEXT("Color"), RingColor);
		TeamRing->SetMaterial(0, RingMat);
	}
	// Tint the character's materials where they expose a colour parameter
	// (the UE5 mannequin, most MetaHuman outfits and Marketplace kits do; names vary).
	USkeletalMeshComponent* SK = GetMesh();
	for (int32 i = 0; i < SK->GetNumMaterials(); ++i)
	{
		UMaterialInstanceDynamic* MID = SK->CreateAndSetMaterialInstanceDynamic(i);
		if (!MID) continue;
		const FLinearColor C = (i == 0) ? Shirt : Shorts;
		for (const TCHAR* Param : { TEXT("Tint"), TEXT("Paint Tint"), TEXT("BaseColor"), TEXT("Base Color"), TEXT("Color"), TEXT("ShirtColor") })
			MID->SetVectorParameterValue(Param, C);
	}
}

void AFootiePlayer::SetControlled(bool bOn)
{
	bControlled = bOn;
	TeamRing->SetRelativeScale3D(bOn ? FVector(1.1f, 1.1f, 0.012f) : FVector(0.75f, 0.75f, 0.01f));
}
