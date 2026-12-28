#include "AI/EvacReviveRules.h"

#include "AI/EvacBotDefinition.h"

EEvacReviveChoice FEvacReviveRules::Choose(const FEvacReviveSituation& Now, const UEvacBotDefinition* Bot)
{
	if (!IsValid(Bot))
	{
		return Now.Doing;
	}
	const bool bGoing = Now.Doing != EEvacReviveChoice::Fight;
	if (Now.Threats <= 0)
	{
		if (bGoing)
		{
			return Now.Doing;
		}
		return Now.SinceThreat >= ClearTime ? EEvacReviveChoice::Lift : EEvacReviveChoice::Fight;
	}
	const bool bUnderFire = Now.SinceHurt < UnderFireTime;
	const bool bThreatClose = Now.NearestThreat <= Bot->ReviveCloseDistance;

	if (bGoing)
	{
		if (Now.bLifting && Now.LiftLeft <= FinishTime)
		{
			return Now.Doing;
		}
		const bool bBeaten = bUnderFire && bThreatClose;
		const bool bWeak = bUnderFire && Now.HealthShare < Bot->ReviveAbortHealth;
		// On the way, an enemy has shown up where there was none, or the lull is over. Once the revive has started, the bot
		// carries on.
		const bool bSurprised = !Now.bLifting
			&& (Now.Doing == EEvacReviveChoice::Lift || (Now.Doing == EEvacReviveChoice::LiftInLull && bUnderFire));
		const bool bCallOff = bBeaten || bWeak || bSurprised;
		return bCallOff ? EEvacReviveChoice::Fight : Now.Doing;
	}

	// The wait is limited: an enemy the bot cannot get rid of, such as one behind a fence, would leave the player down for good.
	const bool bWaitedEnough = Now.HeldBack >= Bot->ReviveMaxWait && Now.HealthShare >= Bot->ReviveRiskHealth;
	if (bWaitedEnough && !(bUnderFire && bThreatClose))
	{
		return EEvacReviveChoice::LiftAtRisk;
	}
	// The lull counts from when the bot started holding back: at the moment of the fall, nobody may have shot at it yet.
	const bool bQuiet = FMath::Min(Now.SinceHurt, Now.HeldBack) >= Bot->ReviveLullTime;
	const bool bLull = bQuiet && !bThreatClose;
	return bLull ? EEvacReviveChoice::LiftInLull : EEvacReviveChoice::Fight;
}
