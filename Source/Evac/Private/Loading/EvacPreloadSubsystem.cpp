#include "Loading/EvacPreloadSubsystem.h"

#include "Audio/EvacAudioSettings.h"
#include "Combat/EvacEffectsSettings.h"
#include "Engine/AssetManager.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/StreamableManager.h"
#include "Engine/World.h"
#include "Evac.h"
#include "Particles/ParticleSystem.h"
#include "UI/Common/EvacUISettings.h"
#include "UObject/UnrealType.h"

namespace EvacPreload
{
	/** Property is where the settings name the asset. */
	void AddPath(const FSoftObjectPtr& Asset, const FProperty& Property, TArray<FSoftObjectPath>& OutPaths)
	{
		const FSoftObjectPath Path = Asset.ToSoftObjectPath();
		if (Path.IsNull())
		{
			UE_LOG(LogEvac, Warning, TEXT("Preload: %s names no asset"), *Property.GetPathName());
			return;
		}
		OutPaths.AddUnique(Path);
	}

	/**
	 * Adds every asset that a settings object references in its own properties, alone or in a list, so a new entry there needs no
	 * change here.
	 */
	void AddNamedAssets(const UObject* Settings, TArray<FSoftObjectPath>& OutPaths)
	{
		if (!IsValid(Settings))
		{
			return;
		}
		for (TFieldIterator<FProperty> It(Settings->GetClass(), EFieldIteratorFlags::ExcludeSuper); It; ++It)
		{
			if (const FSoftObjectProperty* Single = CastField<FSoftObjectProperty>(*It))
			{
				AddPath(Single->GetPropertyValue_InContainer(Settings), *Single, OutPaths);
				continue;
			}
			const FArrayProperty* List = CastField<FArrayProperty>(*It);
			const FSoftObjectProperty* Entry = List != nullptr ? CastField<FSoftObjectProperty>(List->Inner) : nullptr;
			if (Entry == nullptr)
			{
				continue;
			}
			FScriptArrayHelper_InContainer Entries(List, Settings);
			for (int32 Index = 0; Index < Entries.Num(); ++Index)
			{
				AddPath(Entry->GetPropertyValue(Entries.GetRawPtr(Index)), *List, OutPaths);
			}
		}
	}
}

void UEvacPreloadSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	if (IsRunningCommandlet() || GetGameInstance()->IsDedicatedServerInstance())
	{
		return;
	}
	TArray<FSoftObjectPath> Paths;
	EvacPreload::AddNamedAssets(GetDefault<UEvacUISettings>(), Paths);
	EvacPreload::AddNamedAssets(GetDefault<UEvacAudioSettings>(), Paths);
	EvacPreload::AddNamedAssets(GetDefault<UEvacEffectsSettings>(), Paths);
	if (Paths.IsEmpty())
	{
		return;
	}
	UE_LOG(LogEvac, Log, TEXT("Preload: %d widgets, sounds and effects asked for"), Paths.Num());
	Handle = UAssetManager::GetStreamableManager().RequestAsyncLoad(MoveTemp(Paths),
		FStreamableDelegate::CreateUObject(this, &UEvacPreloadSubsystem::OnLoaded), FStreamableManager::AsyncLoadHighPriority);
}

void UEvacPreloadSubsystem::Deinitialize()
{
	Waiting.Empty();
	if (Handle.IsValid())
	{
		Handle->CancelHandle();
		Handle.Reset();
	}
	Super::Deinitialize();
}

UEvacPreloadSubsystem* UEvacPreloadSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull);
	return IsValid(World) ? UGameInstance::GetSubsystem<UEvacPreloadSubsystem>(World->GetGameInstance()) : nullptr;
}

void UEvacPreloadSubsystem::CallWhenLoaded(const UObject* WorldContext, const FSimpleDelegate& Delegate)
{
	UEvacPreloadSubsystem* Preload = Get(WorldContext);
	const bool bLoading = IsValid(Preload) && Preload->Handle.IsValid() && Preload->Handle->IsLoadingInProgress();
	if (bLoading)
	{
		Preload->Waiting.Add(Delegate);
	}
	else
	{
		Delegate.ExecuteIfBound();
	}
}

void UEvacPreloadSubsystem::OnLoaded()
{
	// Requested once per asset, and not at all where the engine does not precache pipeline states (the editor, no rendering).
	int32 Effects = 0;
	for (const TSoftObjectPtr<UFXSystemAsset>& Effect : GetDefault<UEvacEffectsSettings>()->FightEffects)
	{
		if (UFXSystemAsset* Loaded = Effect.Get())
		{
			Loaded->PrecacheAssetPSOs();
			++Effects;
		}
	}
	UE_LOG(LogEvac, Log, TEXT("Preload: done, %d waited for it, pipeline states asked for %d effects"), Waiting.Num(), Effects);
	// Moved out first, because the list may be emptied while they run (Deinitialize).
	const TArray<FSimpleDelegate> Asked = MoveTemp(Waiting);
	Waiting.Reset();
	for (const FSimpleDelegate& Delegate : Asked)
	{
		Delegate.ExecuteIfBound();
	}
}
