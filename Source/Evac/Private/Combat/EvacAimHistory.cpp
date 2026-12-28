#include "Combat/EvacAimHistory.h"

#include "Characters/EvacCharacter.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"

FEvacAimHistory::FSample FEvacAimHistory::MakeSample(const AEvacCharacter* Shooter)
{
	FSample Sample;
	if (!IsValid(Shooter))
	{
		return Sample;
	}
	const AController* Controller = Shooter->GetController();
	Sample.Eye = Shooter->GetPawnViewLocation();
	Sample.Shoulder = Shooter->GetShotOrigin();
	Sample.Direction = IsValid(Controller) ? Controller->GetControlRotation().Vector() : Shooter->GetActorForwardVector();
	Sample.Time = Shooter->GetWorld()->GetTimeSeconds();
	return Sample;
}

void FEvacAimHistory::Add(const FSample& Sample)
{
	Samples.RemoveAll([&Sample](const FSample& Old)
	{
		return Sample.Time - Old.Time > KeptSeconds;
	});
	Samples.Add(Sample);
}

TConstArrayView<FEvacAimHistory::FSample> FEvacAimHistory::GetRecent(const double Now) const
{
	const int32 First = Samples.IndexOfByPredicate([Now](const FSample& Sample)
	{
		return Now - Sample.Time <= KeptSeconds;
	});
	return First == INDEX_NONE ? TConstArrayView<FSample>() : MakeArrayView(Samples).RightChop(First);
}
