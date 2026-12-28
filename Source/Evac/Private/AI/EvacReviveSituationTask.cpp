#include "AI/EvacReviveSituationTask.h"

#include "AI/EvacAIAgent.h"
#include "AI/EvacBotController.h"
#include "AI/EvacBotDefinition.h"
#include "AI/EvacEnemyDefinition.h"
#include "Characters/EvacEnemyCharacter.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Combat/EvacHealthSet.h"
#include "Engine/World.h"
#include "Evac.h"
#include "Interaction/EvacInteractableComponent.h"
#include "StateTreeExecutionContext.h"

namespace
{
	const TCHAR* DescribeChoice(const EEvacReviveChoice Choice)
	{
		switch (Choice)
		{
		case EEvacReviveChoice::Fight:
			return TEXT("fights before lifting");
		case EEvacReviveChoice::Lift:
			return TEXT("goes to lift");
		case EEvacReviveChoice::LiftInLull:
			return TEXT("goes in a lull to lift");
		case EEvacReviveChoice::LiftAtRisk:
			// falls through
		default:
			return TEXT("goes under fire to lift");
		}
	}

	AEvacSurvivorCharacter* FindNearestFallen(const AEvacSurvivorCharacter* Bot, const float Range)
	{
		if (!IsValid(Bot))
		{
			return nullptr;
		}
		AEvacSurvivorCharacter* Fallen = nullptr;
		float FallenDistance = Range;
		for (AEvacSurvivorCharacter* Survivor : AEvacSurvivorCharacter::FindAll(Bot))
		{
			if (Survivor == Bot || !Survivor->IsDead())
			{
				continue;
			}
			const float Distance = FVector::Dist(Survivor->GetActorLocation(), Bot->GetActorLocation());
			if (Distance <= FallenDistance)
			{
				FallenDistance = Distance;
				Fallen = Survivor;
			}
		}
		return Fallen;
	}

	/**
	 * Counts the enemies that threaten the revive, and writes their number and the distance of the nearest one to OutSituation.
	 * Returns the nearest one, null for none.
	 */
	AEvacCharacter* CountThreats(const AEvacBotController* InController, const AEvacSurvivorCharacter* InBot,
		const AEvacSurvivorCharacter* InFallen, FEvacReviveSituation& OutSituation)
	{
		if (!IsValid(InController) || !IsValid(InBot) || !IsValid(InBot->GetBotDefinition()) || !IsValid(InFallen))
		{
			return nullptr;
		}
		const float ThreatDistance = InBot->GetBotDefinition()->ReviveThreatDistance;
		AEvacCharacter* NearestThreat = nullptr;
		for (AEvacEnemyCharacter* Enemy : AEvacEnemyCharacter::FindAll(InBot))
		{
			const UEvacEnemyDefinition* Type = Enemy->GetEnemyDefinition();
			if (!IsValid(Type) || Enemy->IsDead())
			{
				continue;
			}
			const AEvacAIController* EnemyController = Cast<AEvacAIController>(Enemy->GetController());
			const bool bSeesBot = IsValid(EnemyController) && EnemyController->GetTarget() == InBot && EnemyController->IsTargetVisible();
			const bool bSeenByBot = InController->GetTarget() == Enemy && InController->IsTargetVisible();
			const float Distance = FMath::Min(FVector::Dist(Enemy->GetActorLocation(), InBot->GetActorLocation()),
				FVector::Dist(Enemy->GetActorLocation(), InFallen->GetActorLocation()));
			if ((bSeesBot || bSeenByBot) && Distance <= FMath::Max(Type->AttackRange, ThreatDistance))
			{
				++OutSituation.Threats;
				if (Distance < OutSituation.NearestThreat)
				{
					OutSituation.NearestThreat = Distance;
					NearestThreat = Enemy;
				}
			}
		}
		return NearestThreat;
	}

	/**
	 * Fills in the rest of the situation once the threats are counted: the bot's choice, health, revive progress and waiting
	 * time.
	 */
	void Assess(const AEvacBotController* InController, const AEvacSurvivorCharacter* InBot,
		const AEvacSurvivorCharacter* InFallen, FEvacReviveSituationTaskInstanceData& OutMemory, FEvacReviveSituation& OutSituation)
	{
		if (!IsValid(InController) || !IsValid(InBot) || !IsValid(InFallen))
		{
			return;
		}
		const double Now = InBot->GetWorld()->GetTimeSeconds();
		if (OutSituation.Threats > 0)
		{
			OutMemory.LastThreatTime = Now;
		}
		OutSituation.SinceThreat = static_cast<float>(Now - OutMemory.LastThreatTime);

		const UEvacInteractableComponent* Spot = InFallen->GetReviveSpot();
		const bool bWasGoing = InController->GetLiftTarget() == InFallen;
		OutSituation.Doing = bWasGoing ? OutMemory.Choice : EEvacReviveChoice::Fight;
		OutSituation.bLifting = bWasGoing && IsValid(Spot) && Spot->GetCurrentUser() == InBot;
		if (!OutSituation.bLifting)
		{
			OutMemory.LiftingSince = -1.0;
		}
		else
		{
			OutMemory.LiftingSince = OutMemory.LiftingSince < 0.0 ? Now : OutMemory.LiftingSince;
			OutSituation.LiftLeft = Spot->GetHoldTimeFor(InBot) - static_cast<float>(Now - OutMemory.LiftingSince);
		}
		const UEvacHealthSet* Health = InBot->GetHealthSet();
		OutSituation.HealthShare = IsValid(Health) ? Health->GetHealth() / FMath::Max(1.f, Health->GetMaxHealth()) : 1.f;
		OutSituation.SinceHurt = static_cast<float>(Now - InController->GetLastHurtTime());
		if (!bWasGoing && OutMemory.HoldingBackSince < 0.0)
		{
			OutMemory.HoldingBackSince = Now;
		}
		OutSituation.HeldBack = bWasGoing ? 0.f : static_cast<float>(Now - OutMemory.HoldingBackSince);
	}

	/**
	 * Makes a bot that is holding back target the threat if it has no target, or if the threat is within ReviveCloseDistance and
	 * its target is not. ThreatDistance is from the threat to the bot or to the fallen teammate, whichever is less.
	 */
	void TurnOnThreat(AEvacBotController* Controller, const AEvacSurvivorCharacter* Bot, AEvacCharacter* Threat, const float ThreatDistance)
	{
		const UEvacBotDefinition* Definition = IsValid(Bot) ? Bot->GetBotDefinition() : nullptr;
		if (!IsValid(Definition) || !IsValid(Controller) || !IsValid(Threat) || Controller->GetTarget() == Threat)
		{
			return;
		}
		const AActor* Current = Controller->GetTarget();
		const bool bTargetClose = IsValid(Current)
			&& FVector::Dist(Current->GetActorLocation(), Bot->GetActorLocation()) <= Definition->ReviveCloseDistance;
		const bool bThreatCloser = ThreatDistance <= Definition->ReviveCloseDistance && !bTargetClose;
		if (!IsValid(Current) || bThreatCloser)
		{
			Controller->TurnOn(Threat);
		}
	}
}

EStateTreeRunStatus FEvacReviveSituationTask::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	constexpr double ReviveCheckInterval = 0.1;
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	const FEvacAIAgent Agent(Data.AIController);
	AEvacBotController* Controller = Agent.GetBotController();
	const UEvacBotDefinition* Definition = Agent.IsValid() ? Cast<UEvacBotDefinition>(Agent.Definition) : nullptr;
	if (!IsValid(Controller) || !IsValid(Definition))
	{
		return EStateTreeRunStatus::Running;
	}
	const AEvacSurvivorCharacter* Bot = Agent.GetBot();
	const double Now = Bot->GetWorld()->GetTimeSeconds();
	if (Now < Data.NextCheck)
	{
		return EStateTreeRunStatus::Running;
	}
	Data.NextCheck = Now + ReviveCheckInterval;

	AEvacSurvivorCharacter* Fallen = FindNearestFallen(Bot, Definition->ReviveRange);
	if (!IsValid(Fallen))
	{
		Controller->SetLiftTarget(nullptr);
		Data.ForgetFallen();
		return EStateTreeRunStatus::Running;
	}

	FEvacReviveSituation Situation;
	AEvacCharacter* NearestThreat = CountThreats(Controller, Bot, Fallen, Situation);
	const bool bWasGoing = Controller->GetLiftTarget() == Fallen;
	Assess(Controller, Bot, Fallen, Data, Situation);
	Data.Choice = FEvacReviveRules::Choose(Situation, Definition);
	const bool bGoes = Data.Choice != EEvacReviveChoice::Fight;
	if (bGoes != bWasGoing || (!bGoes && Situation.HeldBack <= 0.f))
	{
		UE_LOG(LogEvac, Display,
			TEXT("EVAC_REVIVE %s: %s %s, %d threats, nearest %s %.0f cm, health %.2f, hurt %.1f s ago, held back %.1f s%s"),
			*Bot->GetName(), DescribeChoice(Data.Choice), *Fallen->GetName(), Situation.Threats, *GetNameSafe(NearestThreat),
			IsValid(NearestThreat) ? Situation.NearestThreat : -1.f, Situation.HealthShare, Situation.SinceHurt, Situation.HeldBack,
			Situation.bLifting ? TEXT(", was lifting") : TEXT(""));
	}
	Controller->SetLiftTarget(bGoes ? Fallen : nullptr);
	if (bGoes)
	{
		Data.HoldingBackSince = -1.0;
		return EStateTreeRunStatus::Running;
	}
	if (bWasGoing)
	{
		// The revive was called off: the wait before a revive at risk starts over.
		Data.HoldingBackSince = Now;
	}
	TurnOnThreat(Controller, Bot, NearestThreat, Situation.NearestThreat);
	return EStateTreeRunStatus::Running;
}

void FEvacReviveSituationTask::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	const FEvacAIAgent Agent(Context.GetInstanceData(*this).AIController);
	if (AEvacBotController* Controller = Agent.GetBotController())
	{
		Controller->SetLiftTarget(nullptr);
	}
}
