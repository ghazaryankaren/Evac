#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "EvacPeekComponent.generated.h"

class UEnvQuery;
struct FEnvQueryResult;

/**
 * Tells the HUD on which sides leaning out would help the local player. While the player aims, an EQS query runs a few times a
 * second and returns the sides worth leaning to. Active only while the local player controls the survivor, on clients too, which
 * needs bInstantiateAISystemOnClient in DefaultEngine.ini.
 */
UCLASS(ClassGroup = (Evac))
class UEvacPeekComponent final : public UActorComponent
{
	GENERATED_BODY()

public:
	UEvacPeekComponent();

	virtual void Activate(const bool bReset = false) override;
	virtual void Deactivate() override;
	virtual void TickComponent(const float DeltaTime, const ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Whether leaning to that side would reveal anything: -1 for left, 1 for right. */
	bool IsUseful(const int32 Side) const
	{
		return Side < 0 ? bUseful[0] : bUseful[1];
	}

private:
	void OnPeekQueryFinished(const TSharedPtr<FEnvQueryResult> Result);

	/** Stops offering both sides. */
	void Clear();

	/** A time long past, for a side that the query has not returned yet. */
	static constexpr double NeverSeen = -100.0;

	/** Returns the points worth leaning to. Without it no side is offered. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Peek")
	TObjectPtr<UEnvQuery> Query;

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Peek", meta = (ClampMin = "0.02", Units = "s"))
	float Interval = 0.15f;

	/**
	 * A side stays offered this long after the query last returned it, so that the hint does not flicker at the edge of cover.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Peek", meta = (ClampMin = "0", Units = "s"))
	float HoldTime = 0.35f;

	/** Whether a side is offered: left, then right. */
	bool bUseful[2] = { false, false };

	/** World time when the query last returned a side, s: left, then right. */
	double SeenAt[2] = { NeverSeen, NeverSeen };

	/** World time when the next query may run, s. */
	double NextQuery = 0.0;

	/** The query in progress, INDEX_NONE for none. */
	int32 QueryId = INDEX_NONE;
};
