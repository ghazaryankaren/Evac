#include "Tests/Network/EvacNetworkTest.h"

#if WITH_EDITOR
#if ENABLE_PIE_NETWORK_TEST

#include "AbilitySystemComponent.h"
#include "AI/EvacAIController.h"
#include "AI/EvacEnemyDefinition.h"
#include "Characters/EvacEnemyCharacter.h"
#include "EvacGameplayTags.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISense_Hearing.h"
#include "Perception/AISense_Sight.h"

namespace EvacEnemyTreeNetworkTests
{
	const TCHAR* const GunnerPath = TEXT("/Game/Evac/AI/DA_Enemy_Gunner.DA_Enemy_Gunner");

	/** Offset from the host's survivor, cm. */
	const FVector EnemyOffset(1500.0, 0.0, 0.0);
	const FVector2D NearerOffset(700.0, 0.0);

	/** Where the gunner believes the host to be, as an offset from the host, cm. */
	const FVector WrongOffset(0.0, 1000.0, 0.0);

	/** A group as it comes out of one spawn point: shoulder to shoulder, cm. */
	constexpr int32 GroupSize = 5;
	constexpr double GroupStep = 90.0;

	/** Closer than this two gunners count as standing together, cm. */
	constexpr double Apart = 200.0;
}

/** The gunner's StateTree leaves a state only on events that its controller sends, so every one of them has to arrive. */
TEST_CLASS_WITH_BASE_AND_FLAGS(EnemyTree, TEXT("EvacNet"), TEvacNetworkTest, NetworkTestContext)
{
	TStrongObjectPtr<UClass> EnemyClass;
	TStrongObjectPtr<UEvacEnemyDefinition> Gunner;
	TWeakObjectPtr<AEvacAIController> Brain;
	TArray<TWeakObjectPtr<AEvacAIController>> Group;

	BEFORE_EACH()
	{
		TEvacNetworkTest::Setup();
		EnemyClass.Reset(LoadClass<AEvacEnemyCharacter>(nullptr, EnemyClassPath));
		Gunner.Reset(LoadObject<UEvacEnemyDefinition>(nullptr, EvacEnemyTreeNetworkTests::GunnerPath));
		ASSERT_THAT(IsNotNull(EnemyClass.Get()));
		ASSERT_THAT(IsNotNull(Gunner.Get()));
	}

	TEST_METHOD(GunnerFollowsItsKnowledge)
	{
		FindSurvivors();
		Network
			.ThenServer(TEXT("A gunner that neither sees nor hears"), [this](FState& State)
			{
				SpawnSenselessGunner(State.World);
			})
			.UntilServer(TEXT("It patrols"), [this](FState& State)
			{
				return IsIn(TEXT("Patrol"));
			})
			.ThenServer(TEXT("An alarm about nobody in particular"), [this](FState& State)
			{
				Brain->HearAlarm(nullptr, ServerHost->GetActorLocation());
			})
			.UntilServer(TEXT("It searches"), [this](FState& State)
			{
				return IsIn(TEXT("Search"));
			})
			.ThenServer(TEXT("An alarm about the host"), [this](FState& State)
			{
				Brain->HearAlarm(ServerHost.Get(), ServerHost->GetActorLocation());
			})
			.UntilServer(TEXT("It fights"), [this](FState& State)
			{
				return IsIn(TEXT("Combat"));
			})
			.ThenServer(TEXT("It lets the host go"), [this](FState& State)
			{
				Brain->StandDown();
			})
			.UntilServer(TEXT("It patrols again"), [this](FState& State)
			{
				return IsIn(TEXT("Patrol"));
			})
			.ThenServer(TEXT("Another alarm about the host"), [this](FState& State)
			{
				Brain->HearAlarm(ServerHost.Get(), ServerHost->GetActorLocation());
			})
			.UntilServer(TEXT("It fights straight from the patrol"), [this](FState& State)
			{
				return IsIn(TEXT("Combat"));
			});
	}

	/** Perception reports those who came into sight in one frame one by one, in no particular order. */
	TEST_METHOD(NearestInSightBecomesTarget)
	{
		FindSurvivors();
		Network
			.ThenServer(TEXT("A gunner sees the host and, nearer to it, the guest"), [this](FState& State)
			{
				MeetBothAtOnce(State.World);
			})
			.ThenServer(TEXT("It goes for the guest"), [this](FState& State)
			{
				ASSERT_THAT(IsTrue(Brain->GetTarget() == ServerGuest.Get(), TEXT("The gunner goes for the farther survivor")));
			});
	}

	/** The view cone follows the focus, so a focus on a hidden target would track it through walls. */
	TEST_METHOD(GunnerLooksWhereItLostTarget)
	{
		FindSurvivors();
		Network
			.ThenServer(TEXT("A gunner that sees nobody hears of the host in the wrong place"), [this](FState& State)
			{
				SpawnSenselessGunner(State.World);
				Brain->HearAlarm(ServerHost.Get(), ServerHost->GetActorLocation() + EvacEnemyTreeNetworkTests::WrongOffset);
			})
			.UntilServer(TEXT("It fights"), [this](FState& State)
			{
				return HasSettled(State, IsIn(TEXT("Combat")));
			})
			.ThenServer(TEXT("It looks at that place and not at the host"), [this](FState& State)
			{
				CheckLooksAtLastKnownPlace();
			})
			.ThenServer(TEXT("Once it sees the host, it looks at them"), [this](FState& State)
			{
				SeeInOneFrame({ ServerHost.Get() });
				ASSERT_THAT(IsTrue(Brain->GetFocusActor() == ServerHost.Get(), TEXT("The gunner does not face the target in sight")));
			});
	}

	/** They all want the same best place, so without knowing about each other they gather in one spot. */
	TEST_METHOD(GunnersSpreadOut)
	{
		FindSurvivors();
		Network
			.ThenServer(TEXT("A tight group of gunners attacks the host"), [this](FState& State)
			{
				for (AEvacSurvivorCharacter* Survivor : { ServerHost.Get(), ServerGuest.Get() })
				{
					Survivor->GetAbilitySystemComponent()->AddLooseGameplayTag(UE::Evac::GameplayTags::State_Invulnerable);
				}
				SpawnGroup(State.World);
			})
			.UntilServer(TEXT("Every gunner fights from a place of its own"), [this](FState& State)
			{
				return HasSettled(State, DoGunnersStandApart());
			});
	}

	void CheckLooksAtLastKnownPlace()
	{
		ASSERT_THAT(IsNull(Brain->GetFocusActor(), TEXT("The gunner tracks a target that it does not see")));
		ASSERT_THAT(IsTrue(Brain->GetFocalPoint().Equals(Brain->GetLastKnownTargetLocation()), TEXT("It looks elsewhere")));
	}

	void MeetBothAtOnce(UWorld* World)
	{
		SpawnSenselessGunner(World);
		PlaceAt(ServerGuest.Get(), FVector2D(ServerHost->GetActorLocation()) + EvacEnemyTreeNetworkTests::NearerOffset);
		SeeInOneFrame({ ServerHost.Get(), ServerGuest.Get() });
	}

	/** Reports them as the sense of sight does, in the order given. */
	void SeeInOneFrame(const TArray<AEvacSurvivorCharacter*>& Survivors)
	{
		constexpr float Strength = 1.f;
		UAIPerceptionComponent* Perception = Brain->GetPerceptionComponent();
		const FVector Eyes = Brain->GetPawn()->GetPawnViewLocation();
		for (AEvacSurvivorCharacter* Survivor : Survivors)
		{
			Perception->RegisterStimulus(Survivor,
				FAIStimulus(*GetDefault<UAISense_Sight>(), Strength, Survivor->GetActorLocation(), Eyes));
		}
		Perception->ProcessStimuli();
	}

	void SpawnSenselessGunner(UWorld* World)
	{
		Brain = SpawnGunner(World, ServerHost->GetActorLocation() + EvacEnemyTreeNetworkTests::EnemyOffset);
		ASSERT_THAT(IsTrue(Brain.IsValid(), TEXT("The gunner has no controller")));
		Brain->GetPerceptionComponent()->SetSenseEnabled(UAISense_Sight::StaticClass(), false);
		Brain->GetPerceptionComponent()->SetSenseEnabled(UAISense_Hearing::StaticClass(), false);
	}

	void SpawnGroup(UWorld* World)
	{
		for (int32 Index = 0; Index < EvacEnemyTreeNetworkTests::GroupSize; ++Index)
		{
			const FVector Aside(0.0, Index * EvacEnemyTreeNetworkTests::GroupStep, 0.0);
			AEvacAIController* Gunman =
				SpawnGunner(World, ServerHost->GetActorLocation() + EvacEnemyTreeNetworkTests::EnemyOffset + Aside);
			ASSERT_THAT(IsNotNull(Gunman, TEXT("A gunner has no controller")));
			Gunman->HearAlarm(ServerHost.Get(), ServerHost->GetActorLocation());
			Group.Add(Gunman);
		}
	}

	bool DoGunnersStandApart() const
	{
		for (int32 Index = 0; Index < Group.Num(); ++Index)
		{
			for (int32 Other = Index + 1; Other < Group.Num(); ++Other)
			{
				const APawn* First = Group[Index].IsValid() ? Group[Index]->GetPawn() : nullptr;
				const APawn* Second = Group[Other].IsValid() ? Group[Other]->GetPawn() : nullptr;
				if (!IsValid(First)
					|| !IsValid(Second)
					|| FVector::Dist2D(First->GetActorLocation(), Second->GetActorLocation()) < EvacEnemyTreeNetworkTests::Apart)
				{
					return false;
				}
			}
		}
		return Group.Num() == EvacEnemyTreeNetworkTests::GroupSize;
	}

	/** Spawned the same way as a wave spawns its enemies. Returns its controller, null if it has none. */
	AEvacAIController* SpawnGunner(UWorld* World, const FVector& Location)
	{
		const FTransform Spot(Location);
		FActorSpawnParameters SpawnParams;
		SpawnParams.bDeferConstruction = true;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		AEvacEnemyCharacter* Enemy = World->SpawnActor<AEvacEnemyCharacter>(EnemyClass.Get(), Spot, SpawnParams);
		if (!IsValid(Enemy))
		{
			return nullptr;
		}
		Enemy->SetEnemyDefinition(Gunner.Get());
		Enemy->FinishSpawning(Spot);
		return Cast<AEvacAIController>(Enemy->GetController());
	}

	bool IsIn(const TCHAR* StateName) const
	{
		return Brain.IsValid() && Brain->GetActiveBehavior().Contains(StateName);
	}
};

#endif
#endif
