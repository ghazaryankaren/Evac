#include "Tests/Network/EvacNetworkTest.h"

#if WITH_EDITOR
#if ENABLE_PIE_NETWORK_TEST

#include "Characters/EvacMovementComponent.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Vehicle/EvacVehicle.h"

/**
 * The guest's machine requests a sprint or an aimed walk only when the button changes, so the request must neither get lost nor
 * linger.
 */
TEST_CLASS_WITH_BASE_AND_FLAGS(SpeedRequest, TEXT("EvacNet"), TEvacNetworkTest, NetworkTestContext)
{
	TWeakObjectPtr<AEvacVehicle> ServerVehicle;

	TEST_METHOD(RequestsOutliveCorrection)
	{
		FindSurvivors();
		Network.UntilGuest(TEXT("What was pressed in the frame of a correction is still asked for"), [this](FState& State)
		{
			return KeepsRequestsThroughReplay(State);
		});
	}

	/** The engine merges moves that are alike to save traffic. A merged move would reach the server with one speed for both. */
	TEST_METHOD(MovesWithDifferentRequestsStayApart)
	{
		FindSurvivors();
		Network
			.UntilGuest(TEXT("The guest stands"), [this](FState& State)
			{
				const AEvacSurvivorCharacter* Guest = FindOwnSurvivor(State);
				return HasSettled(State, IsValid(Guest) && Guest->GetEvacMovement()->IsMovingOnGround());
			})
			.ThenGuest(TEXT("Only moves with the same requests are merged"), [this](FState& State)
			{
				CheckMerging(State);
			});
	}

	/** The server has to slow each move by the aim that the guest made it with, not by the aim that it knows of itself. */
	TEST_METHOD(AimTravelsWithMoves)
	{
		FindSurvivors();
		Network
			.UntilGuest(TEXT("The guest has its survivor"), [this](FState& State)
			{
				return IsValid(FindOwnSurvivor(State));
			})
			.ThenGuest(TEXT("The guest's movement slows down for the aim"), [this](FState& State)
			{
				RequestAim(State, /*bAim=*/ true);
			})
			.UntilServer(TEXT("The moves tell the server"), [this](FState& State)
			{
				return ServerGuest.IsValid() && ServerGuest->GetEvacMovement()->IsAimRequested();
			})
			.ThenGuest(TEXT("The aim ends"), [this](FState& State)
			{
				RequestAim(State, /*bAim=*/ false);
			})
			.UntilServer(TEXT("The moves tell that too"), [this](FState& State)
			{
				return ServerGuest.IsValid() && !ServerGuest->GetEvacMovement()->IsAimRequested();
			});
	}

	void RequestAim(const FState& State, const bool bAim)
	{
		const AEvacSurvivorCharacter* Guest = FindOwnSurvivor(State);
		ASSERT_THAT(IsNotNull(Guest, TEXT("The guest has no survivor")));
		Guest->GetEvacMovement()->SetAimRequested(bAim);
	}

	TEST_METHOD(SprintEndsAtWheel)
	{
		FindSurvivors();
		Network
			.UntilServer(TEXT("The vehicle on the server"), [this](FState& State)
			{
				ServerVehicle = FindOnly<AEvacVehicle>(State);
				return ServerVehicle.IsValid();
			})
			.ThenGuest(TEXT("The guest holds the sprint button"), [this](FState& State)
			{
				HoldSprint(State);
			})
			.UntilServer(TEXT("The server knows of it"), [this](FState& State)
			{
				return ServerGuest.IsValid() && ServerGuest->GetEvacMovement()->IsSprintRequested();
			})
			.ThenServer(TEXT("The guest gets in at the wheel"), [this](FState& State)
			{
				ASSERT_THAT(IsTrue(ServerVehicle->BoardAsDriver(ServerGuest.Get()), TEXT("The guest could not get in")));
			})
			.UntilGuest(TEXT("The guest drives, and the survivor has forgotten the button"), [this](FState& State)
			{
				return IsAtWheelWithoutSprint(State);
			});
	}

	/**
	 * Polled until a move is on its way to the server, because without one there is nothing to replay. That move was made without
	 * the requests, and so is every later one if the replay drops them.
	 */
	static bool KeepsRequestsThroughReplay(const FState& State)
	{
		const AEvacSurvivorCharacter* Guest = FindOwnSurvivor(State);
		UEvacMovementComponent* Movement = IsValid(Guest) ? Guest->GetEvacMovement() : nullptr;
		if (!IsValid(Movement))
		{
			return false;
		}
		FNetworkPredictionData_Client_Character* Prediction = Movement->GetPredictionData_Client_Character();
		if (Prediction->SavedMoves.IsEmpty())
		{
			return false;
		}
		Movement->SetSprintRequested(true);
		Movement->SetAimRequested(true);
		// A correction from the server sets this for the next tick.
		Prediction->bUpdatePosition = true;
		return Movement->ClientUpdatePositionAfterServerUpdate() && Movement->IsSprintRequested() && Movement->IsAimRequested();
	}

	enum class ERequest : uint8
	{
		None,
		Sprint,
		Aim
	};

	void CheckMerging(const FState& State)
	{
		AEvacSurvivorCharacter* Guest = FindOwnSurvivor(State);
		ASSERT_THAT(IsNotNull(Guest, TEXT("The guest has no survivor")));
		const FSavedMovePtr Walk = MakeMove(Guest, ERequest::None);
		const FSavedMovePtr NextWalk = MakeMove(Guest, ERequest::None);
		const FSavedMovePtr Sprint = MakeMove(Guest, ERequest::Sprint);
		const FSavedMovePtr AimedWalk = MakeMove(Guest, ERequest::Aim);
		constexpr float LongestMove = 1.f;
		ASSERT_THAT(IsTrue(Walk->CanCombineWith(NextWalk, Guest, LongestMove), TEXT("Two equal moves stay apart")));
		ASSERT_THAT(IsFalse(Walk->CanCombineWith(Sprint, Guest, LongestMove), TEXT("A walk is merged with a sprint")));
		ASSERT_THAT(IsFalse(Walk->CanCombineWith(AimedWalk, Guest, LongestMove), TEXT("A walk is merged with an aimed walk")));
	}

	/** Records a move of the guest's own survivor, the way the engine does it every frame. */
	static FSavedMovePtr MakeMove(AEvacSurvivorCharacter* Guest, const ERequest Request)
	{
		constexpr float FrameTime = 0.016f;
		UEvacMovementComponent* Movement = Guest->GetEvacMovement();
		Movement->SetSprintRequested(Request == ERequest::Sprint);
		Movement->SetAimRequested(Request == ERequest::Aim);
		FNetworkPredictionData_Client_Character* Prediction = Movement->GetPredictionData_Client_Character();
		FSavedMovePtr Move = Prediction->AllocateNewMove();
		Move->Clear();
		Move->SetMoveFor(Guest, FrameTime, FVector::ZeroVector, *Prediction);
		Move->PostUpdate(Guest, FSavedMove_Character::PostUpdate_Record);
		return Move;
	}

	void HoldSprint(const FState& State)
	{
		const AEvacSurvivorCharacter* Guest = FindOwnSurvivor(State);
		ASSERT_THAT(IsNotNull(Guest, TEXT("The guest has no survivor")));
		Guest->GetEvacMovement()->SetSprintRequested(true);
	}

	bool IsAtWheelWithoutSprint(const FState& State) const
	{
		const APlayerController* Controller = State.World->GetFirstPlayerController();
		const AEvacVehicle* Vehicle = FindCopy(State.World, ServerVehicle);
		const AEvacSurvivorCharacter* Guest = FindCopy(State.World, ServerGuest);
		if (!IsValid(Controller) || !IsValid(Vehicle) || !IsValid(Guest))
		{
			return false;
		}
		return Controller->GetPawn() == Vehicle && !Guest->GetEvacMovement()->IsSprintRequested();
	}
};

#endif // ENABLE_PIE_NETWORK_TEST
#endif // WITH_EDITOR
