#include "FootballPlayerController.h"

#include "EngineUtils.h"
#include "FootballMatch.h"
#include "InputCoreTypes.h"

#include <initializer_list>

AFootballPlayerController::AFootballPlayerController()
{
	bAutoManageActiveCameraTarget = false; // the match actor's broadcast camera is the view
	bShowMouseCursor = false;
}

void AFootballPlayerController::BeginPlay()
{
	Super::BeginPlay();
	SetInputMode(FInputModeGameOnly());
}

void AFootballPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
	if (!Match.IsValid())
	{
		for (TActorIterator<AFootballMatch> It(GetWorld()); It; ++It) { Match = *It; break; }
		if (!Match.IsValid()) return;
	}
	AFootballMatch* M = Match.Get();
	if (GetViewTarget() != M) SetViewTarget(M);
	if (!M->HasSim()) return;
	const TB::Sim& S = M->GetSim();

	const bool Confirm = Tap(EKeys::Enter) || Tap(EKeys::Gamepad_FaceButton_Bottom) || Tap(EKeys::Gamepad_Special_Right);
	if (Tap(EKeys::C) || Tap(EKeys::Gamepad_Special_Left)) M->CycleCamera();
	if (M->IsInMenu())
	{
		if (Tap(EKeys::Left) || Tap(EKeys::Gamepad_DPad_Left)) M->ChangeDifficulty(-1);
		if (Tap(EKeys::Right) || Tap(EKeys::Gamepad_DPad_Right)) M->ChangeDifficulty(1);
		if (Tap(EKeys::Down) || Tap(EKeys::Gamepad_DPad_Down)) M->ChangeLength(-1);
		if (Tap(EKeys::Up) || Tap(EKeys::Gamepad_DPad_Up)) M->ChangeLength(1);
		if (Confirm) M->StartMatch();
		return;
	}
	if (S.state == TB::State::HalfTime || S.state == TB::State::FullTime)
	{
		if (Confirm) M->ContinueAfterBreak();
		return;
	}
	if (Tap(EKeys::P) || Tap(EKeys::Escape) || Tap(EKeys::Gamepad_Special_Right)) M->TogglePause();
	if (M->IsPaused()) return;

	TB::Input Held, Taps;
	float X = 0, Y = 0;
	if (Down(EKeys::A) || Down(EKeys::Left) || Down(EKeys::Gamepad_DPad_Left)) X -= 1;
	if (Down(EKeys::D) || Down(EKeys::Right) || Down(EKeys::Gamepad_DPad_Right)) X += 1;
	if (Down(EKeys::W) || Down(EKeys::Up) || Down(EKeys::Gamepad_DPad_Up)) Y -= 1;
	if (Down(EKeys::S) || Down(EKeys::Down) || Down(EKeys::Gamepad_DPad_Down)) Y += 1;
	const float AX = GetInputAnalogKeyState(EKeys::Gamepad_LeftX), AY = GetInputAnalogKeyState(EKeys::Gamepad_LeftY);
	if (FMath::Sqrt(AX * AX + AY * AY) > .2f) { X += AX; Y -= AY; } // stick up = away from the camera
	const float Len = FMath::Sqrt(X * X + Y * Y);
	if (Len > 1) { X /= Len; Y /= Len; }
	Held.mx = X; Held.my = Y;

	auto Button = [this](bool& HeldOut, bool& TapOut, std::initializer_list<FKey> Keys)
	{
		for (const FKey& K : Keys) { HeldOut |= Down(K); TapOut |= Tap(K); }
	};
	Button(Held.pass, Taps.pass, { EKeys::J, EKeys::Gamepad_FaceButton_Bottom });
	Button(Held.shoot, Taps.shoot, { EKeys::K, EKeys::Gamepad_FaceButton_Left });
	Button(Held.thru, Taps.thru, { EKeys::L, EKeys::Gamepad_FaceButton_Top });
	Button(Held.lob, Taps.lob, { EKeys::I, EKeys::Gamepad_FaceButton_Right });
	Button(Held.sprint, Taps.sprint, { EKeys::LeftShift, EKeys::RightShift, EKeys::Gamepad_RightShoulder });
	Button(Held.sw, Taps.sw, { EKeys::SpaceBar, EKeys::Q, EKeys::Gamepad_LeftShoulder });
	Button(Held.shield, Taps.shield, { EKeys::E, EKeys::Gamepad_RightTrigger, EKeys::Gamepad_LeftTrigger });
	M->FeedInput(Held, Taps);
}
