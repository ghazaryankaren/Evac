#include "Combat/EvacBloodSubsystem.h"

#include "Components/DecalComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

UEvacBloodSubsystem* UEvacBloodSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull);
	return UWorld::GetSubsystem<UEvacBloodSubsystem>(World);
}

void UEvacBloodSubsystem::MakeRoom(const int32 MaxStains)
{
	Stains.RemoveAll([](const TWeakObjectPtr<UDecalComponent>& Stain)
	{
		return !Stain.IsValid();
	});
	while (Stains.Num() > 0 && Stains.Num() >= MaxStains)
	{
		UDecalComponent* Oldest = Stains[0].Get();
		Stains.RemoveAt(0);
		Oldest->DestroyComponent();
	}
}

void UEvacBloodSubsystem::Add(UDecalComponent* Stain)
{
	if (IsValid(Stain))
	{
		Stains.Add(Stain);
	}
}
