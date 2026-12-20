//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  KIDMCPLifecycle - see the header.
//
//========================================================================================

#include "VCPlugInHeaders.h"

#include "KIDMCPLifecycle.h"

#include <algorithm>
#include <vector>

namespace
{
	// Built on first use: a listener's static constructor in another file may run before this file's statics would.
	std::vector<IKIDMCPLifecycleListener*>& Listeners()
	{
		static std::vector<IKIDMCPLifecycleListener*> listeners;
		return listeners;
	}
}

void KIDMCPLifecycle::Add(IKIDMCPLifecycleListener* listener)
{
	if (listener == nullptr)
		return;
	std::vector<IKIDMCPLifecycleListener*>& listeners = Listeners();
	if (std::find(listeners.begin(), listeners.end(), listener) == listeners.end())
		listeners.push_back(listener);
}

void KIDMCPLifecycle::Remove(IKIDMCPLifecycleListener* listener)
{
	std::vector<IKIDMCPLifecycleListener*>& listeners = Listeners();
	listeners.erase(std::remove(listeners.begin(), listeners.end(), listener), listeners.end());
}

void KIDMCPLifecycle::Tell(Stage stage)
{
	// A copy: a listener may remove itself while it is told.
	const std::vector<IKIDMCPLifecycleListener*> listeners(Listeners());
	for (IKIDMCPLifecycleListener* listener : listeners)
		listener->At(static_cast<int>(stage));
}

// End, KIDMCPLifecycle.cpp.
