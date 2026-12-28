#include "Scripting/EvacAnimDebugLibrary.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimNode_StateMachine.h"

FName UEvacAnimDebugLibrary::GetCurrentStateName(const UAnimInstance* AnimInstance, FName MachineName)
{
	if (!IsValid(AnimInstance))
	{
		return NAME_None;
	}
	// The states come from the class and the current index from the running node, so this works even before the node has cached its
	// own description.
	const FBakedAnimationStateMachine* Description = AnimInstance->GetStateMachineInstanceDesc(MachineName);
	const FAnimNode_StateMachine* Machine = AnimInstance->GetStateMachineInstanceFromName(MachineName);
	if (Description == nullptr || Machine == nullptr || !Description->States.IsValidIndex(Machine->GetCurrentState()))
	{
		return NAME_None;
	}
	return Description->States[Machine->GetCurrentState()].StateName;
}
