#include "Tests/Network/EvacNetworkTest.h"

#if WITH_EDITOR
#if ENABLE_PIE_NETWORK_TEST

#include "Characters/EvacSurvivorCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Interaction/EvacInteractableComponent.h"
#include "Interaction/EvacInteractionComponent.h"
#include "Interaction/EvacInteractionDefinition.h"
#include "UObject/StrongObjectPtr.h"
#include "World/EvacPushable.h"

namespace EvacPushableNetworkTests
{
	const TCHAR* const DumpsterPath = TEXT("/Game/Evac/Environment/BP_Dumpster.BP_Dumpster_C");

	/** An empty corner of the gym, cm. */
	const FVector2D Spot(-1500.0, 1500.0);

	/** From where the object was placed to the guest in its way, cm. */
	constexpr double GuestDistance = 300.0;

	/** Timeout, s: the host walks to the handle first. */
	constexpr double PushSeconds = 20.0;
}

/** A pushed object must not roll through a player. */
TEST_CLASS_WITH_BASE_AND_FLAGS(Pushable, TEXT("EvacNet"), TEvacNetworkTest, NetworkTestContext)
{
	TStrongObjectPtr<UClass> DumpsterClass;
	TWeakObjectPtr<AEvacPushable> Dumpster;

	BEFORE_EACH()
	{
		TEvacNetworkTest::Setup();
		DumpsterClass.Reset(LoadClass<AEvacPushable>(nullptr, EvacPushableNetworkTests::DumpsterPath));
		ASSERT_THAT(IsNotNull(DumpsterClass.Get()));
	}

	TEST_METHOD(PlayerInWayStopsPush)
	{
		FindSurvivors();
		Network
			.ThenServer(TEXT("The host pushes a dumpster toward the guest"), [this](FState& State)
			{
				PushTowardGuest(State.World);
			})
			.UntilServer(TEXT("It rolls"), [this](FState& State)
			{
				return Dumpster.IsValid() && Dumpster->GetShare() > 0.f;
			}, EvacPushableNetworkTests::PushSeconds)
			.UntilServer(TEXT("It stops, and the host lets go"), [this](FState& State)
			{
				return HasSettled(State, !IsValid(GetHandle()->GetCurrentUser()));
			}, EvacPushableNetworkTests::PushSeconds)
			.ThenServer(TEXT("In front of the guest"), [this](FState& State)
			{
				ASSERT_THAT(IsTrue(Dumpster->GetShare() < 1.f, TEXT("The dumpster rolled its whole way")));
				ASSERT_THAT(IsFalse(Dumpster->IsCovering(ServerGuest->GetActorLocation()), TEXT("The guest is inside the dumpster")));
			});
	}

	UEvacInteractableComponent* GetHandle() const
	{
		return Dumpster->FindComponentByClass<UEvacInteractableComponent>();
	}

	void PushTowardGuest(UWorld* World)
	{
		const double Floor = ServerHost->GetActorLocation().Z - ServerHost->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		const FTransform Place(FVector(EvacPushableNetworkTests::Spot, Floor));
		Dumpster = World->SpawnActor<AEvacPushable>(DumpsterClass.Get(), Place);
		ASSERT_THAT(IsTrue(Dumpster.IsValid(), TEXT("No dumpster")));
		UEvacInteractableComponent* Handle = GetHandle();
		const FVector TowardPusher = Handle->GetForwardVector().GetSafeNormal2D();
		const FVector HostSpot = Handle->GetComponentLocation() + TowardPusher * Handle->GetDefinition()->UseSpotDistance;
		PlaceAt(ServerHost.Get(), FVector2D(HostSpot));
		PlaceAt(ServerGuest.Get(), FVector2D(Place.GetLocation() - TowardPusher * EvacPushableNetworkTests::GuestDistance));
		ASSERT_THAT(IsTrue(Handle->CanBeUsedBy(ServerHost.Get()), TEXT("The host cannot push from here")));
		ServerHost->GetInteraction()->StartInteractWith(Handle);
	}
};

#endif // ENABLE_PIE_NETWORK_TEST
#endif // WITH_EDITOR
