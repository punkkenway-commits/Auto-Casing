#include "Unreal/SgPlayerController.h"

#include "Core/SgInput.h"
#include "InputCoreTypes.h"

namespace
{
	struct FSgBinding
	{
		sg::Key Key;
		FKey Button;
	};
}

ASgPlayerController::ASgPlayerController()
{
	// The director holds the camera; there is no pawn to look for one on.
	bAutoManageActiveCameraTarget = false;
	bShowMouseCursor = true;
}

void ASgPlayerController::ReadInput(sg::RawInput& Raw, const FVector2D& ViewSize)
{
	static const FSgBinding Bindings[] =
	{
		{ sg::Key::Up, EKeys::Up },
		{ sg::Key::Down, EKeys::Down },
		{ sg::Key::Left, EKeys::Left },
		{ sg::Key::Right, EKeys::Right },
		{ sg::Key::W, EKeys::W },
		{ sg::Key::A, EKeys::A },
		{ sg::Key::S, EKeys::S },
		{ sg::Key::D, EKeys::D },
		{ sg::Key::Q, EKeys::Q },
		{ sg::Key::E, EKeys::E },
		{ sg::Key::R, EKeys::R },
		{ sg::Key::F, EKeys::F },
		{ sg::Key::C, EKeys::C },
		{ sg::Key::V, EKeys::V },
		{ sg::Key::X, EKeys::X },
		{ sg::Key::Z, EKeys::Z },
		{ sg::Key::T, EKeys::T },
		{ sg::Key::P, EKeys::P },
		{ sg::Key::G, EKeys::G },
		{ sg::Key::B, EKeys::B },
		{ sg::Key::Space, EKeys::SpaceBar },
		{ sg::Key::Shift, EKeys::LeftShift },
		{ sg::Key::Shift, EKeys::RightShift },
		{ sg::Key::Tab, EKeys::Tab },
		{ sg::Key::Enter, EKeys::Enter },
		{ sg::Key::Escape, EKeys::Escape },
		{ sg::Key::Backspace, EKeys::BackSpace },
		{ sg::Key::MouseLeft, EKeys::LeftMouseButton },
		{ sg::Key::MouseRight, EKeys::RightMouseButton },
		{ sg::Key::MouseMiddle, EKeys::MiddleMouseButton },
		{ sg::Key::PadA, EKeys::Gamepad_FaceButton_Bottom },
		{ sg::Key::PadB, EKeys::Gamepad_FaceButton_Right },
		{ sg::Key::PadX, EKeys::Gamepad_FaceButton_Left },
		{ sg::Key::PadY, EKeys::Gamepad_FaceButton_Top },
		{ sg::Key::PadLB, EKeys::Gamepad_LeftShoulder },
		{ sg::Key::PadRB, EKeys::Gamepad_RightShoulder },
		{ sg::Key::PadMenu, EKeys::Gamepad_Special_Right },
		{ sg::Key::PadView, EKeys::Gamepad_Special_Left },
		{ sg::Key::PadL3, EKeys::Gamepad_LeftThumbstick },
		{ sg::Key::PadR3, EKeys::Gamepad_RightThumbstick },
		{ sg::Key::PadUp, EKeys::Gamepad_DPad_Up },
		{ sg::Key::PadDown, EKeys::Gamepad_DPad_Down },
		{ sg::Key::PadLeft, EKeys::Gamepad_DPad_Left },
		{ sg::Key::PadRight, EKeys::Gamepad_DPad_Right },
	};

	for (const FSgBinding& Binding : Bindings)
	{
		// A tap can start and end between two frames, and still has to count.
		if (IsInputKeyDown(Binding.Button) || WasInputKeyJustPressed(Binding.Button))
		{
			Raw.down[static_cast<size_t>(Binding.Key)] = true;
		}
	}

	Raw.padLX = GetInputAnalogKeyState(EKeys::Gamepad_LeftX);
	Raw.padLY = GetInputAnalogKeyState(EKeys::Gamepad_LeftY);
	Raw.padRX = GetInputAnalogKeyState(EKeys::Gamepad_RightX);
	Raw.padRY = GetInputAnalogKeyState(EKeys::Gamepad_RightY);
	Raw.padLT = GetInputAnalogKeyState(EKeys::Gamepad_LeftTriggerAxis);
	Raw.padRT = GetInputAnalogKeyState(EKeys::Gamepad_RightTriggerAxis);

	// Unreal counts mouse movement upwards, the core downwards like the screen.
	float X = 0.0f;
	float Y = 0.0f;
	GetInputMouseDelta(X, Y);
	Raw.mouseDX = X;
	Raw.mouseDY = -Y;

	const float Width = FMath::Max(static_cast<float>(ViewSize.X), 1.0f);
	const float Height = FMath::Max(static_cast<float>(ViewSize.Y), 1.0f);
	if (GetMousePosition(X, Y))
	{
		Pointer = FVector2D(X / Width, Y / Height);
	}
	Raw.pointer = sg::Vec2(static_cast<float>(Pointer.X), static_cast<float>(Pointer.Y));

	for (int32 Finger = 0; Finger < 10; ++Finger)
	{
		bool bPressed = false;
		GetInputTouchState(static_cast<ETouchIndex::Type>(Finger), X, Y, bPressed);
		if (bPressed)
		{
			sg::TouchPoint Touch;
			Touch.id = Finger;
			Touch.at = sg::Vec2(X / Width, Y / Height);
			Raw.touches.push_back(Touch);
		}
	}
}

void ASgPlayerController::SetFlying(bool bNowFlying)
{
	if (bModeChosen && bFlying == bNowFlying)
	{
		return;
	}
	bModeChosen = true;
	bFlying = bNowFlying;
	bShowMouseCursor = !bFlying;
	if (bFlying)
	{
		SetInputMode(FInputModeGameOnly());
	}
	else
	{
		FInputModeGameAndUI Mode;
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		Mode.SetHideCursorDuringCapture(false);
		SetInputMode(Mode);
	}
}
