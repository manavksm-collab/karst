#include "FootiePlayerController.h"
#include "FootieMatch.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Camera/PlayerCameraManager.h"
#include "Camera/CameraActor.h"

AFootiePlayerController::AFootiePlayerController()
{
	bShowMouseCursor = false;
	PrimaryActorTick.bTickEvenWhenPaused = true;
	bShouldPerformFullTickWhenPaused = true;
}

void AFootiePlayerController::BeginPlay()
{
	Super::BeginPlay();
	SetInputMode(FInputModeGameOnly());
}

AFootieMatch* AFootiePlayerController::GetMatch()
{
	if (!Match) for (TActorIterator<AFootieMatch> It(GetWorld()); It; ++It) { Match = *It; break; }
	return Match;
}

bool AFootiePlayerController::Down(std::initializer_list<FKey> Keys) const
{
	for (const FKey& K : Keys) if (IsInputKeyDown(K)) return true;
	return false;
}
bool AFootiePlayerController::Pressed(std::initializer_list<FKey> Keys) const
{
	for (const FKey& K : Keys) if (WasInputKeyJustPressed(K)) return true;
	return false;
}

void AFootiePlayerController::PlayerTick(float Dt)
{
	Super::PlayerTick(Dt);
	AFootieMatch* M = GetMatch();
	if (!M) return;
	// keep the broadcast camera even if the game mode re-targets the view on spawn
	if (M->BroadcastCam && GetViewTarget() != M->BroadcastCam) SetViewTarget(M->BroadcastCam);
	if (Pressed({ EKeys::Escape, EKeys::P, EKeys::Gamepad_Special_Right }))
	{
		bPaused = !bPaused; UGameplayStatics::SetGamePaused(this, bPaused);
	}
	if (bPaused) return;
	if (Pressed({ EKeys::C, EKeys::Gamepad_Special_Left })) M->CycleCamera();

	// stick / keys -> camera-relative world direction -> pitch space
	FVector2D Raw(GetInputAnalogKeyState(EKeys::Gamepad_LeftX), GetInputAnalogKeyState(EKeys::Gamepad_LeftY));
	if (Raw.Size() < 0.18f) Raw = FVector2D::ZeroVector;
	if (Down({ EKeys::W, EKeys::Up })) Raw.Y += 1;
	if (Down({ EKeys::S, EKeys::Down })) Raw.Y -= 1;
	if (Down({ EKeys::D, EKeys::Right })) Raw.X += 1;
	if (Down({ EKeys::A, EKeys::Left })) Raw.X -= 1;
	if (Raw.Size() > 1) Raw.Normalize();

	FFootieInput In;
	if (!Raw.IsNearlyZero())
	{
		FRotator CamRot = PlayerCameraManager ? PlayerCameraManager->GetCameraRotation() : FRotator::ZeroRotator;
		CamRot.Pitch = 0; CamRot.Roll = 0;
		const FVector Fwd = CamRot.Vector(), Right = FRotationMatrix(CamRot).GetScaledAxis(EAxis::Y);
		const FVector World = Fwd * Raw.Y + Right * Raw.X;
		In.Move = M->WorldDirToPitch(World) * FMath::Min(1.f, (float)Raw.Size());
	}
	In.bSprint = Down({ EKeys::LeftShift, EKeys::RightShift }) || GetInputAnalogKeyState(EKeys::Gamepad_RightTriggerAxis) > 0.4f;
	In.bFinesse = Down({ EKeys::E, EKeys::Gamepad_RightShoulder });
	In.bJockey = Down({ EKeys::E }) || GetInputAnalogKeyState(EKeys::Gamepad_LeftTriggerAxis) > 0.4f;
	In.bPressCall = Down({ EKeys::L, EKeys::Gamepad_FaceButton_Top });
	In.bPassPressed = Pressed({ EKeys::J, EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom });
	In.bThroughPressed = Pressed({ EKeys::L, EKeys::Gamepad_FaceButton_Top });
	In.bSwitchPressed = Pressed({ EKeys::Q, EKeys::Gamepad_LeftShoulder });
	In.bShootPressed = Pressed({ EKeys::K, EKeys::Gamepad_FaceButton_Right });

	// hold-to-charge shoot and lob, fire on release
	const bool bShoot = Down({ EKeys::K, EKeys::Gamepad_FaceButton_Right });
	const bool bLob = Down({ EKeys::I, EKeys::Gamepad_FaceButton_Left });
	if (bShoot) ShootHold += Dt;
	if (bLob) LobHold += Dt;
	In.ShootPower = FMath::Clamp(ShootHold / 0.9f, 0.f, 1.f);
	In.LobPower = FMath::Clamp(LobHold / 0.9f, 0.f, 1.f);
	if (bShootHeld && !bShoot) { In.bShootReleased = true; ShootHold = 0; }
	if (bLobHeld && !bLob) { In.bLobReleased = true; LobHold = 0; }
	In.Charging = bShoot ? In.ShootPower : bLob ? In.LobPower : 0.f;
	bShootHeld = bShoot; bLobHeld = bLob;
	M->SetInput(In);
}
