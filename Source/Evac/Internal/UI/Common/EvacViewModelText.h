#pragma once

#include "CoreMinimal.h"
#include "FieldNotificationId.h"
#include "MVVMViewModelBase.h"

namespace UE::Evac::ViewModel
{
	/**
	 * Sets a text field of a view model and notifies its listeners, unless the new text reads the same as the old one. The
	 * engine's own setter compares only the identity of the texts, so a text formatted every frame would count as a change every
	 * frame.
	 */
	inline void SetText(UMVVMViewModelBase* InViewModel, FText& OutField, const FText& InText,
		const UE::FieldNotification::FFieldId InFieldId)
	{
		if (!IsValid(InViewModel) || OutField.IdenticalTo(InText) || OutField.EqualTo(InText))
		{
			return;
		}
		OutField = InText;
		InViewModel->BroadcastFieldValueChanged(InFieldId);
	}
}
