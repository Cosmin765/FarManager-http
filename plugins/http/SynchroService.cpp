#include "SynchroService.hpp"

const SynchroAction& SynchroService::SendSynchroAction(const SynchroAction& action)
{
	PsInfo.AdvControl(&MainGuid, ACTL_SYNCHRO, 0, const_cast<SynchroAction*>(&action));
	return action;
}

const SynchroAction& SynchroService::SendSynchroAction(std::unique_ptr<SynchroAction> action)
{
	action->heap = true;
	SynchroAction* actionPtr = action.release();
	PsInfo.AdvControl(&MainGuid, ACTL_SYNCHRO, 0, actionPtr);
	return *actionPtr;
}
