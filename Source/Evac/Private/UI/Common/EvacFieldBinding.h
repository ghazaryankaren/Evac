#pragma once

#include "CoreMinimal.h"
#include "FieldNotificationId.h"
#include "INotifyFieldValueChanged.h"
#include "MVVMViewModelBase.h"

namespace UE::Evac::Fields
{
	/** A field of a view model and the function that updates the part of the widget showing it. */
	template <typename WidgetType>
	using TPart = TPair<UE::FieldNotification::FFieldId, void (WidgetType::*)()>;

	/**
	 * Calls each function whenever its field changes, until RemoveAllFieldValueChangedDelegates(Widget). The functions are not
	 * called for the current values. Does nothing without a model.
	 */
	template <typename WidgetType>
	void Bind(UMVVMViewModelBase* Model, WidgetType* Widget, const TArray<TPart<WidgetType>>& Parts)
	{
		using FFieldDelegate = INotifyFieldValueChanged::FFieldValueChangedDelegate;
		using FFieldId = UE::FieldNotification::FFieldId;
		if (!IsValid(Model) || !IsValid(Widget))
		{
			return;
		}
		for (const TPart<WidgetType>& Part : Parts)
		{
			const FFieldDelegate Delegate = FFieldDelegate::CreateWeakLambda(Widget, [Widget, Refresh = Part.Value](UObject*, FFieldId)
			{
				(Widget->*Refresh)();
			});
			Model->AddFieldValueChangedDelegate(Part.Key, Delegate);
		}
	}
}
