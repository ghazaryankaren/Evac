#include "Characters/EvacCharacter.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Interaction/EvacInteractionComponent.h"
#include "Misc/AutomationTest.h"
#include "UI/Game/EvacInteractionViewModel.h"
#include "UObject/Package.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacInteractionViewModelPerCharacterTest, "Evac.Interaction.ViewModelPerCharacter",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEvacInteractionViewModelPerCharacterTest::RunTest(const FString& Parameters)
{
	// Without the asset packs the body has no skeleton. The view model does not need one, so the test runs there too.
	AddExpectedErrorPlain(TEXT("The skeleton asset for this animation Blueprint is missing"), EAutomationExpectedErrorFlags::Contains,
		/*Occurrences=*/ -1);
	// Uses the Blueprint class, as the game does, because a new character copies that class's defaults, and a view model created
	// there would be shared. NewObject constructs the character the same way as SpawnActor.
	UClass* CharacterClass = LoadClass<AEvacSurvivorCharacter>(nullptr, TEXT("/Game/Evac/Blueprints/BP_EvacSurvivor.BP_EvacSurvivor_C"));
	if (!TestNotNull(TEXT("Character Blueprint loads"), CharacterClass))
	{
		return false;
	}

	const AEvacSurvivorCharacter* Defaults = GetDefault<AEvacSurvivorCharacter>(CharacterClass);
	AEvacSurvivorCharacter* First = NewObject<AEvacSurvivorCharacter>(GetTransientPackage(), CharacterClass, NAME_None, RF_Transient);
	AEvacSurvivorCharacter* Second = NewObject<AEvacSurvivorCharacter>(GetTransientPackage(), CharacterClass, NAME_None, RF_Transient);

	const UEvacInteractionComponent* FirstInteraction = First->GetInteraction();
	const UEvacInteractionComponent* SecondInteraction = Second->GetInteraction();
	if (TestNotNull(TEXT("First has interaction"), FirstInteraction) && TestNotNull(TEXT("Second has interaction"), SecondInteraction))
	{
		const UEvacInteractionViewModel* FirstViewModel = FirstInteraction->GetViewModel();
		const UEvacInteractionViewModel* SecondViewModel = SecondInteraction->GetViewModel();
		TestNotNull(TEXT("Character has a viewmodel"), FirstViewModel);
		TestTrue(TEXT("The viewmodel belongs to the character's own component"),
			IsValid(FirstViewModel) && FirstViewModel->GetOuter() == FirstInteraction);
		TestTrue(TEXT("Not the Blueprint defaults' viewmodel"), FirstViewModel != Defaults->GetInteraction()->GetViewModel());
		TestTrue(TEXT("Two characters, two viewmodels"), FirstViewModel != SecondViewModel);
	}

	First->MarkAsGarbage();
	Second->MarkAsGarbage();
	return true;
}

#endif
