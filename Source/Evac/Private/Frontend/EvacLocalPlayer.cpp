#include "Frontend/EvacLocalPlayer.h"

#include "Settings/EvacUserSettings.h"

FString UEvacLocalPlayer::GetNickname() const
{
	const UEvacUserSettings* Settings = UEvacUserSettings::Get();
	const FString Typed = IsValid(Settings) ? Settings->GetPlayerName() : FString();
	const FString Name = UEvacUserSettings::CleanPlayerName(NameForThisRun.IsEmpty() ? Typed : NameForThisRun);
	return Name.IsEmpty() ? UEvacUserSettings::GetDefaultPlayerName() : Name;
}
