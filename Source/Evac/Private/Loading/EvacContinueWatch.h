#pragma once

#include "CoreMinimal.h"
#include "Framework/Application/IInputProcessor.h"

class FSlateApplication;
class ICursor;
struct FAnalogInputEvent;
struct FKeyEvent;
struct FPointerEvent;

/**
 * Consumes the keys, the clicks and the wheel while the loading screen is up, so none of them reaches the game behind it. After
 * Ask, waits for the player to continue with Enter, Space, gamepad A, a click or a touch.
 */
class FEvacContinueWatch final : public IInputProcessor
{
public:
	/** Starts listening. Earlier presses do not count. */
	void Ask()
	{
		bAsked = true;
	}

	/** Returns whether the player has responded since Ask. */
	bool IsPressed() const
	{
		return bPressed;
	}

	//~ Begin IInputProcessor interface
	virtual void Tick(const float DeltaTime, FSlateApplication& SlateApp, const TSharedRef<ICursor> Cursor) override
	{
	}
	virtual const TCHAR* GetDebugName() const override
	{
		return TEXT("EvacContinueWatch");
	}
	virtual bool HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& Event) override;
	virtual bool HandleMouseButtonDownEvent(FSlateApplication& SlateApp, const FPointerEvent& Event) override;
	virtual bool HandleMouseButtonDoubleClickEvent(FSlateApplication& SlateApp, const FPointerEvent& Event) override;
	virtual bool HandleMouseWheelOrGestureEvent(FSlateApplication& SlateApp, const FPointerEvent& WheelEvent,
		const FPointerEvent* GestureEvent) override;
	virtual bool HandleAnalogInputEvent(FSlateApplication& SlateApp, const FAnalogInputEvent& Event) override;
	//~ End IInputProcessor interface

private:
	bool bAsked = false;
	bool bPressed = false;
};
