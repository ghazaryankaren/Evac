#include "Camera/EvacPeekComponent.h"

#include "Characters/EvacSurvivorCharacter.h"
#include "Engine/World.h"
#include "EnvironmentQuery/EnvQuery.h"
#include "EnvironmentQuery/EnvQueryManager.h"

UEvacPeekComponent::UEvacPeekComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	bAutoActivate = false;
}

void UEvacPeekComponent::Activate(const bool bReset /*= false*/)
{
	Super::Activate(bReset);
	ensureMsgf(IsValid(Query), TEXT("%s: no peek query is set, the HUD never offers to lean out"), *GetNameSafe(GetOwner()));
}

void UEvacPeekComponent::Deactivate()
{
	Clear();
	Super::Deactivate();
}

void UEvacPeekComponent::Clear()
{
	for (int32 Side = 0; Side < 2; ++Side)
	{
		bUseful[Side] = false;
		SeenAt[Side] = NeverSeen;
	}
}

void UEvacPeekComponent::TickComponent(const float DeltaTime, const ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	AEvacSurvivorCharacter* Who = CastChecked<AEvacSurvivorCharacter>(GetOwner());
	const bool bAsks = IsValid(Query)
		&& Who->IsAimingDownSights()
		&& !Who->IsDead()
		&& !Who->IsInVehicle();
	if (!bAsks)
	{
		Clear();
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	for (int32 Side = 0; Side < 2; ++Side)
	{
		bUseful[Side] = Now - SeenAt[Side] <= HoldTime;
	}
	// Only query for a character who stands straight: one who is leaning already sees past the cover.
	if (QueryId == INDEX_NONE && Now >= NextQuery && Who->GetLean() == 0)
	{
		NextQuery = Now + Interval;
		FEnvQueryRequest Request(Query, Who);
		QueryId = Request.Execute(EEnvQueryRunMode::AllMatching,
			FQueryFinishedSignature::CreateUObject(this, &UEvacPeekComponent::OnPeekQueryFinished));
	}
}

void UEvacPeekComponent::OnPeekQueryFinished(const TSharedPtr<FEnvQueryResult> Result)
{
	QueryId = INDEX_NONE;
	const AEvacSurvivorCharacter* Who = CastChecked<AEvacSurvivorCharacter>(GetOwner());
	if (!Result.IsValid() || !Result->IsSuccessful())
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	const FVector Right = FRotator(0.f, Who->GetBaseAimRotation().Yaw, 0.f).RotateVector(FVector::RightVector);
	for (int32 Index = 0; Index < Result->Items.Num(); ++Index)
	{
		const double Aside = FVector::DotProduct(Result->GetItemAsLocation(Index) - Who->GetActorLocation(), Right);
		SeenAt[Aside < 0.0 ? 0 : 1] = Now;
	}
}
