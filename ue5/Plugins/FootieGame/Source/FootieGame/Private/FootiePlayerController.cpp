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

FFootieMenuInput AFootiePlayerController::ReadMenu(float Dt)
{
	FFootieMenuInput In;
	if (Pressed({ EKeys::Up, EKeys::W, EKeys::Gamepad_DPad_Up })) In.Up = -1;
	if (Pressed({ EKeys::Down, EKeys::S, EKeys::Gamepad_DPad_Down })) In.Up = 1;
	if (Pressed({ EKeys::Left, EKeys::A, EKeys::Gamepad_DPad_Left })) In.Side = -1;
	if (Pressed({ EKeys::Right, EKeys::D, EKeys::Gamepad_DPad_Right })) In.Side = 1;
	// left stick with a repeat delay
	NavCool = FMath::Max(0.f, NavCool - Dt);
	const float SX = GetInputAnalogKeyState(EKeys::Gamepad_LeftX), SY = GetInputAnalogKeyState(EKeys::Gamepad_LeftY);
	if (NavCool <= 0.f && FMath::Max(FMath::Abs(SX), FMath::Abs(SY)) > 0.6f)
	{
		if (FMath::Abs(SY) >= FMath::Abs(SX)) In.Up = SY > 0 ? -1 : 1; else In.Side = SX > 0 ? 1 : -1;
		NavCool = 0.22f;
	}
	In.bConfirm = Pressed({ EKeys::Enter, EKeys::SpaceBar, EKeys::J, EKeys::Gamepad_FaceButton_Bottom });
	In.bBack = Pressed({ EKeys::BackSpace, EKeys::Gamepad_FaceButton_Right });
	return In;
}

void AFootiePlayerController::SetPaused(bool bOn)
{
	bPaused = bOn; PauseRow = 0;
	UGameplayStatics::SetGamePaused(this, bPaused);
}

void AFootiePlayerController::PlayerTick(float Dt)
{
	Super::PlayerTick(Dt);
	AFootieMatch* M = GetMatch();
	if (!M) return;
	// keep the broadcast camera even if the game mode re-targets the view on spawn
	// (another CameraActor set as view target, e.g. a photo/debug camera, is left alone)
	AActor* VT = GetViewTarget();
	if (M->BroadcastCam && VT != M->BroadcastCam && (!VT || VT == this || !VT->IsA<ACameraActor>())) SetViewTarget(M->BroadcastCam);
	const bool bPauseKey = Pressed({ EKeys::Escape, EKeys::P, EKeys::Gamepad_Special_Right });
	if (bPaused)
	{
		const FFootieMenuInput In = ReadMenu(Dt);
		PauseRow = (PauseRow + In.Up + NumPauseRows) % NumPauseRows;
		if (bPauseKey || In.bBack || (In.bConfirm && PauseRow == 0)) { SetPaused(false); return; }
		if (In.bConfirm && PauseRow == 1) { SetPaused(false); M->RestartMatch(); return; }
		if (In.bConfirm && PauseRow == 2) { SetPaused(false); M->QuitToMenu(); return; }
		return;
	}
	if (M->WantsMenuInput())
	{
		// setup screen, half / full time panels, replay skip
		M->SetInput(FFootieInput());
		M->MenuInput(ReadMenu(Dt));
		return;
	}
	if (bPauseKey && M->CanPause()) { SetPaused(true); return; }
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
	In.bOneTwoHeld = Down({ EKeys::Q, EKeys::Gamepad_LeftShoulder });
	In.bPassHeld = Down({ EKeys::J, EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom });
	In.bShootPressed = Pressed({ EKeys::K, EKeys::Gamepad_FaceButton_Right });

	// skill moves: R drag-back, F body feint, G fake shot, double-tap Shift knock-on;
	// right stick flicks: back = drag-back, left / right = feint, forward = knock-on; L3 = fake shot
	In.bDragBack = Pressed({ EKeys::R });
	In.bFeint = Pressed({ EKeys::F });
	In.bFakeShot = Pressed({ EKeys::G, EKeys::Gamepad_LeftThumbstick });
	if (Pressed({ EKeys::LeftShift, EKeys::RightShift }))
	{
		const double T = GetWorld()->GetRealTimeSeconds();
		if (T - LastSprintTap < 0.3) { In.bKnockOn = true; LastSprintTap = -10.0; } else LastSprintTap = T;
	}
	const float RX = GetInputAnalogKeyState(EKeys::Gamepad_RightX), RY = GetInputAnalogKeyState(EKeys::Gamepad_RightY);
	if (FMath::Max(FMath::Abs(RX), FMath::Abs(RY)) < 0.35f) bStickFlickArmed = true;
	else if (bStickFlickArmed && FMath::Max(FMath::Abs(RX), FMath::Abs(RY)) > 0.8f)
	{
		bStickFlickArmed = false;
		if (FMath::Abs(RY) >= FMath::Abs(RX)) { if (RY < 0) In.bDragBack = true; else In.bKnockOn = true; }
		else { In.bFeint = true; In.FeintSide = RX < 0 ? 1.f : -1.f; }
	}

	// hold-to-charge pass, shoot and lob, fire on release
	const bool bPass = Down({ EKeys::J, EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom });
	const bool bShoot = Down({ EKeys::K, EKeys::Gamepad_FaceButton_Right });
	const bool bLob = Down({ EKeys::I, EKeys::Gamepad_FaceButton_Left });
	if (bPass) PassHold += Dt;
	if (bShoot) ShootHold += Dt;
	if (bLob) LobHold += Dt;
	In.PassPower = FMath::Clamp((PassHold - 0.12f) / 0.6f, 0.f, 1.f); // a tap stays 0 = assisted pass
	In.ShootPower = FMath::Clamp(ShootHold / 0.9f, 0.f, 1.f);
	In.LobPower = FMath::Clamp(LobHold / 0.9f, 0.f, 1.f);
	// a tap can go down and up inside one frame: count a fresh press that is already released as a tap
	const bool bPassTap = !bPassHeld && !bPass && Pressed({ EKeys::J, EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom });
	const bool bShootTap = !bShootHeld && !bShoot && Pressed({ EKeys::K, EKeys::Gamepad_FaceButton_Right });
	const bool bLobTap = !bLobHeld && !bLob && Pressed({ EKeys::I, EKeys::Gamepad_FaceButton_Left });
	if ((bPassHeld && !bPass) || bPassTap) { In.bPassReleased = true; PassHold = 0; }
	if (bShootTap) { In.bShootReleased = true; In.ShootPower = 0.25f; ShootHold = 0; if (bLob) { In.bChip = true; bSkipLobRelease = true; } }
	else if (bShootHeld && !bShoot)
	{
		In.bShootReleased = true; ShootHold = 0;
		if (bLob) { In.bChip = true; bSkipLobRelease = true; } // lob held + shoot = chip
	}
	if ((bLobHeld && !bLob) || bLobTap) { if (!bSkipLobRelease) In.bLobReleased = true; bSkipLobRelease = false; LobHold = 0; }
	In.Charging = bShoot ? In.ShootPower : bLob ? In.LobPower : bPass ? In.PassPower : 0.f;
	bShootHeld = bShoot; bLobHeld = bLob; bPassHeld = bPass;
	M->SetInput(In);
}
