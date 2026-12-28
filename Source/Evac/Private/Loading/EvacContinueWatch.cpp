#include "Loading/EvacContinueWatch.h"

#include "Input/Events.h"
#include "InputCoreTypes.h"

bool FEvacContinueWatch::HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& Event)
{
	const FKey Key = Event.GetKey();
	const bool bContinueKey = Key == EKeys::Enter || Key == EKeys::SpaceBar || Key == EKeys::Gamepad_FaceButton_Bottom;
	bPressed |= bAsked && bContinueKey && !Event.IsRepeat();
	return true;
}

bool FEvacContinueWatch::HandleMouseButtonDownEvent(FSlateApplication& SlateApp, const FPointerEvent& Event)
{
	bPressed |= bAsked;
	return true;
}

bool FEvacContinueWatch::HandleMouseButtonDoubleClickEvent(FSlateApplication& SlateApp, const FPointerEvent& Event)
{
	// Slate reports the second of two quick presses here and not as a press.
	bPressed |= bAsked;
	return true;
}

bool FEvacContinueWatch::HandleMouseWheelOrGestureEvent(FSlateApplication& SlateApp, const FPointerEvent& WheelEvent,
	const FPointerEvent* GestureEvent)
{
	return true;
}

bool FEvacContinueWatch::HandleAnalogInputEvent(FSlateApplication& SlateApp, const FAnalogInputEvent& Event)
{
	return true;
}
