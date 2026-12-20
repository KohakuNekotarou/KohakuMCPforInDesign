//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku MCP for Adobe InDesign (KIDMCP) - one request of the scripting DOM, made for a script in a language this plug-in runs
//  (Python, 2026-11-13). It knows nothing of the language: what comes in and goes out are KIDMCPWire values, and the
//  engine whose DOM is asked is the caller's - so the next language asks through the same door with its own engine.
//
//  AN OBJECT IS ITS SPECIFIER. No IScript is kept from one request to the next: an object comes in as the specifier
//   IScriptUtils::GenerateSpecifier wrote for it, is resolved for the request and let go at its end (an object held while
//   its document closes ends InDesign). One whose object is gone is refused in words.
//
//  THE REQUESTS - arguments[0] is a text that names one; names are the DOM's own, as this engine's language spells them:
//     app                                         the application: an object
//     class, name                                 what a class has - a record, each member's name to
//                                                    a property     [ "p", "rw" or "ro" ]
//                                                    a method       [ "m", parameter name ... ]
//                                                    a collection   [ "c", its element class, { method of the collection: [ parameter name ... ] } ]
//                                                 and last, under the name "(bases)" when it has any: [ "b", the classes
//                                                 it is based on, nearest first ]
//     enums                                       the enumerations' names
//     enum, name                                  one enumeration - a record, each value's name to the enumerator
//     help, name, words                           what the DOM says of a class or an enumeration, as text (the dom tool's
//                                                 report); with words, of its members that hold them
//     get, object, property                       the property's value
//     set, object, property, value                nothing
//     count, object, collection                   how many it holds
//     item, object, collection, form, key         "index" (a number; below zero counts from the end), "name", "id": the object.
//                                                 "all" (no key), "range" (a list of two: numbers, names or objects): a list of
//                                                 them - but a range of TEXT is the one object from the first's beginning to
//                                                 the last's end, as a script's range of text is
//     call, object, method, { parameter: value }  what the method answers
//     get / set / call, [ object ... ], ...        the same made of several objects in ONE request - one step of undo for a
//                                                 set or a call: a get and a call answer the list of what each object answered
//     step, "begin", name                         ONE STEP OF UNDO from here to "end", by that name: true when it was begun -
//                                                 false inside a run that is one step already, or inside another step
//     step, "end", ran                            the step ended. ran true: it stands. false: what it did is taken back,
//                                                 all of it - unless a document came, went or was saved inside it; the
//                                                 answer is then the words that say it stands (nothing otherwise)
//     callc, object, collection, method, { ... }  the same for a method of the collection's (add)
//                                                 (the parameter withProperties, a record of the made object's properties
//                                                  by name: they ride in the request, each under its own ID, and the
//                                                  object is made with them)
//
//  VALUES. A measurement comes as the number a script reads - in the engine's units, as the DOM itself converts it - and
//   goes in as a number in those units or as a text with its unit ("10mm"): the DOM's own rule (ScriptData.h, HOW UNITS
//   WORK). An enumerator carries its code and, when the DOM names it, "Enumeration.VALUE". A date travels as MICROSECONDS
//   since 1970 (the DOM's own is Windows' file time; whole seconds until 2026-11-16).
//
//  WHAT IT KEEPS. No request is made while an earlier error is still raised, nor of a DOM set to an older version than
//   this InDesign's. An error a request leaves raised is that request's refusal, and is cleared. The main thread only.
//   What it leaves to its caller - the language's runner, which is the script engine's part in InDesign's own design:
//   the script counted as active on the engine while it runs (IScriptEngine::IncrementActiveScriptCount), and the
//   commands InDesign scheduled processed after a set and after a method (Handle's scheduled).
//
//========================================================================================
#ifndef __KIDMCPDomRequest_h__
#define __KIDMCPDomRequest_h__

#include <vector>

#include "KIDMCPWire.h"

class IScriptCoreFunctor;
class IScriptEngine;
class ScriptData;

namespace KIDMCPDomRequest
{
	// One request, in the DOM of this engine. False: answer is a kError - InDesign's code and words when it refused.
	// scheduled: the request was a set or a method, which may leave commands InDesign only scheduled (a document's close).
	// THE CALLER PROCESSES THEM - IScriptRunner::ProcessScheduledCmds of the language's runner ("Process any commands
	//  that were scheduled during a script request") - AFTER THIS RETURNS, when the request, its data and every object it
	//  resolved are let go: an object of a document held while the document closes ends InDesign.
	bool Handle(IScriptEngine* engine, const std::vector<KIDMCPWire>& arguments, KIDMCPWire& answer, bool& scheduled);

	// Whether a request of a Python script's is being handled now, asked in this engine - the one its requests are asked in
	// (ExtendScript's default engine's context, so that they read ExtendScript's names): what InDesign does during it in
	// that engine is the Python script's (2026-11-22, D8: kesWatchedCommands named a Python caller "main"). A script of
	// another engine run inside it (a .jsx with its own #targetengine) is not, nor one of this engine's own that the Python
	// script runs in it (app.doScript of a text) - the engine runs a script then that it did not when the request began
	// (IScriptEngine::IsScriptActive). One running in it at both - a .jsx that runs a .py that runs a .jsx - reads as the
	// Python script's. The main thread only.
	bool AskedOf(const IScriptEngine* engine);

	// A value InDesign hands a script outside a request - an argument of its run (IScriptRunner's DefineGlobal) - as it
	// travels: what a request's answer of that value would be, an object as its specifier in this engine's DOM.
	// False and why: a value a script cannot hold, or a DOM that cannot be asked (as Handle refuses).
	bool Value(IScriptEngine* engine, const ScriptData& value, KIDMCPWire& out, std::string& why);

	// The other way, outside a request too: the value a script's run ended with, for whoever ran the script from another
	// language (app.kesDoPython) - as the DOM takes a value a script hands it: an object found by the specifier it
	// travelled by, a dict as a record of properties. False and why: a value the DOM has no kind for, an object that is
	// not there any more, a dict whose key is no property's name - or, dropUnknownNames (2026-11-22, D11: a function's value
	// kesTrial hands back), that key's field left out, as ExtendScript leaves out a field of no property's name (measured:
	// {name: "x", k: 1, label: "L"} came back ({name:"x", label:"L"})).
	bool Data(IScriptEngine* engine, const KIDMCPWire& value, ScriptData& out, std::string& why, bool dropUnknownNames = false);

	// What was learnt of the DOM's classes, let go (InDesign is ending).
	void Forget();

	// A FUNCTION OF A SCRIPT'S AS A VALUE (an event's listener): it crosses as a number (KIDMCPWire::kFunction), and what
	// InDesign holds is a functor - IScriptCoreFunctor, an object on a boss of the language's own, as each of InDesign's
	// languages has one (kJavaScriptFunctorBoss ...). The language makes it from the number and reads the number back from
	// one of its own; set once, by the language's runner. Without them a function is refused as a value, in words.
	// make: a new reference, or nil. read: false for a functor that is not this language's.
	typedef IScriptCoreFunctor* (*MakeFunction)(long long number);
	typedef bool (*ReadFunction)(IScriptCoreFunctor* function, long long& number);
	void Functions(MakeFunction make, ReadFunction read);

	// How many steps of undo scripts opened themselves (the request "step") have been taken back so far - their block was
	// left by an error. Counted up, never down: a caller reads it before a run and after, and the difference is that
	// run's - what its answer has to say of the changes it lists (they are not there). The main thread only.
	size_t StepsTakenBack();

	// WHAT INDESIGN HANDS A FUNCTION IT CALLS BACK - an event's listener is handed the event - lives for the call, and an
	// object of that kind need not be found again by a reference (an event is in no collection). So the runner makes one of
	// these around the call and makes the call's values ready through it: every object in them is held to the scope's end,
	// and a request that names one by the reference it travelled by reaches the object itself. One InDesign gives no
	// reference for travels by its place among those held. The main thread only.
	// Nothing of a document is to outlive its close: the scope ends before the runner returns, and the commands a
	//  function scheduled (a close) are processed after that - by whoever called the function, not inside it.
	class Held
	{
	public:
		Held();
		~Held();
		// As KIDMCPDomRequest::Value, the value's objects held.
		bool Value(IScriptEngine* engine, const ScriptData& value, KIDMCPWire& out, std::string& why);
	private:
		size_t fMark;
		Held(const Held&);
		Held& operator=(const Held&);
	};

	// One of the lines of ExtendScript a language's own module runs through app.doScript - 'alert', 'confirm', 'prompt', 'open',
	// 'save', 'save_at', 'folder' (the choosers), 'locale' - or "" for a name there is none of. The module asks for the text here
	// and hands it to app.doScript: the request knows it then, as a script that writes to no document (no task start taken).
	std::string OwnExtendScript(const std::string& name);

	// What a script is asking of the DOM at this moment - "set TextFrame.rotationAngle = 1e+300 of /document[...]" - or "": for
	// the crash record (KIDMCPCrashWatch), which reads it while the process dies. A fixed buffer; the main thread writes it.
	const char* AskedNow();

	// A script runs from here to the scope's end: the language's runner makes one around each run, after the run is
	// marked running and before the script starts - so it ends before that mark does.
	// oneStep: the run itself is one step of undo already (the runner's entire-script mode - a job's call, a trial): the
	// request "step" then opens none of its own (see the request). A run inside a run that is one step is inside it.
	// At its end a step the script opened and never closed - its block left by no road Python knows - is taken back:
	// left open, it would take every command after it, a person's included, into a step nobody closes.
	// Nested, the state of the run outside comes back, and its step is left to it. The main thread only.
	class Run
	{
	public:
		explicit Run(bool oneStep);
		~Run();
	private:
		bool fWasOneStep;
		bool fStepWasOpen;
		Run(const Run&);
		Run& operator=(const Run&);
	};

	// TYPE SIZES IN A UNIT OF THEIR OWN (2026-12-18 - run_python / read_python type_units=, KIDMCPTypeUnits): while one stands,
	//  the numbers of the type-size properties (pointSize, leading, baselineShift, opticalMarginSize, leadingKeyIncrement,
	//  baselineShiftKeyIncrement - each read in points and divided, each written as "<points>pt" - and rubyFontSize and
	//  kentenFontSize, numbers of points to InDesign whatever the units) cross a Python script's requests in that unit,
	//  whatever units= or the script's own measurementUnit put lengths in. 0 points per unit: nothing converted.
	//  The main thread only; nested, the one outside comes back.
	class TypeUnits
	{
	public:
		explicit TypeUnits(double pointsPerUnit);
		~TypeUnits();
		// The values converted, either way, while this one stood.
		size_t Converted() const;
	private:
		double fBefore;
		size_t fMark;
		TypeUnits(const TypeUnits&);
		TypeUnits& operator=(const TypeUnits&);
	};
}

#endif // __KIDMCPDomRequest_h__
