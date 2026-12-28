#include "UI/Game/EvacHUDStandIn.h"

#include "UI/Game/EvacGearViewModel.h"
#include "UI/Game/EvacInteractionViewModel.h"
#include "UI/Game/EvacObjectiveViewModel.h"
#include "UI/Game/EvacVitalsViewModel.h"

UEvacHUDStandIn::UEvacHUDStandIn()
{
	OwnVitals = CreateDefaultSubobject<UEvacVitalsViewModel>(TEXT("OwnVitals"));
	TeammateVitals = CreateDefaultSubobject<UEvacVitalsViewModel>(TEXT("TeammateVitals"));
	Gear = CreateDefaultSubobject<UEvacGearViewModel>(TEXT("Gear"));
	Objective = CreateDefaultSubobject<UEvacObjectiveViewModel>(TEXT("Objective"));
	Prompt = CreateDefaultSubobject<UEvacInteractionViewModel>(TEXT("Prompt"));
}
