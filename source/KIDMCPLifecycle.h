//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  KIDMCPLifecycle - the moments of this plug-in's start and stop, told to whoever asked to hear them (2026-12-19).
//
//  The scripting side (the DOM, Python, the watchers they are built on) starts and stops in KIDMCPStartupShutdown and
//  knows nothing of what is built on top of it. What is built on top - the door, the MCP tools, their instruments - has
//  things of its own to start and stop, and WHEN each goes relative to the scripting side is the design: the door closes
//  before Python stops, an observer goes after the command watcher, the crash marker last. So the scripting side names
//  its moments, in order, and a listener does its own work at each.
//
//  With no listener the moments pass unheard: that is the scripts-only edition.
//
//  Main thread only (the startup/shutdown service's threading policy, KIDMCP.fr). A listener is added before the
//  service starts - a static object's constructor may do it - and stays for the life of the DLL.
//
//========================================================================================

#ifndef __KIDMCPLifecycle_h__
#define __KIDMCPLifecycle_h__

/** Hears the moments below. Implemented by what is built on the scripting side. */
class IKIDMCPLifecycleListener
{
public:
	/** stage = one of KIDMCPLifecycle::Stage. A value it does not know is ignored. */
	virtual void At(int stage) = 0;

protected:
	virtual ~IKIDMCPLifecycleListener() {}
};

namespace KIDMCPLifecycle
{
	/** In the order they are told. A moment is added at the end of its half, never renumbered. */
	enum Stage
	{
		// Startup
		kBeforeStart = 1,		// nothing of the scripting side stands yet
		kAfterStart = 2,		// the command watcher's guard, the import problems' handler and the purge watch stand

		// Shutdown
		kStopBegins = 11,		// nothing has stopped: the last moment a script can still be running
		kAfterPython = 12,		// Python has stopped: no script runs from here on
		kAfterCommandWatch = 13,	// the index, the command watcher, the log and the event timers are gone
		kAfterStores = 14,		// the purge watch, the kept clipboard, the pins, keep's stores and the recorder are gone
		kLast = 15				// the task starts' sources are let go: nothing of the scripting side is left
	};

	/** listener is told every moment from now on, after those added before it. Not owned. */
	void Add(IKIDMCPLifecycleListener* listener);

	/** listener is told no more. */
	void Remove(IKIDMCPLifecycleListener* listener);

	/** Tells every listener, in the order they were added. KIDMCPStartupShutdown's alone to call. */
	void Tell(Stage stage);
}

#endif // __KIDMCPLifecycle_h__
