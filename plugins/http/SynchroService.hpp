#pragma once

#include "headers.hpp"
#include "local_util.hpp"

enum struct SynchroActionType: uint8_t
{
	UPDATE_PANEL,
	SAVE_SCREEN,
	RESTORE_SCREEN,
	SHOW_PROGRESS,
	FUNCTION
};

struct SynchroAction
{
	SynchroActionType type;
	bool heap = false;
	HANDLE executedEvent;

	SynchroAction(SynchroActionType _type): type(_type)
	{
		executedEvent = CreateEvent({}, TRUE, FALSE, {});
	};

	SynchroAction(const SynchroAction&) = delete;
	SynchroAction& operator=(const SynchroAction&) = delete;

	void Wait(DWORD dwMilliseconds = INFINITE) const
	{
		WaitForSingleObject(executedEvent, dwMilliseconds);
	}

	virtual ~SynchroAction()
	{
		CloseHandle(executedEvent);
	};
};

template <typename T>
struct SynchroDataAction: SynchroAction
{
	T arg{};

	SynchroDataAction(SynchroActionType _type, T _arg = {}): SynchroAction(_type), arg(_arg) {};
};

struct SynchroFunctionAction: SynchroDataAction<void*>
{
	std::function<void(void*)> func;

	SynchroFunctionAction(std::function<void(void*)> _func): SynchroDataAction<void*>(SynchroActionType::FUNCTION), func(_func) {};
};

class SynchroService
{
public:
	// send blocking event to synchro
	static const SynchroAction& SendSynchroAction(const SynchroAction& action);
	// send async event to synchro
	static const SynchroAction& SendSynchroAction(std::unique_ptr<SynchroAction> action);
};
