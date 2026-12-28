#include "UI/Game/EvacResultsColumns.h"

#include "Characters/EvacSurvivorCharacter.h"
#include "Characters/EvacSurvivorDefinition.h"
#include "GameFramework/PlayerState.h"

TArray<FEvacResultsColumn> FEvacResultsColumns::Make(const TArray<AEvacSurvivorCharacter*>& Survivors, const AEvacSurvivorCharacter* Own)
{
	TArray<FEvacResultsColumn> Columns;
	for (const AEvacSurvivorCharacter* Survivor : Survivors)
	{
		Columns.Add(MakeColumn(Survivor, Own));
	}
	PutOwnFirst(Columns);
	return Columns;
}

int32 FEvacResultsColumns::GetAccuracyPercent(const FEvacSurvivorStats& Stats)
{
	return Stats.ShotsFired > 0 ? FMath::RoundToInt(Stats.GetAccuracy() * 100.f) : INDEX_NONE;
}

void FEvacResultsColumns::PutOwnFirst(TArray<FEvacResultsColumn>& Columns)
{
	Columns.StableSort([](const FEvacResultsColumn& A, const FEvacResultsColumn& B)
	{
		return A.bOwn && !B.bOwn;
	});
}

FEvacResultsColumn FEvacResultsColumns::MakeColumn(const AEvacSurvivorCharacter* Survivor, const AEvacSurvivorCharacter* Own)
{
	FEvacResultsColumn Column;
	if (!IsValid(Survivor))
	{
		return Column;
	}
	const UEvacSurvivorDefinition* Definition = Survivor->GetSurvivor();
	const FEvacSurvivorStats& Stats = Survivor->GetStats();
	const APlayerState* Player = Survivor->GetPlayerState();
	Column.SurvivorName = IsValid(Definition) ? Definition->DisplayName : FText::FromString(Survivor->GetName());
	Column.Portrait = IsValid(Definition) ? Definition->Portrait.Get() : nullptr;
	Column.bBot = Survivor->IsBot();
	Column.bOwn = Survivor == Own;
	const bool bNamedPlayer = IsValid(Player) && !Column.bBot;
	Column.PlayerName = bNamedPlayer ? FText::FromString(Player->GetPlayerName()) : FText::GetEmpty();
	Column.Kills = Stats.Kills;
	Column.Lifts = Stats.Lifts;
	Column.Falls = Stats.Falls;
	Column.Accuracy = GetAccuracyPercent(Stats);
	return Column;
}
