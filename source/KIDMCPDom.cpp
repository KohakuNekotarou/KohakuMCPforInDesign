//========================================================================================
//
//  KIDMCPDom.cpp
//
//  See KIDMCPDom.h for why asking beats guessing.
//
//  THE WHOLE DOM IS ALREADY IN MEMORY AND ALREADY PUBLIC. IScriptInfoManager hands out seven
//  iterators over it and the element classes are fully defined in ScriptInfo.h - names,
//  ScriptIDs, types, parameters, read-only flags, all of it. Nothing here computes anything;
//  it walks what InDesign already built for itself and writes it down.
//
//  THERE IS NO EXAMPLE OF THIS ANYWHERE IN THE SDK. Searched 2026-08-25: not one call to
//  Objects(), Properties() or any sibling outside the headers that declare them. So the loop
//  form below comes from the iterator's contract rather than from a working sample, and two
//  details of that contract are worth naming because getting either wrong compiles:
//
//    - ProviderPacketIterator's COPY CONSTRUCTOR IS DECLARED AND NEVER DEFINED (its body is
//      commented out in ScriptInfoDefs.h). Initialising one from the by-value return of
//      Properties() is legal only because this builds as C++17, where that copy is elided by
//      the standard rather than by the optimiser (Base.props: stdcpp17). Under C++14 the same
//      line would compile and fail to link.
//    - the two iterator families END DIFFERENTLY. ScriptElementIterator::current() yields a
//      pointer-to-pointer; ProviderPacketIterator::current() yields a pointer. Both compare
//      against their own end(), which is why every loop here uses it.current() != it.end()
//      rather than anything shorter.
//
//  THE TYPE NAMES ARE NOT BUILT HERE EITHER. IScriptManager::GetTypeAsString already renders
//  base types, object types, enums, ranges and defaults: the public base implementation is
//  publiclib's CScriptManager.cpp:147-226, and a client's own manager overrides only the base-type
//  words (AppendBaseTypeAsString, :228-229 - "WILL want to override"). Writing a second renderer
//  would mean a second answer to the same question, and the two would drift.
//
//========================================================================================

#include "VCPlugInHeaders.h"

// Interface includes:
#include "IApplication.h"			// the application boss, which carries IScriptVersionInfo
#include "IScriptInfoManager.h"		// the seven iterators and the Find* lookups
#include "IScriptManager.h"			// GetTypeAsString - the official type renderer
#include "IScriptUtils.h"			// QueryScriptInfoManager, QueryScriptManager
#include "IScriptVersionInfo.h"		// GetCurrentScriptDOMVersion - the version an IDML file is written in
#include "ISession.h"

// General includes:
#include "INXCoreID.h"				// the four INX / IDML script managers
#include "JavaScriptID.h"			// kJavaScriptMgrBoss - the ExtendScript manager this server runs under
#include "PMString.h"
#include "ScriptInfo.h"				// the element classes: names, types, parameters
#include "ScriptInfoDefs.h"			// the iterator typedefs and TypeFormattingInfo
#include "Utils.h"

#include <algorithm>
#include <cctype>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

// Project includes:
#include "KIDMCPDom.h"
#include "KIDMCPRust.h"			// the Japanese words a find is read through (kid_dtp_words)
#include "kid/kid_tables.h"


namespace
{

/** How many rows one section may print.

	A CAP IS NOT THE POINT; SAYING SO IS. Document publishes a few hundred properties, and a
	caller who receives 500 of them with no note cannot tell a complete list from a truncated
	one - which is the same failure as a zero nobody checked. Every section prints "shown of
	total", so the number is always visible even when nothing was dropped.
*/
const int32 kMaxRows = 500;

/** How many suggestions to offer when a name was not found. Small on purpose: this is a hint
	that the caller should run find, not a substitute for running it.
*/
const int32 kMaxSuggestions = 15;


/** PMString to UTF-8, with translation switched off.

	SetTranslatable(kFalse) IS NOT OPTIONAL. These strings are DOM element names - "Story",
	"overflows" - and a name that goes through the string table can come back as something else
	entirely on a localised build. That would be a wrong answer, not a cosmetic one.
*/
std::string U8(const PMString& s)
{
	PMString copy(s);
	copy.SetTranslatable(kFalse);
	return std::string(copy.GetUTF8String());
}


/** UTF-8 to PMString, for handing a caller's name back to a Find* lookup. */
PMString FromU8(const std::string& s)
{
	PMString out;
	out.SetTranslatable(kFalse);
	out.SetUTF8String(s.c_str());
	return out;
}


/** ASCII lower case, byte by byte.

	std::tolower TAKES AN int WHOSE VALUE MUST FIT IN unsigned char. Passing a plain (signed)
	char is undefined for anything above 127, which a UTF-8 name reaches immediately - so the
	cast is load-bearing rather than tidiness.
*/
std::string Lowered(const std::string& text)
{
	std::string out(text);
	const auto lower = [](unsigned char c) { return static_cast<char>(std::tolower(c)); };
	std::transform(out.begin(), out.end(), out.begin(), lower);
	return out;
}

/** Case-insensitive substring test over ASCII. */
bool ContainsNoCase(const std::string& haystack, const std::string& needle)
{
	if (needle.empty())
		return false;

	return Lowered(haystack).find(Lowered(needle)) != std::string::npos;
}


/** Every whitespace-separated word of the query occurs in the name or in the help text.
	find="left align" answered zero until 2026-09-02, because the two words were searched for as
	 one string and the DOM spells them LEFT_ALIGN, leftIndent, "left-aligned". A caller who types
	 two words means both, in any order and with anything between. One word behaves as before. */
bool MatchesWords(const std::string& name, const std::string& help, const std::string& query)
{
	size_t at = 0;
	while (at < query.size())
	{
		const size_t end = query.find(' ', at);
		const std::string word = query.substr(at, end == std::string::npos ? std::string::npos : end - at);
		if (!word.empty() && !ContainsNoCase(name, word) && !ContainsNoCase(help, word))
			return false;
		if (end == std::string::npos)
			break;
		at = end + 1;
	}
	return true;
}

/** MatchesWords for one of the query's alternatives at least: "kinsoku|hang" is either.
	"a|b" ANSWERED ZERO UNTIL 2026-12-11 - the bar was searched for as part of the word, and a caller who reaches for grep's
	 way of saying "either" (find="kinsoku|hang" on Line) was told the object had neither, kesKinsoku with it. An alternative
	 with no word in it is left out ("a||"); a query of bars alone matches as an empty one does. */
bool MatchesAll(const std::string& name, const std::string& help, const std::string& query)
{
	if (query.find('|') == std::string::npos)
		return MatchesWords(name, help, query);
	bool anyWord = false;
	size_t at = 0;
	for (;;)
	{
		const size_t bar = query.find('|', at);
		const std::string one = query.substr(at, bar == std::string::npos ? std::string::npos : bar - at);
		if (one.find_first_not_of(' ') != std::string::npos)
		{
			anyWord = true;
			if (MatchesWords(name, help, one))
				return true;
		}
		if (bar == std::string::npos)
			break;
		at = bar + 1;
	}
	return !anyWord;
}

/** Strips a name down to what two spellings of it have in common: lower case, no spaces.

	"applied font", "appliedFont" and "Applied Font" all normalise to appliedfont. Used only for
	MATCHING, never for output - what gets printed is always the client's own spelling.
*/
std::string Normalized(const std::string& text)
{
	std::string out;
	out.reserve(text.size());
	for (size_t i = 0; i < text.size(); ++i)
	{
		const unsigned char c = static_cast<unsigned char>(text[i]);
		if (c == ' ' || c == '_')
			continue;
		out += static_cast<char>(std::tolower(c));
	}
	return out;
}


/** The name as THIS client spells it.

	THIS IS THE DIFFERENCE BETWEEN A USEFUL ANSWER AND A MISLEADING ONE, and it was found by
	running the tool rather than by reading the headers. GetName() returns the name as the
	dictionary stores it - "story", "applied font", "paragraph shading left offset" - and a caller
	who types that into a script gets a syntax error. The stored name is not the JavaScript name;
	it is the raw form every client formats differently, which is why AppleScript sees words with
	spaces and ExtendScript sees appliedFont.
	GetFormattedName takes the request context and applies that client's rule. Since the whole
	promise of this tool is "what you can write", every name printed here goes through it.
*/
std::string FormattedName(const ScriptInfo::BaseScriptInfo* element,
						  const ScriptInfo::RequestContext& context,
						  ScriptElementType as)
{
	if (element == nil)
		return std::string();
	return U8(element->GetFormattedName(context, as));
}


/** Renders a type the way InDesign's own scripting dictionary does.

	kGetEnumTypeByName is the flag that matters: without it an enum-typed property prints every
	one of its enumerators inline, and a single object's property list turns into thousands of
	lines. With it, the enum arrives as a name the caller can then ask about.
*/
std::string TypeName(IScriptManager* manager,
					 const ScriptInfo::RequestContext& context,
					 const ScriptInfo::TypeInfo& type,
					 const ScriptInfo::ObjectScriptElement* owner)
{
	if (manager == nil)
		return std::string("?");

	const int32 flags = kIncludeTypeInfo | kIncludeRangeData | kGetEnumTypeByName;

	// The owner overload resolves types that are described relative to the object carrying them;
	// the context overload is the fallback when there is no object in hand.
	const PMString rendered = (owner != nil) ? manager->GetTypeAsString(type, owner, flags)
											 : manager->GetTypeAsString(type, context, flags);
	return U8(rendered);
}


/** The type a property reads as, and what it can be set to when that is more (2026-10-31 - an inspector that shows both:
	fillColor reads as a Swatch and takes a swatch's name). Only the engine's refusal said it until now: "expected Swatch or String".
	GetStorageType's second argument is the SDK's own (ScriptInfo.h: "any additional types that may be used to set the property"); no sample calls it. */
std::string PropertyTypeText(IScriptManager* manager,
							 const ScriptInfo::RequestContext& context,
							 const ScriptInfo::PropertyScriptElement* property,
							 const ScriptInfo::ObjectScriptElement* object)
{
	const std::string reads = TypeName(manager, context, property->GetStorageType(object), object);
	const std::string sets = TypeName(manager, context, property->GetStorageType(object, kTrue), object);
	return (sets.empty() || sets == reads) ? reads : reads + " (set: " + sets + ")";
}


/** One line of a help text, at most kBriefChars long.
	A FEW DESCRIPTIONS ARE WHOLE DOCUMENTS - Application.createCustomMiniFolio carries a table of
	 forty lines - and in a listing of three hundred rows one such row buries the rest. The full
	 text is still there for a narrowed question (object=... find=...). */
const size_t kBriefChars = 220;
const size_t kAdditionBriefChars = 600;		// (IsAddition) a search's row of this InDesign's own: how it is called, not only what it is
std::string Brief(const std::string& help, size_t most = kBriefChars)
{
	std::string one = help;
	const size_t nl = one.find_first_of("\r\n");
	if (nl != std::string::npos)
		one = one.substr(0, nl) + " [...]";
	if (one.size() > most)
	{
		size_t cut = most;
		while (cut > 0 && (static_cast<unsigned char>(one[cut]) & 0xC0) == 0x80)
			--cut;
		one = one.substr(0, cut) + " [...]";
	}
	return one;
}

/** THIS INDESIGN'S OWN (2026-12-15, the fourth tryout): a name of this plug-in's - kesX, kmcpX - and a type of it - KesX,
	KmcpX (KesShapeName, KesCaptionLines). No manual and no training data has them, so a search puts them first and cuts
	their texts last: the tryout found kesShape, kesPlot and kesWarp by find="wave" and drew its wave by hand, because every
	text had been cut to its first sentence and the sentences that said how ("n = 7", "dx = 8*sin(y/10) waves it") were gone. */
bool IsAddition(const std::string& name)
{
	const auto after = [&](size_t n) { return name.size() > n && std::isupper(static_cast<unsigned char>(name[n])) != 0; };
	return (name.compare(0, 3, "kes") == 0 && after(3)) || (name.compare(0, 4, "kmcp") == 0 && after(4));
}

bool IsAdditionType(const std::string& name)
{
	const auto after = [&](size_t n) { return name.size() > n && std::isupper(static_cast<unsigned char>(name[n])) != 0; };
	return (name.compare(0, 3, "Kes") == 0 && after(3)) || (name.compare(0, 4, "Kmcp") == 0 && after(4));
}

bool IsWordChar(char c)
{
	return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_';
}

/** Whether a row's names (what stands before its help) hold one of this InDesign's own, or the word asked for. */
bool HoldsWord(const std::string& part, const std::string& asked, bool* ownOut)
{
	bool own = false, named = false;
	size_t at = 0;
	while (at < part.size())
	{
		while (at < part.size() && !IsWordChar(part[at]))
			++at;
		size_t end = at;
		while (end < part.size() && IsWordChar(part[end]))
			++end;
		if (end > at)
		{
			const std::string word = part.substr(at, end - at);
			own = own || IsAddition(word) || IsAdditionType(word);
			named = named || (!asked.empty() && Lowered(word) == Lowered(asked));
		}
		at = end;
	}
	if (ownOut != nil)
		*ownOut = own;
	return named;
}

/** Pads a name so the column after it lines up. Long names are left long rather than cut - a
	truncated identifier is worse than a ragged column, because it cannot be typed back in.
*/
std::string Pad(const std::string& text, size_t width)
{
	if (text.size() >= width)
		return text + " ";
	return text + std::string(width - text.size(), ' ');
}


/** name(param: Type?, ...) as object mode has always printed it - and, since 2026-09-02, as find
	mode prints it too. A method found by name is a method about to be called, and "exportFile()"
	with the parameters left out sent the caller straight back for a second question (measured:
	find=exportFile listed fourteen methods and not one parameter).
	@param shownName IN what goes before the "(": the bare name in object mode, "Object.name" in
	       find mode. */
std::string Signature(IScriptManager* manager,
					  const ScriptInfo::RequestContext& context,
					  const ScriptInfo::MethodScriptElement* method,
					  const ScriptInfo::ObjectScriptElement* object,
					  const std::string& shownName)
{
	std::ostringstream signature;
	signature << shownName << "(";
	const ScriptInfo::MethodParamList parameters = method->GetParameters(object);
	for (size_t i = 0; i < parameters.size(); ++i)
	{
		if (i > 0)
			signature << ", ";
		signature << FormattedName(&parameters[i], context, kMethodParameterElement) << ": "
				  << TypeName(manager, context, parameters[i].GetParamType(object), object);
		if (parameters[i].IsOptional())
			signature << "?";
	}
	signature << ")";
	return signature.str();
}


/** The parameter names of a method, space-separated, so that a search can reach them.
	find="document close save" answered zero until 2026-09-02: Document.close(saving: SaveOptions)
	 has "save" in nothing but the parameter's name. */
std::string ParamNames(const ScriptInfo::MethodScriptElement* method,
					   const ScriptInfo::ObjectScriptElement* object,
					   const ScriptInfo::RequestContext& context)
{
	std::string names;
	const ScriptInfo::MethodParamList parameters = method->GetParameters(object);
	for (size_t i = 0; i < parameters.size(); ++i)
	{
		if (i > 0)
			names += " ";
		names += FormattedName(&parameters[i], context, kMethodParameterElement);
	}
	return names;
}


/** Each parameter's own help, a line each under the method's (2026-12-15: a fresh session read kesExportWebP's bounds as
	undocumented - its help, "[y1, x1, y2, x2] where geometricBounds measures", was in the DOM, and no answer here showed a
	parameter's help). Shown only for a method asked for by its name (ParamHelpAsked): a find by a word lists many. */
std::string ParamHelp(const ScriptInfo::MethodScriptElement* method,
					  const ScriptInfo::ObjectScriptElement* object,
					  const ScriptInfo::RequestContext& context)
{
	std::string out;
	const ScriptInfo::MethodParamList parameters = method->GetParameters(object);
	for (size_t i = 0; i < parameters.size(); ++i)
	{
		const std::string help = U8(parameters[i].GetFormattedDescription(object));
		if (!help.empty())
			out += "      " + FormattedName(&parameters[i], context, kMethodParameterElement) + ": " + help + "\n";
	}
	return out;
}

/** Whether the filter is the method's whole name, case ignored - the one asked for (find="Object.name" reads as that). */
bool ParamHelpAsked(const std::string& methodName, const std::string& filter)
{
	return !filter.empty() && ::_stricmp(methodName.c_str(), filter.c_str()) == 0;
}


/** Names only, comma-separated, wrapped at about a hundred characters and indented - the compact
	form of a section. See DescribeObject's compact mode. */
std::string Wrapped(const std::vector<std::string>& names)
{
	std::ostringstream o;
	size_t width = 0;
	for (size_t i = 0; i < names.size(); ++i)
	{
		if (i == 0)
		{
			o << "  ";
			width = 2;
		}
		else if (width + names[i].size() + 2 > 100)
		{
			o << ",\n  ";
			width = 2;
		}
		else
		{
			o << ", ";
			width += 2;
		}
		o << names[i];
		width += names[i].size();
	}
	o << "\n";
	return o.str();
}


/** The DOMs a dom call can read, by the name the caller gives.

	IDML HAS A DOM OF ITS OWN, AND PART OF IT IS IN NO OTHER (2026-10-26). An IDML file is written and read by the
	 INX Expanded script managers (INXCoreID.h, "INX Expanded (Alt)"), and their DOM writes a story's text as
	 ParagraphStyleRange / CharacterStyleRange - objects TextScriptID.h keeps "for use in INX-Alt only", about which the
	 ExtendScript DOM answers "no scripting object". So "does this property reach an IDML file" had no instrument, and
	 its first use overturned an answer read out of the headers: CharacterStyleRange is based on Text, so
	 BasicTextAdornment's property is on it, and the attribute is lost only from a background export, the plug-in being
	 kUIPlugIn. The traditional INX pair is listed because it
	 still exists.
	NOT HERE: VBScript and AppleScript. This server runs no script through them, and the ExtendScript DOM is the one a
	 caller writes to. */
struct Client
{
	const char*	fName;		///< what the caller types
	uint32		fManager;	///< the ClassID of that client's script manager boss
	const char*	fLabel;		///< what the answer's last line calls it
};
const Client kClients[] =
{
	{ "extendscript", kJavaScriptMgrBoss,                     "ExtendScript" },
	{ "idml",         kINXExpandedExportScriptManagerBoss,    "IDML export" },
	{ "idml-import",  kINXExpandedImportScriptManagerBoss,    "IDML import" },
	{ "inx",          kINXTraditionalExportScriptManagerBoss, "INX export" },
	{ "inx-import",   kINXTraditionalImportScriptManagerBoss, "INX import" },
};

/** What the answer's last line calls a client, or nil for one the table does not name. */
const char* ClientLabel(const ScriptInfo::ScriptClient& client)
{
	for (size_t i = 0; i < sizeof(kClients) / sizeof(kClients[0]); ++i)
		if (client.Get() == kClients[i].fManager)
			return kClients[i].fLabel;
	return nil;
}

/** Whether a context is the ExtendScript one. Three things are said only there, because they are about the language a
	caller writes rather than about the DOM: the table of the language itself (KIDMCPScriptApi), the engine's own
	collection helpers, and the note on units. In an IDML answer each would be wrong - IDML is no language, and it
	writes its numbers in points rather than in a document's units. */
bool IsExtendScript(const ScriptInfo::RequestContext& context)
{
	return context.GetClient().Get() == kJavaScriptMgrBoss;
}

/** The line every answer ends with. See "WHOSE DOM" in KIDMCPDom.h. */
std::string ContextLine(const ScriptInfo::RequestContext& context)
{
	std::ostringstream o;
	o << "\nread from: client 0x" << std::hex << context.GetClient().Get() << std::dec;
	if (const char* const label = ClientLabel(context.GetClient()))
		o << " (" << label << ")";
	o << ", DOM version " << context.GetVersion().GetMajorVersion()
	  << "." << context.GetVersion().GetMinorVersion();
	return o.str();
}


/** Finds an enumeration by the name a caller typed, exact first and normalised after.

	Same two-step as objects, and for the same reason: what is stored is not what a caller types.
*/
const ScriptInfo::EnumScriptElement* FindEnum(IScriptInfoManager* info,
											  const ScriptInfo::RequestContext& context,
											  const std::string& name)
{
	const std::string wanted = Normalized(name);
	for (ScriptInfo::EnumElementIterator it = info->Enums(); it.current() != it.end(); ++it)
	{
		const ScriptInfo::EnumScriptElement* candidate = it;
		if (candidate == nil)
			continue;
		if (Normalized(U8(candidate->GetName())) == wanted ||
			Normalized(FormattedName(candidate, context, kEnumElement)) == wanted)
			return candidate;
	}
	return nil;
}


/** enum mode - the enumerators of one enumeration, which is what a caller has to type.

	THIS IS THE HOLE THE TOOL SHIPPED WITH, found by using it (2026-08-26). Enumerations were
	reported by NAME ONLY: object="ContentType" answered "no scripting object is named that", and
	find="TEXT_TYPE" answered "nothing in the scripting DOM contains that... it cannot be written
	in ExtendScript under this name" - while ContentType.TEXT_TYPE existed the whole time and
	evaluates to 1952412773. That is not a gap, it is the tool giving the WRONG ANSWER in the one
	place its whole promise applies: separating "you spelled it wrong" from "the feature is not
	there". It said "not there" to both.

	AND ENUMERATORS ARE WHERE A CALLER IS MOST LIKELY TO NEED ASKING. Everything else in this DOM
	is camelCase and can be guessed from the English; enumerators are SHOUTED_WITH_UNDERSCORES and
	frequently carry a suffix nothing else predicts - TEXT_TYPE, not TEXT. Guessing is exactly
	what fails here.

	THE NUMBER IS PRINTED IN DECIMAL AND NOTHING ELSE. A script enumerator is a packed
	four-character code, and run_extendscript already renders one as 'text' (1952412773) when a script
	evaluates to it. Rendering it a second way here would put the same question in two places;
	printing the decimal keeps the two answers joinable without duplicating the renderer.

	@param filter IN empty for every enumerator; otherwise only those whose name contains every
	       word of it. object="Justification" find="CENTER" printed all nine until 2026-09-02.
*/
std::string DescribeEnum(const ScriptInfo::EnumScriptElement* enumeration,
						 const ScriptInfo::RequestContext& context,
						 const std::string& filter)
{
	std::ostringstream o;
	o << FormattedName(enumeration, context, kEnumElement) << "   (an enumeration)";
	if (!filter.empty())
		o << "   - enumerators matching \"" << filter << "\"";
	o << "\n";

	const PMString description = enumeration->GetDescription();
	if (!description.IsEmpty())
		o << "  " << U8(description) << "\n";

	const ScriptInfo::EnumValueList& values = enumeration->GetValues();

	std::ostringstream rows;
	size_t matched = 0;
	std::string firstShown;
	for (size_t i = 0; i < values.size(); ++i)
	{
		const std::string valueName = FormattedName(&values[i], context, kEnumValueElement);
		if (!filter.empty() && !MatchesAll(valueName, std::string(), filter))
			continue;
		if (matched == 0)
			firstShown = valueName;
		++matched;
		rows << "  " << Pad(valueName, 40) << values[i].GetScriptID().Get() << "\n";
	}
	if (filter.empty())
		o << "\nenumerators (" << values.size() << "):\n" << rows.str();
	else if (matched > 0)
		o << "\nenumerators (" << matched << " of " << values.size() << " match):\n" << rows.str();
	else
		o << "  none of its " << values.size() << " enumerators has \"" << filter
		  << "\" in its name. Ask object=" << FormattedName(enumeration, context, kEnumElement)
		  << " alone to see them all.\n";

	// Written as it is typed, because the name alone is not usable: an enumerator is always
	// reached through its enumeration.
	if (!firstShown.empty())
	{
		o << "\nwrite them qualified: "
		  << FormattedName(enumeration, context, kEnumElement) << "." << firstShown << "\n";
	}

	o << ContextLine(context);
	return o.str();
}


/** "   attribute 0x55104" for a property that stands for a text, graphic or table attribute, and nothing otherwise.

	THE ClassID A .fr PROPERTY DEFINITION NAMES LAST (PropertyScriptElement::GetAttributeID, ScriptInfo.h:711-712): the
	 attribute the property stands for, by which ObjectScriptElement::FindProperties(attributeID) (:485-486) looks a
	 property up. Whether the IDML writer looks its properties up that way is NOT known - that code is not public. What
	 it tells is which attribute a property is, a plug-in's own included (2026-10-26). Printed only for a narrowed
	 question: on a full listing, three hundred hex numbers bury the names - object + find in every DOM, and find alone
	 outside the ExtendScript DOM (see DescribeFind). */
std::string AttributeNote(const ScriptInfo::PropertyScriptElement* property)
{
	if (property == nil || property->GetAttributeID() == kInvalidClass)
		return std::string();
	std::ostringstream o;
	o << "   attribute 0x" << std::hex << property->GetAttributeID().Get() << std::dec;
	return o.str();
}


/** object mode - everything callable on one scripting object.

	@param filter IN empty for everything; otherwise only the members whose NAME or HELP TEXT
	       contains it (case-insensitive). THIS IS WHAT MAKES A 339-PROPERTY OBJECT USABLE:
	       object="Paragraph" alone is forty thousand characters (measured 2026-09-02), and the
	       question behind it is nearly always "what does Paragraph have about X".
	@param compact IN names only, every section, wrapped - the form Describe() falls back to when
	       the full listing would not fit the answer cap. WHY: the cap used to cut the full
	       listing from the top, so object=TextFrame ended in the middle of its properties and
	       the methods, events and children were never seen at all (measured 2026-09-02, three
	       objects in a row). A complete list of names beats a detailed list of the first
	       seventy-five. */
/** THE SETTINGS AN OBJECT IS MADE WITH, KEPT ON ANOTHER OBJECT (2026-12-21, the second benchmark's request 9). object=Index
	find=generate showed generate() alone; the book-wide switch - IndexOptions.includeBookDocuments, reached as
	document.indexGenerationOptions - stood on no row of it, and the caller pressed InDesign's Generate Index dialog instead of setting
	one property. A Preference named this object's name and one word for settings (IndexOptions for Index, StoryPreference for Story)
	is named in one line, with the properties that reach it and its members' names. */
std::string SettingsElsewhere(IScriptInfoManager* info,
							  IScriptManager* manager,
							  const ScriptInfo::RequestContext& context,
							  const ScriptInfo::ObjectScriptElement* object)
{
	static const char* const kWords[] = { "Options", "Option", "Preferences", "Preference", "Settings", "Setting" };
	const auto endsWithWord = [](const std::string& name, bool caseless) -> bool
	{
		for (size_t w = 0; w < sizeof(kWords) / sizeof(kWords[0]); ++w)
		{
			const std::string word(kWords[w]);
			if (name.size() < word.size())
				continue;
			const std::string tail = name.substr(name.size() - word.size());
			if (caseless ? (Lowered(tail) == Lowered(word)) : (tail == word))
				return true;
		}
		return false;
	};
	const std::string own = FormattedName(object, context, kObjectElement);
	if (info == nil || own.empty())
		return std::string();

	std::vector<const ScriptInfo::ObjectScriptElement*> kept;
	for (ScriptInfo::ObjectElementIterator it = info->Objects(); it.current() != it.end(); ++it)
	{
		const ScriptInfo::ObjectScriptElement* candidate = it;
		if (candidate == nil || candidate == object)
			continue;
		const std::string name = FormattedName(candidate, context, kObjectElement);
		if (name.size() <= own.size() || name.compare(0, own.size(), own) != 0
			|| std::isupper(static_cast<unsigned char>(name[own.size()])) == 0)
			continue;
		bool isWord = false;
		for (size_t w = 0; w < sizeof(kWords) / sizeof(kWords[0]) && !isWord; ++w)
			isWord = (name.substr(own.size()) == kWords[w]);
		if (!isWord)
			continue;
		bool preference = false;
		int32 depth = 0;
		for (const ScriptInfo::ObjectScriptElement* base = candidate->FindBaseObject();
			 base != nil && depth < 16 && !preference; base = base->FindBaseObject(), ++depth)
			preference = (FormattedName(base, context, kObjectElement) == "Preference");
		if (preference)
			kept.push_back(candidate);
	}
	if (kept.empty())
		return std::string();

	std::ostringstream o;
	for (size_t k = 0; k < kept.size(); ++k)
	{
		const std::string settings = FormattedName(kept[k], context, kObjectElement);
		// Where a script reaches it: a property whose type is this object (only names that end in a settings word are typed -
		// the whole DOM's properties would be thousands of type renderings).
		std::vector<std::string> reached;
		for (ScriptInfo::ObjectElementIterator it = info->Objects(); it.current() != it.end() && reached.size() < 4; ++it)
		{
			const ScriptInfo::ObjectScriptElement* holder = it;
			if (holder == nil)
				continue;
			for (ScriptInfo::PropertyProviderIterator pit = holder->Properties(kFalse); pit.current() != pit.end(); ++pit)
			{
				const ScriptInfo::PropertyScriptElement* property = pit->Element();
				if (property == nil)
					continue;
				const std::string propertyName = FormattedName(property, context, kPropertyElement);
				if (!endsWithWord(propertyName, true))
					continue;
				const std::string type = TypeName(manager, context, property->GetStorageType(holder), holder);
				if (type == settings || type.compare(0, settings.size() + 1, settings + " ") == 0)
				{
					reached.push_back(FormattedName(holder, context, kObjectElement) + "." + propertyName);
					break;
				}
			}
		}
		std::vector<std::string> members;
		for (ScriptInfo::PropertyProviderIterator pit = kept[k]->Properties(kFalse); pit.current() != pit.end(); ++pit)
			if (pit->Element() != nil)
				members.push_back(FormattedName(pit->Element(), context, kPropertyElement));
		o << "  SETTINGS IT IS MADE WITH, KEPT ON ANOTHER OBJECT: " << settings;
		if (!reached.empty())
		{
			o << " (reached as ";
			for (size_t r = 0; r < reached.size(); ++r)
				o << (r == 0 ? "" : ", ") << reached[r];
			o << ")";
		}
		o << " - " << members.size() << " properties";
		const size_t most = 30;
		for (size_t m = 0; m < members.size() && m < most; ++m)
			o << (m == 0 ? ": " : ", ") << members[m];
		if (members.size() > most)
			o << ", ...";
		o << ". dom object=" << settings << " says each.\n";
	}
	return o.str();
}


bool DescribeObject(IScriptInfoManager* info,
					IScriptManager* manager,
					const ScriptInfo::RequestContext& context,
					const std::string& nameIn,
					const std::string& filter,
					std::string& out,
					bool compact = false)
{
	// "app" IS THE NAME EVERY SCRIPT USES FOR THE APPLICATION, and object="app" answered "no
	//  scripting object is named app" until 2026-09-02. One alias, because there is one word
	//  that every ExtendScript starts with.
	const std::string name = (Normalized(nameIn) == "app") ? std::string("Application") : nameIn;

	const ScriptInfo::ObjectScriptElement* object = info->FindObject(FromU8(name));
	bool byCollectionName = false;

	// FindObject MATCHES THE STORED NAME, AND THE STORED NAME IS NOT THE ONE A CALLER TYPES.
	// Measured 2026-08-25: "Story" resolves because the stored name differs from it only in case,
	// while "TextFrame" does not, because what is stored is "text frame". Refusing the very
	// spelling this tool's own schema asks for would be indefensible, so a miss falls back to
	// comparing names with case and spaces taken out. The exact lookup stays as the fast path.
	if (object == nil)
	{
		const std::string wanted = Normalized(name);
		for (ScriptInfo::ObjectElementIterator it = info->Objects();
			 it.current() != it.end(); ++it)
		{
			const ScriptInfo::ObjectScriptElement* candidate = it;
			if (candidate == nil)
				continue;
			if (Normalized(U8(candidate->GetName())) == wanted ||
				Normalized(FormattedName(candidate, context, kObjectElement)) == wanted)
			{
				object = candidate;
				break;
			}
		}

		// THE PLURAL IS THE COLLECTION, AND IT IS WHAT A SCRIPT ACTUALLY WRITES (app.documents,
		//  page.textFrames). object="Documents" answered "no object contains it" until 2026-09-02,
		//  because the object is Document and "Documents" is not a substring of it. A collection
		//  name resolves to its object, and the answer says so.
		if (object == nil)
		{
			for (ScriptInfo::ObjectElementIterator it = info->Objects();
				 it.current() != it.end(); ++it)
			{
				const ScriptInfo::ObjectScriptElement* candidate = it;
				if (candidate == nil || !candidate->HasCollection())
					continue;
				if (Normalized(U8(candidate->GetCollectionFormattedName())) == wanted)
				{
					object = candidate;
					byCollectionName = true;
					break;
				}
			}
		}
	}

	// AN ENUMERATION IS NOT AN OBJECT, AND NOTHING TELLS A CALLER THAT. ContentType, FitOptions,
	// Justification - these get typed into object= because object= is where a name goes, and the
	// answer used to be "no scripting object is named that", which reads as "no such thing exists".
	// They are a different KIND of element in this DOM, not an absence. So the name is looked up
	// among enumerations before anything is refused, and the caller never has to know which kind
	// of thing they were holding.
	if (object == nil)
	{
		const ScriptInfo::EnumScriptElement* enumeration = FindEnum(info, context, name);
		if (enumeration != nil)
		{
			out = DescribeEnum(enumeration, context, filter);
			return true;
		}
	}

	if (object == nil)
	{
		// A BARE "NOT FOUND" IS THE ANSWER THAT CAUSES THE WRONG CONCLUSION. The caller asked
		// with a guess; if the guess was merely misspelled, saying only "no" invites them to
		// decide the feature is missing. So the near misses go in the refusal itself.
		std::ostringstream o;
		o << "no scripting object is named \"" << name << "\" in this DOM.";

		std::ostringstream hints;
		int32 found = 0;
		for (ScriptInfo::ObjectElementIterator it = info->Objects();
			 it.current() != it.end(); ++it)
		{
			const ScriptInfo::ObjectScriptElement* candidate = it;
			if (candidate == nil)
				continue;
			const std::string candidateName = FormattedName(candidate, context, kObjectElement);
			if (!ContainsNoCase(candidateName, name))
				continue;
			if (found < kMaxSuggestions)
				hints << (found == 0 ? " " : ", ") << candidateName;
			++found;
		}

		if (found > 0)
		{
			o << " Names containing it:" << hints.str();
			if (found > kMaxSuggestions)
				o << ", and " << (found - kMaxSuggestions) << " more";
			o << ".";
		}
		else
		{
			// A MISSPELLING IS NOT A MISSING OBJECT (2026-11-03, the usability round: "Docment" found nothing, Document stood one
			//  letter away). The names within a few edits - case ignored - are offered first.
			const auto lower = [](std::string s) { for (size_t i = 0; i < s.size(); ++i) if (s[i] >= 'A' && s[i] <= 'Z') s[i] = static_cast<char>(s[i] - 'A' + 'a'); return s; };
			const auto distance = [](const std::string& a, const std::string& b)
			{
				std::vector<size_t> row(b.size() + 1);
				for (size_t j = 0; j <= b.size(); ++j)
					row[j] = j;
				for (size_t i = 1; i <= a.size(); ++i)
				{
					size_t diagonal = row[0];
					row[0] = i;
					for (size_t j = 1; j <= b.size(); ++j)
					{
						const size_t up = row[j];
						const size_t cost = (a[i - 1] == b[j - 1]) ? 0 : 1;
						size_t best = diagonal + cost;
						if (row[j] + 1 < best)
							best = row[j] + 1;
						if (row[j - 1] + 1 < best)
							best = row[j - 1] + 1;
						row[j] = best;
						diagonal = up;
					}
				}
				return row[b.size()];
			};
			const std::string wanted = lower(name);
			const size_t allowed = (wanted.size() <= 4) ? 1 : (wanted.size() <= 8 ? 2 : 3);
			// (not "near": windows.h keeps near and far as macros - this file's other warning, further down)
			std::vector<std::pair<size_t, std::string> > likely;
			for (ScriptInfo::ObjectElementIterator it = info->Objects(); it.current() != it.end(); ++it)
			{
				const ScriptInfo::ObjectScriptElement* candidate = it;
				if (candidate == nil)
					continue;
				const std::string candidateName = FormattedName(candidate, context, kObjectElement);
				const size_t d = distance(wanted, lower(candidateName));
				if (d <= allowed)
					likely.push_back(std::make_pair(d, candidateName));
			}
			std::sort(likely.begin(), likely.end());
			likely.erase(std::unique(likely.begin(), likely.end()), likely.end());
			if (!likely.empty())
			{
				o << " Did you mean:";
				for (size_t i = 0; i < likely.size() && i < static_cast<size_t>(kMaxSuggestions); ++i)
					o << (i == 0 ? " " : ", ") << likely[i].second;
				o << "?";
			}
			else
				o << " No object or enumeration name contains it either - try the find argument, which"
					 " also searches properties, methods and enumerators.";
		}

		o << ContextLine(context);
		out = o.str();
		return false;
	}

	std::ostringstream o;
	o << FormattedName(object, context, kObjectElement);
	if (object->HasCollection())
		o << "   (collection: " << U8(object->GetCollectionFormattedName()) << ")";
	if (!filter.empty())
		o << "   - members matching \"" << filter << "\" in name or help text";
	o << "\n";
	if (byCollectionName)
		o << "  (" << nameIn << " is the COLLECTION of " << FormattedName(object, context, kObjectElement)
		  << " - its own methods are under \"on the collection\" below; the rest is one element)\n";
	if (compact)
		o << "  NAMES ONLY - the full listing would not fit one answer. object="
		  << FormattedName(object, context, kObjectElement)
		  << " find=<name> gives one member with its type, parameters and help text.\n";
	int32 matched = 0;

	const PMString description = object->GetDescription();
	if (!description.IsEmpty())
		o << "  " << U8(description) << "\n";
	// WHAT THE DOM'S OWN HELP LEAVES TO A GUESS, measured (2026-12-15 - a fresh session drew a wave by hand and could not tell
	//  which handle shapes which side of a point).
	{
		const std::string named = FormattedName(object, context, kObjectElement);
		if (named == "PathPoint" || named == "Path")
			o << "  MEASURED: a point of entirePath is [leftDirection, anchor, rightDirection]; the curve from one point to the next "
				 "leaves along the first point's rightDirection and arrives along the next one's leftDirection (handles put the "
				 "other way round leave the segment straight). [x, y] as geometricBounds measures, y growing DOWN the page.\n";
	}

	// WHAT IT IS BASED ON (2026-10-26). The members below include what is inherited, and nothing said from where, so
	//  client=idml object=CharacterStyleRange could not tell whether a property put on Text reaches it - the question a
	//  plug-in that wants its text attribute in IDML has to answer. It does: the first answer read "based on: Text >
	//  NonIDBasedObject > Object". FindBaseObject (ScriptInfo.h:426-427) is the chain Properties(kTrue) takes the
	//  inherited members from. The cap guards against a loop nobody has seen.
	{
		std::string chain;
		int32 depth = 0;
		for (const ScriptInfo::ObjectScriptElement* base = object->FindBaseObject();
			 base != nil && depth < 16; base = base->FindBaseObject(), ++depth)
			chain += (chain.empty() ? std::string() : std::string(" > ")) + FormattedName(base, context, kObjectElement);
		o << "  based on: " << (chain.empty() ? std::string("no other object") : chain) << "\n";
	}
	o << SettingsElsewhere(info, manager, context, object);

	// Properties. iterateBaseObjects = kTrue: what a caller can write, not what this level
	// happens to declare.
	{
		std::ostringstream rows;
		std::vector<std::string> names;
		int32 total = 0;
		int32 shown = 0;
		for (ScriptInfo::PropertyProviderIterator it = object->Properties(kTrue);
			 it.current() != it.end(); ++it)
		{
			const ScriptInfo::PropertyScriptElement* property = it->Element();
			if (property == nil)
				continue;

			++total;
			const std::string propertyName = FormattedName(property, context, kPropertyElement);
			// THE HELP TEXT TOO (asked 2026-09-02: "are the descriptions visible as well?").
			//  It is what a caller who has found the name still needs, and a plug-in's own
			//  properties carry theirs from the .fr, so they read exactly like InDesign's.
			const std::string help = U8(property->GetFormattedDescription(object));
			if (!filter.empty() && !MatchesAll(propertyName, help, filter))
				continue;
			++matched;
			if (shown >= kMaxRows)
				continue;
			++shown;
			if (compact)
			{
				names.push_back(propertyName);
				continue;
			}

			rows << "  " << Pad(propertyName, 32)
				 << PropertyTypeText(manager, context, property, object);

			if (object->IsPropertyReadOnly(property->GetScriptElementID()))
				rows << "   read-only";

			// The attribute it stands for, when the question is narrow - see AttributeNote.
			if (!filter.empty())
				rows << AttributeNote(property);

			// THE WHOLE TEXT WHEN THE QUESTION IS NARROW, one line of it when it is not.
			if (!help.empty())
				rows << "   - " << (filter.empty() ? Brief(help) : help);
			rows << "\n";
		}
		if (compact)
			o << "\nproperties (" << total << "):\n" << Wrapped(names);
		else if (filter.empty())
			o << "\nproperties (" << shown << " shown of " << total << "):\n" << rows.str();
		else if (shown > 0)
			o << "\nproperties (" << shown << " of " << total << " match):\n" << rows.str();
	}

	// Methods.
	{
		std::ostringstream rows;
		std::vector<std::string> names;
		int32 total = 0;
		int32 shown = 0;
		for (ScriptInfo::MethodProviderIterator it = object->Methods(kTrue);
			 it.current() != it.end(); ++it)
		{
			const ScriptInfo::MethodScriptElement* method = it->Element();
			if (method == nil)
				continue;

			++total;
			const std::string methodName = FormattedName(method, context, kMethodElement);
			const std::string help = U8(method->GetFormattedDescription(object));
			if (!filter.empty()
				&& !MatchesAll(methodName, help + " " + ParamNames(method, object, context), filter))
				continue;
			++matched;
			if (shown >= kMaxRows)
				continue;
			++shown;
			if (compact)
			{
				names.push_back(methodName + "()");
				continue;
			}

			rows << "  " << Pad(Signature(manager, context, method, object, methodName), 52)
				 << "-> " << TypeName(manager, context, method->GetReturnType(object), object);
			if (!help.empty())
				rows << "   - " << (filter.empty() ? Brief(help) : help);
			rows << "\n";
			if (ParamHelpAsked(methodName, filter))
				rows << ParamHelp(method, object, context);
		}
		if (compact)
			o << "\nmethods (" << total << "):\n" << Wrapped(names);
		else if (filter.empty())
			o << "\nmethods (" << shown << " shown of " << total << "):\n" << rows.str();
		else if (shown > 0)
			o << "\nmethods (" << shown << " of " << total << " match):\n" << rows.str();
	}

	// ON THE COLLECTION - documents.add(), textFrames.item(), everyItem() - which NO listing
	//  here showed until 2026-09-02, although app.documents.add() is the first line most scripts
	//  write. They are the object's CollectionMethods, a separate list from its Methods.
	//  parent = nil walks every parent the collection can hang from, so the same method can
	//   come round more than once; the name set keeps each one to a row.
	if (object->HasCollection())
	{
		std::ostringstream rows;
		std::vector<std::string> names;
		std::set<std::string> seen;
		int32 total = 0;
		int32 shown = 0;
		for (ScriptInfo::CollectionMethodProviderIterator it = object->CollectionMethods(nil);
			 it.current() != it.end(); ++it)
		{
			const ScriptInfo::MethodScriptElement* method = it->Element();
			if (method == nil)
				continue;
			const std::string methodName = FormattedName(method, context, kMethodElement);
			if (!seen.insert(methodName).second)
				continue;

			++total;
			const std::string help = U8(method->GetFormattedDescription(object));
			if (!filter.empty()
				&& !MatchesAll(methodName, help + " " + ParamNames(method, object, context), filter))
				continue;
			++matched;
			if (shown >= kMaxRows)
				continue;
			++shown;
			if (compact)
			{
				names.push_back(methodName + "()");
				continue;
			}

			rows << "  " << Pad(Signature(manager, context, method, object, methodName), 52)
				 << "-> " << TypeName(manager, context, method->GetReturnType(object), object);
			if (!help.empty())
				rows << "   - " << (filter.empty() ? Brief(help) : help);
			rows << "\n";
			if (ParamHelpAsked(methodName, filter))
				rows << ParamHelp(method, object, context);
		}
		const std::string collection = U8(object->GetCollectionFormattedName());
		// The helpers are the ExtendScript engine's, not the DOM's - see IsExtendScript.
		const bool engine = IsExtendScript(context);
		if (compact)
			o << "\non the collection " << collection << " (" << total << "):\n" << Wrapped(names)
			  << (engine ? "  (plus the engine's own item(i) / [i], itemByName, itemByID, itemByRange, everyItem, "
						   "firstItem, lastItem, count() and length)\n" : "");
		else if (filter.empty())
			o << "\non the collection " << collection << " (" << shown << " shown of " << total << "):\n"
			  << rows.str()
			  // THE ENGINE'S OWN COLLECTION HELPERS ARE NOT IN THE DOM AT ALL (measured 2026-09-02:
			  //  find="everyItem" and find="itemByName" both zero, while both are functions on
			  //  app.documents). One line here, and a row in the language table, so that the two
			  //  methods the DOM does list do not read as the whole story.
			  << (engine ? "  (plus, on every collection, the engine's own item(i) / [i], itemByName, itemByID, "
						   "itemByRange, everyItem, firstItem, lastItem, count() and length)\n" : "");
		else if (shown > 0)
			o << "\non the collection " << collection << " (" << shown << " of " << total << " match):\n"
			  << rows.str();
	}

	// Events are names only on the whole object - what a caller does next is to ask about one by name - and, asked about
	// (object + find), each with its help: whether it bubbles, and what it says. THE HELP WAS NOT REACHABLE AT ALL until
	// 2026-11-03 (the DOM dogfood): kesAfterTextChange's sentence - what event.attributeValue holds, where to listen - was in
	// the .fr and in no answer. The filter reads the help as the members' filters do.
	{
		std::vector<std::string> names;
		std::ostringstream rows;
		int32 total = 0, shown = 0;
		for (ScriptInfo::EventProviderIterator it = object->Events(kTrue);
			 it.current() != it.end(); ++it)
		{
			const ScriptInfo::EventScriptElement* event = it->Element();
			if (event == nil)
				continue;
			const std::string eventName = FormattedName(event, context, kEventElement);
			++total;
			if (filter.empty())
			{
				if (static_cast<int32>(names.size()) < kMaxRows)
					names.push_back(eventName);
				continue;
			}
			const std::string help = U8(event->GetFormattedDescription(object));
			if (!MatchesAll(eventName, help, filter))
				continue;
			++matched;
			if (shown >= kMaxRows)
				continue;
			++shown;
			rows << "  " << Pad(eventName, 30) << (event->GetBubbles() ? "bubbles" : "does not bubble")
				 << (event->GetCancelable() ? ", cancelable" : "");
			// (the members' separator - three spaces: Briefly finds a help text by it, and an event's long help had kept a
			//  list of every name past the cap, object=Application find=kes cut short: 2026-12-17)
			if (!help.empty())
				rows << "   - " << help;
			rows << "\n";
		}
		if (filter.empty() && total > 0)
			o << "\nevents (" << total << ") - object + find=<name> says what one is:\n" << Wrapped(names);
		else if (shown > 0)
			o << "\nevents (" << shown << " of " << total << " match):\n" << rows.str();
	}

	{
		std::vector<std::string> names;
		int32 total = 0;
		for (ScriptInfo::ChildProviderIterator it = object->Children();
			 it.current() != it.end(); ++it)
		{
			const ScriptInfo::ObjectScriptElement* child = it->Element();
			if (child == nil)
				continue;
			const std::string childName = FormattedName(child, context, kObjectElement);
			if (!filter.empty() && !MatchesAll(childName, std::string(), filter))
				continue;
			++matched;
			if (total < kMaxRows)
				names.push_back(childName);
			++total;
		}
		if (total > 0)
			o << "\nchildren (" << total << "):\n" << Wrapped(names);
	}

	if (!filter.empty() && matched == 0)
		o << "  nothing on " << FormattedName(object, context, kObjectElement)
		  << " has \"" << filter << "\" in its name or help text (inherited members included). "
			 "find=\"" << filter << "\" alone searches the whole DOM.\n";

	o << ContextLine(context);
	out = o.str();
	return true;
}


/** How many NAMES in the DOM contain one word - objects, properties, methods, enumerations and
	enumerators. For the report on a multi-word query that matched nothing as a whole. */
int32 CountNameHits(IScriptInfoManager* info,
					const ScriptInfo::RequestContext& context,
					const std::string& word)
{
	int32 hits = 0;
	for (ScriptInfo::ObjectElementIterator it = info->Objects(); it.current() != it.end(); ++it)
	{
		const ScriptInfo::ObjectScriptElement* object = it;
		if (object == nil)
			continue;
		if (ContainsNoCase(FormattedName(object, context, kObjectElement), word))
			++hits;
		for (ScriptInfo::PropertyProviderIterator pit = object->Properties(kFalse);
			 pit.current() != pit.end(); ++pit)
			if (pit->Element() != nil
				&& ContainsNoCase(FormattedName(pit->Element(), context, kPropertyElement), word))
				++hits;
		for (ScriptInfo::MethodProviderIterator mit = object->Methods(kFalse);
			 mit.current() != mit.end(); ++mit)
			if (mit->Element() != nil
				&& ContainsNoCase(FormattedName(mit->Element(), context, kMethodElement), word))
				++hits;
	}
	for (ScriptInfo::EnumElementIterator it = info->Enums(); it.current() != it.end(); ++it)
	{
		const ScriptInfo::EnumScriptElement* enumeration = it;
		if (enumeration == nil)
			continue;
		if (ContainsNoCase(FormattedName(enumeration, context, kEnumElement), word))
			++hits;
		const ScriptInfo::EnumValueList& values = enumeration->GetValues();
		for (size_t i = 0; i < values.size(); ++i)
			if (ContainsNoCase(FormattedName(&values[i], context, kEnumValueElement), word))
				++hits;
	}
	return hits;
}

/** The nearest thing to a spelling suggestion this DOM can give, for a query that matched nothing.

	A ZERO IS THE ROW WHERE THE WRONG CONCLUSION GETS DRAWN, and a bare zero invites it.
	Measured 2026-08-26: find="overset" matches nothing here, because scripting calls that
	overflows - and "overset" is the word INDESIGN'S OWN INTERFACE uses for it. It is not a bad
	guess, it is the obvious one, and it produced "nothing in the scripting DOM contains that".
	Three characters shorter it hits. So a miss is retried with the query shortened from the right,
	one character at a time, and the first length that matches anything is reported.

	REPORTED AS A DIFFERENT QUESTION, NEVER AS THE ANSWER. What comes back matched a PREFIX of
	what was asked; printing it as though it matched would replace one wrong answer with another,
	better-dressed one. Hence the wording, which always names the stem that was actually used.
*/
std::string NearMisses(IScriptInfoManager* info,
					   const ScriptInfo::RequestContext& context,
					   const std::string& query)
{
	// Below four characters a prefix stops carrying meaning - "co" matches a third of the DOM,
	// and a suggestion list that long is noise, not help.
	const int32 kShortestStem = 4;
	if (query.size() <= static_cast<size_t>(kShortestStem))
		return std::string();

	// THE NAMES ARE READ ONCE, NOT ONCE PER LENGTH (2026-12-15). The loop below tries every length from the query's
	//  own down to four, and it used to walk the whole DOM - copying and lower-casing every name - at each one: the cost
	//  grew with the square of the query, and a find of 20,000 characters held InDesign's main thread for more than ten
	//  minutes before the process had to be ended. Read once here, in the order the walk always took, a length costs one
	//  pass over names already lower-cased; and no length is tried that is longer than the longest name, which nothing
	//  could contain.
	struct Candidate
	{
		std::string	shown;		///< the row as printed
		std::string	lower;		///< the bare name lower-cased once: what the stem is looked for in, and ranked by
		std::string	key;		///< Normalized(bare name): ONE ROW PER NAME (see below)
	};
	std::vector<Candidate> names;
	size_t longest = 0;
	const auto add = [&](const std::string& shown, const std::string& bare)
	{
		Candidate c;
		c.shown = shown;
		c.lower = Lowered(bare);
		c.key   = Normalized(bare);
		longest = std::max(longest, bare.size());
		names.push_back(c);
	};

	for (ScriptInfo::ObjectElementIterator it = info->Objects(); it.current() != it.end(); ++it)
	{
		const ScriptInfo::ObjectScriptElement* object = it;
		if (object == nil)
			continue;

		const std::string objectName = FormattedName(object, context, kObjectElement);
		add(objectName, objectName);

		for (ScriptInfo::PropertyProviderIterator pit = object->Properties(kFalse);
			 pit.current() != pit.end(); ++pit)
		{
			const ScriptInfo::PropertyScriptElement* property = pit->Element();
			if (property == nil)
				continue;
			const std::string propertyName = FormattedName(property, context, kPropertyElement);
			add(objectName + "." + propertyName, propertyName);
		}

		for (ScriptInfo::MethodProviderIterator mit = object->Methods(kFalse);
			 mit.current() != mit.end(); ++mit)
		{
			const ScriptInfo::MethodScriptElement* method = mit->Element();
			if (method == nil)
				continue;
			const std::string methodName = FormattedName(method, context, kMethodElement);
			add(objectName + "." + methodName + "()", methodName);
		}
	}

	for (ScriptInfo::EnumElementIterator it = info->Enums(); it.current() != it.end(); ++it)
	{
		const ScriptInfo::EnumScriptElement* enumeration = it;
		if (enumeration == nil)
			continue;

		const std::string enumName = FormattedName(enumeration, context, kEnumElement);
		add(enumName, enumName);

		const ScriptInfo::EnumValueList& values = enumeration->GetValues();
		for (size_t i = 0; i < values.size(); ++i)
		{
			const std::string valueName = FormattedName(&values[i], context, kEnumValueElement);
			add(enumName + "." + valueName, valueName);
		}
	}

	const int32 first = static_cast<int32>(std::min(query.size() - 1, longest));
	for (int32 length = first; length >= kShortestStem; --length)
	{
		const std::string stem = query.substr(0, static_cast<size_t>(length));
		const std::string stemLower = Lowered(stem);

		// RANKED, NOT JUST COLLECTED, and this is the difference between a suggestion and a
		// wall of text. Measured 2026-08-26: find="overset" fell back to the stem "over", which
		// matches 414 names - and the first fifteen were all overprint-something, so the one name
		// the caller actually wanted, overflows, was not among them. A list that long is only
		// useful if the likeliest answer is at the top of it, and for a shortened query the
		// likeliest answer is the name that BEGINS with what was typed.
		std::vector<std::string> beginning;
		std::vector<std::string> containing;
		std::set<std::string> seen;

		for (size_t i = 0; i < names.size(); ++i)
		{
			const Candidate& c = names[i];
			if (c.lower.find(stemLower) == std::string::npos)
				continue;
			// ONE ROW PER NAME. overflows is declared on six different objects; a fifteen-slot
			// list that spends six slots repeating one word has hidden five other ideas to say
			// nothing new.
			if (!seen.insert(c.key).second)
				continue;

			// The name begins with the stem: ranked first. Used to rank suggestions, never to match.
			if (c.lower.compare(0, stemLower.size(), stemLower) == 0)
				beginning.push_back(c.shown);
			else
				containing.push_back(c.shown);
		}

		const size_t total = beginning.size() + containing.size();
		if (total > 0)
		{
			// Names that begin with the stem come first; the rest fill whatever room is left.
			std::vector<std::string> picked;
			const size_t cap = static_cast<size_t>(kMaxSuggestions);

			for (size_t i = 0; i < beginning.size() && picked.size() < cap; ++i)
				picked.push_back(beginning[i]);
			for (size_t i = 0; i < containing.size() && picked.size() < cap; ++i)
				picked.push_back(containing[i]);

			std::ostringstream o;
			o << "  \"" << stem << "\" - the same query "
			  << (static_cast<int32>(query.size()) - length) << " character(s) shorter - matches "
			  << total << " name(s)";
			if (!beginning.empty())
				o << ", " << beginning.size() << " of them starting with it";
			o << ":";

			for (size_t i = 0; i < picked.size(); ++i)
				o << (i == 0 ? " " : ", ") << picked[i];

			if (total > picked.size())
				o << ", and " << (total - picked.size()) << " more";
			o << "\n";
			return o.str();
		}
	}

	return std::string();
}


/** One hit, held until every hit is known - because how a hit is PRINTED depends on how many
	there are (see the tally in DescribeFind). */
struct Hit
{
	std::string	kind;		///< "object", "property", "method", "collection", "enum", "enum value"
	std::string	text;		///< the row as printed
	std::string	owner;		///< the object (or enumeration) the hit belongs to
	bool		byName;		///< the query is in the name; otherwise only in the help text
	bool		addition;	///< this InDesign's own (IsAddition): listed first, its text cut later
};

/** From how many name hits the answer opens with a tally by object, and from how many hits ON
	ONE OBJECT that object is folded into one line.

	MEASURED 2026-09-02 with find="export pdf": 198 name hits, the first sixty all properties
	 of PDFExportPreference, and the cut fell before Document.exportFile - the one row the
	 question was about. A big object's members are reachable as object=X find=Y; the rows worth
	 the space in a whole-DOM search are the ones on objects with FEW hits. So above kTallyFrom
	 hits the answer says which objects hold them, and an object holding more than kFoldFrom is
	 printed once, as a count and the question that lists it. */
const int32 kTallyFrom = 40;
const int32 kFoldFrom  = 12;

/** find mode - where a name fragment occurs, across the whole DOM.

	DECLARED, NOT INHERITED (iterateBaseObjects = kFalse). "name" is inherited by most of the
	object model; reporting every inheritor would bury the one row that says where it comes from
	under a hundred that repeat it. Object mode is the place to ask what a particular type carries.
*/
bool DescribeFind(IScriptInfoManager* info,
				  IScriptManager* manager,
				  const ScriptInfo::RequestContext& context,
				  const std::string& query,
				  std::string& out)
{
	// TWO PILES: HITS ON THE NAME, AND HITS ON THE HELP TEXT ONLY. Searching the help text
	//  (2026-09-02) made find="fit" open with five rubyAutoTcyAutoScale rows, because their help
	//  says "to fit one em" and Text sorts before PageItem. A name hit is what the caller was
	//  spelling; a help hit is a lead. So the names come first, whole, and the help-only hits
	//  follow under their own heading, capped, because they grow with the length of the prose.
	std::vector<Hit> hits;
	const int32 kMaxHelpRows = 60;

	std::string langRows;
	const int langHits = 0;		// (the table of the language itself is the MCP edition's)

	const auto emit = [&](const std::string& kind, const std::string& text,
						  const std::string& owner, bool byName = true, bool addition = false)
	{
		Hit hit;
		hit.kind     = kind;
		hit.text     = text;
		hit.owner    = owner;
		hit.byName   = byName;
		hit.addition = addition;
		hits.push_back(hit);
	};

	for (ScriptInfo::ObjectElementIterator it = info->Objects(); it.current() != it.end(); ++it)
	{
		const ScriptInfo::ObjectScriptElement* object = it;
		if (object == nil)
			continue;

		const std::string objectName = FormattedName(object, context, kObjectElement);

		// THE HELP TEXT IS SEARCHED AS WELL AS THE NAME (2026-09-02). A caller who knows what a thing DOES but not what
		//  it is called - "overset", "the file on disk" - finds it through the sentence that
		//  says so, which no name search can reach.
		const std::string objectHelp = U8(object->GetDescription());
		const bool ownObject = IsAdditionType(objectName);
		if (MatchesAll(objectName, objectHelp, query))
		{
			std::string text = objectName;
			if (object->HasCollection())
				text += "   (collection: " + U8(object->GetCollectionFormattedName()) + ")";
			if (!objectHelp.empty())
				text += "   - " + Brief(objectHelp, ownObject ? kAdditionBriefChars : kBriefChars);
			emit("object", text, objectName, MatchesAll(objectName, std::string(), query), ownObject);
		}

		for (ScriptInfo::PropertyProviderIterator pit = object->Properties(kFalse);
			 pit.current() != pit.end(); ++pit)
		{
			const ScriptInfo::PropertyScriptElement* property = pit->Element();
			if (property == nil)
				continue;
			const std::string propertyName = FormattedName(property, context, kPropertyElement);
			const std::string help = U8(property->GetFormattedDescription(object));
			if (!MatchesAll(objectName + "." + propertyName, help, query))
				continue;

			std::string text = Pad(objectName + "." + propertyName, 44)
							 + PropertyTypeText(manager, context, property, object);
			if (object->IsPropertyReadOnly(property->GetScriptElementID()))
				text += "   read-only";
			// The attribute it stands for - OUTSIDE THE ExtendScript DOM ONLY (re-check 2026-10-26): broad ExtendScript finds
			//  are cut at the cap (font, color, fill, tint, underline and point all were), and 150 to 1,100 characters of
			//  ClassIDs in them pushed out rows a script writer needs. In the IDML and INX DOMs the attribute is the
			//  question. object + find shows it in every DOM - those answers are a few thousand characters.
			if (!IsExtendScript(context))
				text += AttributeNote(property);
			const bool own = ownObject || IsAddition(propertyName);
			if (!help.empty())
				text += "   - " + Brief(help, own ? kAdditionBriefChars : kBriefChars);
			emit("property", text, objectName,
				 MatchesAll(objectName + "." + propertyName, std::string(), query), own);
		}

		if (object->HasCollection())
		{
			const std::string collection = U8(object->GetCollectionFormattedName());
			std::set<std::string> seen;
			for (ScriptInfo::CollectionMethodProviderIterator cit = object->CollectionMethods(nil);
				 cit.current() != cit.end(); ++cit)
			{
				const ScriptInfo::MethodScriptElement* method = cit->Element();
				if (method == nil)
					continue;
				const std::string methodName = FormattedName(method, context, kMethodElement);
				if (!seen.insert(methodName).second)
					continue;
				const std::string help = U8(method->GetFormattedDescription(object));
				if (!MatchesAll(collection + "." + methodName,
								help + " " + ParamNames(method, object, context), query))
					continue;
				// THE SIGNATURE, NOT "name()" - see Signature().
				std::string text = Signature(manager, context, method, object,
											 collection + "." + methodName)
								 + " -> " + TypeName(manager, context, method->GetReturnType(object), object);
				const bool own = ownObject || IsAddition(methodName);
				if (!help.empty())
					text += "   - " + Brief(help, own ? kAdditionBriefChars : kBriefChars);
				emit("collection", text, objectName,
					 MatchesAll(collection + "." + methodName, std::string(), query), own);
			}
		}

		for (ScriptInfo::MethodProviderIterator mit = object->Methods(kFalse);
			 mit.current() != mit.end(); ++mit)
		{
			const ScriptInfo::MethodScriptElement* method = mit->Element();
			if (method == nil)
				continue;
			const std::string methodName = FormattedName(method, context, kMethodElement);
			const std::string help = U8(method->GetFormattedDescription(object));
			if (!MatchesAll(objectName + "." + methodName,
							help + " " + ParamNames(method, object, context), query))
				continue;

			std::string text = Signature(manager, context, method, object, objectName + "." + methodName)
							 + " -> " + TypeName(manager, context, method->GetReturnType(object), object);
			const bool own = ownObject || IsAddition(methodName);
			if (!help.empty())
				text += "   - " + Brief(help, own ? kAdditionBriefChars : kBriefChars);
			emit("method", text, objectName,
				 MatchesAll(objectName + "." + methodName, std::string(), query), own);
		}

		// EVENTS TOO (2026-11-03, the DOM dogfood): find="kmcp" listed every kmcp property and method and not kesAfterTextChange
		//  - the search walked objects, properties, methods and enumerations, and an event's name and help were in none of them.
		//  On the object that declares it (not inherited), so one event is one row.
		for (ScriptInfo::EventProviderIterator eit = object->Events(kFalse); eit.current() != eit.end(); ++eit)
		{
			const ScriptInfo::EventScriptElement* event = eit->Element();
			if (event == nil)
				continue;
			const std::string eventName = FormattedName(event, context, kEventElement);
			const std::string help = U8(event->GetFormattedDescription(object));
			if (!MatchesAll(objectName + "." + eventName, help, query))
				continue;
			std::string text = Pad(objectName + "." + eventName, 44) + (event->GetBubbles() ? "event, bubbles" : "event");
			const bool own = ownObject || IsAddition(eventName);
			if (!help.empty())
				text += "   - " + Brief(help, own ? kAdditionBriefChars : kBriefChars);
			emit("event", text, objectName, MatchesAll(objectName + "." + eventName, std::string(), query), own);
		}
	}

	// ENUMERATORS ARE SEARCHED, NOT ONLY ENUMERATIONS. find="TEXT_TYPE" used to come back empty
	// while ContentType.TEXT_TYPE existed and evaluated to 1952412773 - a zero that was not an
	// absence, produced by the very tool whose job is to tell those apart. Enumerator spellings
	// are also the ones a caller genuinely cannot guess: everything else here is camelCase built
	// from ordinary English, while these are SHOUTED_WITH_UNDERSCORES and often carry a suffix
	// nothing predicts (TEXT_TYPE, not TEXT). This is the search that most needed to work.
	for (ScriptInfo::EnumElementIterator it = info->Enums(); it.current() != it.end(); ++it)
	{
		const ScriptInfo::EnumScriptElement* enumeration = it;
		if (enumeration == nil)
			continue;

		const std::string enumName = FormattedName(enumeration, context, kEnumElement);
		const ScriptInfo::EnumValueList& values = enumeration->GetValues();

		if (MatchesAll(enumName, std::string(), query))
		{
			std::ostringstream text;
			text << Pad(enumName, 44) << values.size()
				 << " enumerators - ask object=" << enumName << " to list them";
			emit("enum", text.str(), enumName, true, IsAdditionType(enumName));
			// THE VALUES ARE NOT UNROLLED WHEN THE ENUMERATION ITSELF MATCHED - the row above
			//  already points at all of them. THIS SENTENCE STOOD HERE WHILE THE CODE DID THE
			//  OPPOSITE (until 2026-09-02): the values were matched on their QUALIFIED name, so
			//  "FitOptions.CONTENT_TO_FRAME" matched find="fit" through the enumeration's own name
			//  and every value was printed under the row that said "ask object= to list them".
			continue;
		}

		// A value is reported only when the VALUE (qualified, so that "fit page" can meet
		// PdfMagnificationOptions.FIT_PAGE across the dot) is what was asked about.
		for (size_t i = 0; i < values.size(); ++i)
		{
			const std::string valueName = FormattedName(&values[i], context, kEnumValueElement);
			if (MatchesAll(enumName + "." + valueName, std::string(), query))
				emit("enum value", enumName + "." + valueName, enumName, true, IsAdditionType(enumName));
			else if (query.find_first_not_of("0123456789") == std::string::npos && !query.empty())
			{
				// BY ITS NUMBER, whole (2026-10-31): +value and "" + value give the number, and it could not be turned back into a name. Several enumerations
				//  share one (NONE is in 44), and each is listed.
				std::ostringstream number;
				number << values[i].GetScriptID().Get();
				if (number.str() == query)
					emit("enum value", enumName + "." + valueName + " = " + query, enumName, true, IsAdditionType(enumName));
			}
		}
	}

	// THIS INDESIGN'S OWN FIRST (IsAddition), in each pile in the order found - and named together at the top, so they are
	//  read even where the rows are cut: find="wave" (the fourth tryout) came to 135 hits, cut at 10,000 characters, with
	//  ClippingPathSettings and LanguageWithVendors.dictionaryPaths above kesWarp.
	std::stable_partition(hits.begin(), hits.end(), [](const Hit& hit) { return hit.addition; });
	std::vector<std::string> ownNames;
	for (size_t i = 0; i < hits.size() && hits[i].addition; ++i)
	{
		const std::string name = hits[i].text.substr(0, hits[i].text.find_first_of(" ("));
		if (std::find(ownNames.begin(), ownNames.end(), name) == ownNames.end())
			ownNames.push_back(name);
	}

	// ***** RENDERING, NOW THAT THE COUNT IS KNOWN. *****
	int32 total = 0;
	int32 helpTotal = 0;
	std::map<std::string, int32> perOwner;
	for (size_t i = 0; i < hits.size(); ++i)
	{
		if (hits[i].byName)
		{
			++total;
			++perOwner[hits[i].owner];
		}
		else
			++helpTotal;
	}

	// The tally, and which owners fold. See kTallyFrom.
	std::set<std::string> folded;
	std::ostringstream tally;
	if (total > kTallyFrom)
	{
		std::vector<std::pair<int32, std::string> > byCount;
		for (std::map<std::string, int32>::const_iterator i = perOwner.begin(); i != perOwner.end(); ++i)
			byCount.push_back(std::make_pair(-i->second, i->first));
		std::sort(byCount.begin(), byCount.end());

		tally << "  by object (" << byCount.size() << "):";
		int32 listed = 0;
		for (size_t i = 0; i < byCount.size(); ++i)
		{
			const int32 count = -byCount[i].first;
			if (count > kFoldFrom)
				folded.insert(byCount[i].second);
			if (listed < 25)
			{
				tally << (listed == 0 ? " " : ", ") << byCount[i].second << " " << count;
				++listed;
			}
		}
		if (byCount.size() > 25)
			tally << ", ...";
		tally << "\n";
		if (!folded.empty())
			tally << "  (an object with more than " << kFoldFrom << " hits is folded into one line below - "
					 "ask object=X find=\"" << query << "\" for its members)\n";
		else
			tally.str(std::string());	// NO TALLY WITHOUT A FOLD: 54 hits over 27 objects (find="fit")
										//  is a wall of names that says nothing the rows do not.
	}

	// THE SAME MEMBER ON MANY OBJECTS IS ONE ROW (2026-11-01, used for real: find="fit" came to 10,184 characters - frameFittingOptions on Oval, on Rectangle, on Polygon, word for word). What differs from row to row is the name of the object, and
	//  that is what the row says. A row is the same when all but its object is: the padding after the name depends on the object's length, so spaces are squeezed.
	const auto sameMember = [](const Hit& hit) -> std::string
	{
		const std::string prefix = hit.owner + ".";
		if (hit.text.compare(0, prefix.size(), prefix) != 0)
			return std::string();
		std::string key = hit.kind + (hit.byName ? "|n|" : "|h|");
		for (size_t c = prefix.size(); c < hit.text.size(); ++c)
			if (hit.text[c] != ' ' || key[key.size() - 1] != ' ')
				key += hit.text[c];
		return key;
	};
	std::map<std::string, std::vector<std::string> > ownersOf;
	for (size_t i = 0; i < hits.size(); ++i)
		if (!hits[i].byName || hits[i].addition || folded.count(hits[i].owner) == 0)
		{
			const std::string key = sameMember(hits[i]);
			if (!key.empty())
				ownersOf[key].push_back(hits[i].owner);
		}
	std::set<std::string> rowDone;
	const auto rowOf = [&](const Hit& hit) -> std::string
	{
		const std::string key = sameMember(hit);
		const std::map<std::string, std::vector<std::string> >::const_iterator owners = ownersOf.find(key);
		if (key.empty() || owners == ownersOf.end() || owners->second.size() < 2)
			return hit.text;
		std::ostringstream also;
		also << " [also on ";
		const size_t kNamed = 6;
		for (size_t n = 1; n < owners->second.size() && n <= kNamed; ++n)
			also << (n > 1 ? ", " : "") << owners->second[n];
		if (owners->second.size() - 1 > kNamed)
			also << ", +" << (owners->second.size() - 1 - kNamed);
		also << "]";
		// After its name and a method's arguments, which hold spaces of their own: "PageItem.fit(given: FitOptions enumerator) [also on Graphic] -> Undefined".
		size_t at = hit.text.find(' ');
		const size_t open = hit.text.find('(');
		if (open != std::string::npos && (at == std::string::npos || open < at))
		{
			int depth = 0;
			for (size_t c = open; c < hit.text.size(); ++c)
			{
				if (hit.text[c] == '(')
					++depth;
				else if (hit.text[c] == ')' && --depth == 0)
				{
					at = c + 1;
					break;
				}
			}
		}
		return (at == std::string::npos) ? hit.text + also.str() : hit.text.substr(0, at) + also.str() + hit.text.substr(at);
	};

	std::ostringstream rows;
	std::ostringstream helpRows;
	std::set<std::string> foldedShown;
	int32 shown = 0;
	int32 helpShown = 0;
	int32 rowsWritten = 0;
	int32 helpRowsWritten = 0;
	for (size_t i = 0; i < hits.size(); ++i)
	{
		const Hit& hit = hits[i];
		const std::string same = sameMember(hit);
		const bool repeated = !same.empty() && !rowDone.insert(same).second;
		if (!hit.byName)
		{
			if (repeated)
			{
				if (helpRowsWritten <= kMaxHelpRows)
					++helpShown;
				continue;
			}
			if (helpRowsWritten >= kMaxHelpRows)
				continue;
			++helpShown;
			++helpRowsWritten;
			helpRows << "  " << Pad(hit.kind, 10) << rowOf(hit) << "\n";
			continue;
		}
		if (folded.count(hit.owner) != 0 && !hit.addition)		// this InDesign's own are never folded
		{
			if (foldedShown.insert(hit.owner).second)
				rows << "  " << Pad("(folded)", 10) << hit.owner << ": " << perOwner[hit.owner]
					 << " members match - object=" << hit.owner << " find=\"" << query << "\"\n";
			continue;
		}
		if (repeated)
		{
			if (rowsWritten <= kMaxRows)
				++shown;
			continue;
		}
		if (rowsWritten >= kMaxRows)
			continue;
		++shown;
		++rowsWritten;
		rows << "  " << Pad(hit.kind, 10) << rowOf(hit) << "\n";
	}

	std::ostringstream o;
	o << "find \"" << query << "\" - " << shown << " shown of " << total << " name matches";
	if (!folded.empty())
		o << " (" << folded.size() << " object" << (folded.size() == 1 ? "" : "s") << " folded)";
	if (helpTotal > 0)
		o << ", " << helpShown << " shown of " << helpTotal << " help-text matches";
	if (langHits > 0)
		o << ", and " << langHits << " in the language itself";
	o << "\n";
	if (!ownNames.empty())
	{
		const size_t kNamedOwn = 12;
		o << "  THIS INDESIGN'S OWN (in no manual - listed first below, their texts cut last): ";
		for (size_t i = 0; i < ownNames.size() && i < kNamedOwn; ++i)
			o << (i > 0 ? ", " : "") << ownNames[i];
		if (ownNames.size() > kNamedOwn)
			o << ", +" << (ownNames.size() - kNamedOwn);
		o << ". find=\"Object.name\" gives one whole, with its examples.\n";
	}


	if (total == 0 && helpTotal > 0)
	{
		// The name is nowhere, but the prose is: that is the answer, and the "nothing contains
		// that" paragraph below would contradict it.
		if (langHits > 0)
			o << "\n-- InDesign's scripting DOM --\n";
		o << "  no NAME contains it; these mention it in their help text:\n" << helpRows.str();
		if (helpTotal > helpShown)
			o << "  ... and " << (helpTotal - helpShown) << " more - narrow the query, or ask "
				 "object=X find=\"" << query << "\" for one object.\n";
	}
	else if (total == 0 && langHits > 0)
	{
		// Not a zero worth apologising for: the thing was found, just not in this half.
		o << "\n-- InDesign's scripting DOM --\n"
			 "  nothing here contains that fragment. That is expected when the answer is above: "
			 "the two are separate worlds, and the DOM describes objects, not the language around them.\n";
	}
	else if (total == 0)
	{
		// EVERYTHING SAID HERE IS SAID BECAUSE THIS IS THE ROW WHERE THE WRONG CONCLUSION GETS
		// DRAWN. A caller who receives a bare zero writes "InDesign cannot do X" - and the earlier
		// wording actively helped them, by stating that the name "cannot be written in
		// ExtendScript". It was measured wrong on 2026-08-26 (find="TEXT_TYPE" said exactly that
		// about a name that works), so the claim is gone and three things stand in its place: what
		// nearly matched, how to check the instrument, and what a zero does not mean.
		// NOT NAMED "near". windows.h still defines near and far as macros, left over from the
		// segmented-memory era, and a local called near does not survive the preprocessor.
		if (query.find(' ') != std::string::npos)
		{
			// SEVERAL WORDS THAT NEVER MEET: say how each fares alone. The stem search below
			//  would cut the string mid-phrase ("document close save" -> "document", 65 names)
			//  and suggest names for one word as if the other two had been considered.
			o << "  no single element has ALL of these words in its name, help text or parameters. "
				 "Each alone, counted over names:";
			size_t at = 0;
			while (at < query.size())
			{
				const size_t end = query.find(' ', at);
				const std::string word =
					query.substr(at, end == std::string::npos ? std::string::npos : end - at);
				if (!word.empty())
					o << " " << word << "=" << CountNameHits(info, context, word);
				if (end == std::string::npos)
					break;
				at = end + 1;
			}
			o << ". Drop the word with the fewest, or ask object=X find=Y.\n";
		}
		else
		{
			const std::string nearest = NearMisses(info, context, query);
			if (!nearest.empty())
				o << nearest;
		}

		o << "  nothing here contains that exact fragment.\n"
			 "  Before you believe it: run a query that MUST match - find=\"name\" - and see that "
			 "it does. A zero and a wrong query look identical.\n"
			 "  And a real zero still does not mean InDesign cannot do it: the C++ interfaces "
			 "reach far past what scripting exposes. It means only that this spelling is not the "
			 "name for it here.\n";
	}
	else
	{
		if (langHits > 0)
			o << "\n-- InDesign's scripting DOM --\n";
		o << tally.str() << rows.str();
		if (helpTotal > 0)
		{
			o << "\n-- mentioned in the help text only (" << helpShown << " of " << helpTotal << ") --\n"
			  << helpRows.str();
			if (helpTotal > helpShown)
				o << "  ... and " << (helpTotal - helpShown) << " more - narrow the query, or ask "
					 "object=X find=\"" << query << "\" for one object.\n";
		}
	}

	o << ContextLine(context);
	out = o.str();
	return true;
}

}	// anonymous namespace


namespace
{
/** Whitespace off both ends. find=" overset" matched nothing by name until 2026-09-02, because
	the space was searched for too. */
std::string Trimmed(const std::string& text)
{
	const size_t first = text.find_first_not_of(" \t\r\n");
	if (first == std::string::npos)
		return std::string();
	const size_t last = text.find_last_not_of(" \t\r\n");
	return text.substr(first, last - first + 1);
}

/** How long a question may be, and how many words find may hold - every alternative of a|b counted (see Describe). */
const size_t kMaxQueryChars = 200;
const size_t kMaxQueryWords = 16;

/** The words MatchesAll will look for, one by one: runs between spaces and bars. */
size_t WordsIn(const std::string& query)
{
	size_t words = 0;
	bool inWord = false;
	for (size_t i = 0; i < query.size(); ++i)
	{
		const bool apart = query[i] == ' ' || query[i] == '|';
		if (!apart && !inWord)
			++words;
		inWord = !apart;
	}
	return words;
}

/** The context for the DOM the caller named. See kClients, and "WHOSE DOM" in KIDMCPDom.h.

	BUILT FROM THE MANAGER, NOT BORROWED FROM AN ENGINE (2026-10-26). The ExtendScript context comes from that manager's
	 default engine (KIDMCPCrossing), but an INX or IDML manager is not an engine anything here runs a script in.
	 RequestContext.h:157 builds a context from a manager, a version and a locale - all three of what a DOM is keyed on
	 (its operator==, :174).
	THE VERSION IS THE APPLICATION'S CURRENT ONE (IScriptVersionInfo::GetCurrentScriptDOMVersion, on kAppBoss), the one
	 an IDML file is written in. The ExtendScript engine's own may be lower - a script can set
	 app.scriptPreferences.version - and borrowing it would read an older DOM than the file gets.
	@param extendScript IN the context this server runs under; its locale is kept.
	@param client IN the caller's name for the client, as the tool schema lists them.
	@param out OUT the context to read.
	@param why OUT the refusal, when kFalse is returned. */
bool ContextFor(const ScriptInfo::RequestContext& extendScript,
				const std::string& client,
				ScriptInfo::RequestContext& out,
				std::string& why)
{
	const std::string wanted = Trimmed(client);
	if (wanted.empty() || wanted == kClients[0].fName)
	{
		out = extendScript;
		return true;
	}

	for (size_t i = 1; i < sizeof(kClients) / sizeof(kClients[0]); ++i)
	{
		if (wanted != kClients[i].fName)
			continue;

		Utils<IScriptUtils> scriptUtils;
		InterfacePtr<IScriptManager> manager(
				scriptUtils.Exists() ? scriptUtils->QueryScriptManager(kClients[i].fManager) : nil);
		if (manager == nil)
		{
			why = std::string("the ") + kClients[i].fLabel + " script manager could not be reached in this InDesign";
			return false;
		}

		ISession* const session = GetExecutionContextSession();
		InterfacePtr<IApplication> app(session != nil ? session->QueryApplication() : nil);
		InterfacePtr<IScriptVersionInfo> versions(app, UseDefaultIID());
		out = ScriptInfo::RequestContext(manager,
										 versions != nil ? versions->GetCurrentScriptDOMVersion() : extendScript.GetVersion(),
										 extendScript.GetLocale());
		return true;
	}

	std::ostringstream o;
	o << "client \"" << client << "\" is not one of:";
	for (size_t i = 0; i < sizeof(kClients) / sizeof(kClients[0]); ++i)
		o << (i == 0 ? " " : ", ") << kClients[i].fName;
	o << " (extendscript is the default)";
	why = o.str();
	return false;
}

/** Appends the one warning a "Unit" type deserves, when the answer shows one.

	A REAL TRAP WITH A REAL RECORD: pointSize=24
	 on a document whose text unit is Q sets 24Q = 17.0 pt, and reading pointSize back still says
	 24 - so the DOM can never reveal it. The type column is the one place a caller sees "Unit"
	 before writing the number, so the warning goes there and nowhere else.
	A textual test on the rendered answer, because the types are rendered by InDesign's own
	 IScriptManager::GetTypeAsString and "Unit" is how it spells this one; nothing structured
	 survives to here.
	ExtendScript only (2026-10-26): an IDML file writes its numbers in points - see IsExtendScript. */
/** INDESIGN'S OWN strokeWeight = 0 BUG (2026-11-02; measured in 21.0.2), said wherever the answer lists strokeWeight itself - dom is
	what a caller reads before writing a name it is unsure of. Not topEdgeStrokeWeight and the like: a cell's edges were measured right. ExtendScript only,
	as UnitNote: an IDML file's StrokeWeight is no script's assignment. */
void StrokeWeightNote(std::string& out, const ScriptInfo::RequestContext& context)
{
	if (!IsExtendScript(context))
		return;
	const size_t at = out.rfind("\nread from:");
	if (at == std::string::npos)
		return;
	const std::string name("strokeWeight");
	bool listed = false;
	for (size_t i = out.find(name); i != std::string::npos && !listed; i = out.find(name, i + 1))
	{
		const char before = (i == 0) ? ' ' : out[i - 1];
		const char after = (i + name.size() < out.size()) ? out[i + name.size()] : ' ';
		const auto wordChar = [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_'; };
		listed = !wordChar(before) && !wordChar(after);
	}
	if (!listed)
		return;
	out.insert(at,
		"\n  \xE2\x9A\xA0strokeWeight = 0 on a stroke with no colour GIVES it a stroke - the document's default weight, in a colour (InDesign's "
		"own bug; measured in 21.0.2: a rectangle, a line, properties, add({...}), \"0pt\"). Take a stroke away with "
		"strokeColor = \"None\": it sets the weight to 0 too. Of an ExtendScript this server runs, a stroke such a 0 gave is put back, when the script names no other "
		"stroke.\n");
}

void UnitNote(std::string& out, const ScriptInfo::RequestContext& context)
{
	// AND THE ONE INDESIGN BUG A MEMBER'S NAME IS ENOUGH TO WARN OF (2026-11-02): every answer that can carry a "Unit" passes here.
	StrokeWeightNote(out, context);
	if (!IsExtendScript(context))
		return;
	const size_t at = out.rfind("\nread from:");
	if (out.find("Unit") == std::string::npos || at == std::string::npos)
		return;
	out.insert(at,
		"\n  \xE2\x9A\xA0Unit = a number in the document's CURRENT measurement units (viewPreferences."
		"horizontalMeasurementUnits / verticalMeasurementUnits / textSizeMeasurementUnits), not "
		"points: on a Q-unit document pointSize=24 means 24Q = 17.0 pt, and reading it back says 24. "
		"Set the units, or convert, before writing one.\n");
}

/** Keeps an answer under what a client can take.
	find="pt" came back as 85,858 characters and the client REFUSED THE WHOLE RESULT (measured
	2026-09-02) - so an answer over the cap is worse than a short one. Cut at a line, say how
	much went, say how to narrow. */
const size_t kMaxChars = 10000;		// 40,000 until 2026-09-02
/** EVERY NAME BEFORE EVERY WORD (2026-12-02, met using the DOM as a user would): object=Application find=kmcp came back cut in
	its METHODS' heading - the properties' long help texts had used the whole cap, and all 38 methods went unseen, with "a longer
	fragment matches fewer names" the only way on. A member's line ("  name   type   - help") is cut to its help's first sentence
	(140 characters at most) before anything is cut away, so the names are all there to ask about one by one.
	BUT NOT THIS INDESIGN'S OWN FIRST, AND NEVER THE ONE ASKED FOR BY NAME (2026-12-15, the fourth tryout - see IsAddition):
	ownChars is how much of their texts stays - std::string::npos all of it, 0 their first sentence as every other's - and a
	line whose names hold the word asked (asked, compared without case) keeps its whole text. */
std::string Briefly(const std::string& out, bool namesOnly, size_t ownChars, const std::string& asked)
{
	std::istringstream in(out);
	std::string line, brief;
	while (std::getline(in, line))
	{
		const size_t help = (line.compare(0, 2, "  ") == 0 && line.size() > 2 && line[2] != ' ') ? line.find("   - ") : std::string::npos;
		if (help != std::string::npos && namesOnly)
			line = line.substr(0, help);
		else if (help != std::string::npos)
		{
			bool own = false;
			const bool named = HoldsWord(line.substr(0, help), asked, &own);
			const size_t from = help + 5;
			if (named || (own && ownChars == std::string::npos))
			{
				// whole
			}
			else if (own && ownChars > 0)
			{
				if (line.size() - from > ownChars)
				{
					// At the last sentence's end inside the room, if there is one past its half; else at a word.
					size_t end = line.rfind(". ", from + ownChars);
					if (end == std::string::npos || end < from + ownChars / 2)
					{
						end = line.rfind(' ', from + ownChars);
						if (end == std::string::npos || end <= from)
							end = from + ownChars;
					}
					else
						++end;
					while (end > from && (static_cast<unsigned char>(line[end]) & 0xC0) == 0x80)
						--end;
					line = line.substr(0, end) + " [...]";
				}
			}
			else
			{
				size_t end = line.find(". ", from);
				end = (end == std::string::npos) ? line.size() : end + 1;
				if (end - from > 140)
				{
					end = from + 140;
					while (end > from && (static_cast<unsigned char>(line[end]) & 0xC0) == 0x80)
						--end;
					line = line.substr(0, end) + "...";
				}
				else
					line = line.substr(0, end);
			}
		}
		brief += line + "\n";
	}
	return brief;
}

/** askedIn: the find of the question - its last segment (find="PageItem.kesWarp" asks for kesWarp), "()" taken off. */
void Cap(std::string& out, const ScriptInfo::RequestContext& context, const std::string& askedIn)
{
	if (out.size() <= kMaxChars)
		return;
	std::string asked = askedIn.substr(askedIn.rfind('.') == std::string::npos ? 0 : askedIn.rfind('.') + 1);
	if (asked.size() > 2 && asked.compare(asked.size() - 2, 2, "()") == 0)
		asked.resize(asked.size() - 2);
	// The others' texts cut to their first sentence, this InDesign's own kept whole, then cut to less and less - then theirs
	//  cut as well; then every text left out: the names and types alone. Said, and how to read one member whole.
	const size_t kOwnSteps[] = { std::string::npos, 1500, 900, 500, 0 };
	for (size_t step = 0; step <= sizeof(kOwnSteps) / sizeof(kOwnSteps[0]); ++step)
	{
		const bool namesOnly = (step == sizeof(kOwnSteps) / sizeof(kOwnSteps[0]));
		const size_t ownChars = namesOnly ? 0 : kOwnSteps[step];
		const std::string brief = Briefly(out, namesOnly, ownChars, asked);
		const size_t at = brief.rfind("\nread from:");
		std::ostringstream said;
		if (namesOnly)
			said << "\n[the members' texts are left out, to show every name: object=X find=<a name> gives one member whole.]";
		else if (ownChars == 0)
			said << "\n[each member's text is cut to its first sentence, to show every name: object=X find=<a name> gives one member whole.]";
		else
			said << "\n[each member's text is cut to its first sentence, to show every name - but this InDesign's own (kes..., in no manual) "
				 << (ownChars == std::string::npos ? std::string("are whole") : "keep about " + std::to_string(ownChars) + " characters")
				 << ", and the one asked for by its name is whole: object=X find=<a name> gives one member whole.]";
		std::string shown = brief;
		if (at != std::string::npos)
			shown.insert(at, said.str());
		else
			shown += said.str();
		if (shown.size() <= kMaxChars)
		{
			out = shown;
			return;
		}
		if (namesOnly)
			out = brief;		// still too long: cut below, the names shown as far as they go
	}
	const size_t cut = out.rfind('\n', kMaxChars);
	const std::string kept = out.substr(0, cut == std::string::npos ? kMaxChars : cut);
	int32 lines = 0;
	for (size_t i = kept.size(); i < out.size(); ++i)
		if (out[i] == '\n')
			++lines;
	std::ostringstream o;
	o << kept << "\n[cut at " << kMaxChars << " characters - " << lines
	  << " more line(s) not shown. Narrow the question: object=X find=Y lists one object's "
		 "matching members; a longer fragment matches fewer names.]\n" << ContextLine(context);
	out = o.str();
}
/** A help text's first sentence, cut at a word to most characters (not inside a UTF-8 character). */
std::string Gist(const std::string& help, size_t most)
{
	std::string one = help.substr(0, help.find_first_of("\r\n"));
	const size_t stop = one.find(". ");
	if (stop != std::string::npos)
		one.resize(stop);
	if (one.size() > most)
	{
		size_t cut = one.rfind(' ', most);
		if (cut == std::string::npos || cut < most / 2)
			cut = most;
		while (cut > 0 && (static_cast<unsigned char>(one[cut]) & 0xC0) == 0x80)
			--cut;
		one = one.substr(0, cut) + " ...";
	}
	return one;
}

const size_t kMaxMapChars = 30000;		// (245 names in 312 rows, 2026-12-15: about 27,000 with gists of 64 characters)

/** THE MAP OF THIS INDESIGN'S ADDITIONS (2026-12-15): dom with neither object nor find.
	What this InDesign's scripting has that no manual and no training data has - the kes names (Kohaku MCP for Adobe InDesign's, and
	any other plug-in's that uses the prefix) and the kmcp ones (the server's own) - every one, under the object that
	declares it, with the first sentence of its help. WHY ONE ANSWER WITH ALL OF THEM: a find needs a word the caller
	already has, and a caller who does not know the additions exist has none - a fresh session asked to check a document
	used one addition of 250, the one the instructions named (2026-12-15). Names like kesIcfBox are no word anybody
	guesses, and a menu of areas to pick from asks the same knowledge. So the map is read once, and a member is then
	asked about by name (object=X find=name gives it whole).
	ITS OWN CAP: every name is the point of it, so the 10,000 characters of the other answers (Cap) are not this one's -
	 the gists are cut shorter instead, then left out, and the names always all come back. */
bool DescribeAdditions(IScriptInfoManager* info,
					   const ScriptInfo::RequestContext& context,
					   std::string& out)
{
	struct Row
	{
		std::string name;
		std::string shown;		// the name as written in a script: name, name(params), Collection.name(params)
		std::string help;
	};
	std::map<std::string, std::vector<Row> > byOwner;
	std::set<std::string> names;
	for (ScriptInfo::ObjectElementIterator it = info->Objects(); it.current() != it.end(); ++it)
	{
		const ScriptInfo::ObjectScriptElement* object = it;
		if (object == nil)
			continue;
		const std::string owner = FormattedName(object, context, kObjectElement);

		for (ScriptInfo::PropertyProviderIterator pit = object->Properties(kFalse); pit.current() != pit.end(); ++pit)
		{
			const ScriptInfo::PropertyScriptElement* property = pit->Element();
			if (property == nil)
				continue;
			const std::string name = FormattedName(property, context, kPropertyElement);
			if (!IsAddition(name))
				continue;
			Row row;
			row.name = name;
			row.shown = name + (object->IsPropertyReadOnly(property->GetScriptElementID()) ? "  (read-only)" : "");
			row.help = U8(property->GetFormattedDescription(object));
			byOwner[owner].push_back(row);
			names.insert(name);
		}
		for (ScriptInfo::MethodProviderIterator mit = object->Methods(kFalse); mit.current() != mit.end(); ++mit)
		{
			const ScriptInfo::MethodScriptElement* method = mit->Element();
			if (method == nil)
				continue;
			const std::string name = FormattedName(method, context, kMethodElement);
			if (!IsAddition(name))
				continue;
			std::string params = ParamNames(method, object, context);
			std::replace(params.begin(), params.end(), ' ', ',');
			Row row;
			row.name = name;
			row.shown = name + "(" + params + ")";
			row.help = U8(method->GetFormattedDescription(object));
			byOwner[owner].push_back(row);
			names.insert(name);
		}
		for (ScriptInfo::EventProviderIterator eit = object->Events(kFalse); eit.current() != eit.end(); ++eit)
		{
			const ScriptInfo::EventScriptElement* event = eit->Element();
			if (event == nil)
				continue;
			const std::string name = FormattedName(event, context, kEventElement);
			if (!IsAddition(name))
				continue;
			Row row;
			row.name = name;
			row.shown = name + "  (event)";
			row.help = U8(event->GetFormattedDescription(object));
			byOwner[owner].push_back(row);
			names.insert(name);
		}
		if (object->HasCollection())
		{
			const std::string collection = U8(object->GetCollectionFormattedName());
			std::set<std::string> seen;
			for (ScriptInfo::CollectionMethodProviderIterator cit = object->CollectionMethods(nil); cit.current() != cit.end(); ++cit)
			{
				const ScriptInfo::MethodScriptElement* method = cit->Element();
				if (method == nil)
					continue;
				const std::string name = FormattedName(method, context, kMethodElement);
				if (!IsAddition(name) || !seen.insert(name).second)
					continue;
				std::string params = ParamNames(method, object, context);
				std::replace(params.begin(), params.end(), ' ', ',');
				Row row;
				row.name = name;
				row.shown = collection + "." + name + "(" + params + ")";
				row.help = U8(method->GetFormattedDescription(object));
				byOwner[owner].push_back(row);
				names.insert(name);
			}
		}
	}

	if (names.empty())
	{
		out = "This InDesign's scripting has no additions (no name begins with kes or kmcp): Kohaku MCP for Adobe InDesign's model plug-in "
			  "is not loaded, or this DOM is not ExtendScript's. dom object=X lists what X has; find=<words> searches the DOM.";
		return true;
	}

	// The application and the document first - where a script starts - then the rest by name.
	std::vector<std::string> order;
	for (const char* first : { "Application", "Document" })
		if (byOwner.count(first) != 0)
			order.push_back(first);
	for (const auto& owner : byOwner)
		if (owner.first != "Application" && owner.first != "Document")
			order.push_back(owner.first);

	// (2026-12-16) A NAME A TOOL ASKS IN ONE CALL IS MARKED [tool: X] - proof reads story.kesMissingGlyphs and ten more, xpath
	//  doc.kesXPath, sql doc.kesQuery: a caller reaches for the tool before writing the script.
	static const struct { const char* fName; const char* fTool; } kAlsoATool[] = {
		{ "kesXPath", "xpath" }, { "kesQuery", "sql" }, { "kesMissingGlyphs", "proof" }, { "kesMissingMarkGlyphs", "proof" },
		{ "kesSpellingErrors", "proof" }, { "kesKeepsViolation", "proof" }, { "kesHyphenationViolation", "proof" },
		{ "kesDuplicateItems", "proof" }, { "kesGraphicFonts", "proof" }, { "kesMissingFonts", "proof" }, { "kesPlugInsWithData", "proof" }, { "kesOutOfDate", "proof" },
		{ "kesExportWebP", "document action=export" },
		{ "kesExportTIFF", "document action=export" }, { "kesExportSVG", "document action=export" } };
	const auto toolFor = [](const std::string& name) -> const char*
	{
		for (size_t i = 0; i < sizeof(kAlsoATool) / sizeof(kAlsoATool[0]); ++i)
			if (name == kAlsoATool[i].fName)
				return kAlsoATool[i].fTool;
		return nil;
	};
	const auto render = [&](size_t gist) -> std::string
	{
		std::ostringstream o;
		// (2026-12-16, a tryout: "245 names on 43 objects" over a listing of 299 lines - the lines are counted too.)
		size_t entries = 0;
		for (const auto& owner : byOwner)
			entries += owner.second.size();
		o << "THIS INDESIGN'S SCRIPTING IS EXTENDED: " << names.size() << " names that no manual and no training data has, on "
		  << byOwner.size() << " objects - " << entries << " lines below, a name several objects declare listed under each "
		  << "(kes...; kmcp... are this server's own). Each is used as any name "
			 "of the DOM - in run_python and ExtendScript alike - and is listed under the object that declares it: what "
			 "PageItem has, every kind of page item has. "
		  << (gist > 0 ? "Its first sentence follows it" : "The names alone (the texts would not fit)")
		  << "; dom object=<Object> find=<name> gives one whole, with its parameters' types.\n";
		// A name several objects declare (kesExportTIFF: PageItem and Spread) has its text once, where it comes first.
		std::map<std::string, std::string> firstOwner;
		for (const std::string& owner : order)
		{
			std::vector<Row> rows = byOwner[owner];
			std::sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) { return a.shown < b.shown; });
			o << "\n" << owner << " - " << rows.size() << "\n";
			for (const Row& row : rows)
			{
				o << "  " << row.shown;
				if (const char* const tool = toolFor(row.name))
					o << "  [tool: " << tool << "]";
				const auto first = firstOwner.insert(std::make_pair(row.name, owner));
				if (gist > 0 && !first.second)
					o << " - as on " << first.first->second;
				else if (gist > 0 && !row.help.empty())
					o << " - " << Gist(row.help, gist);
				o << "\n";
			}
		}
		return o.str();
	};
	for (size_t gist : { size_t(90), size_t(64), size_t(48), size_t(0) })
	{
		out = render(gist);
		if (out.size() <= kMaxMapChars)
			break;
	}
	return true;
}

}	// anonymous namespace

/** Describe, for the find as it will be searched (see KIDMCPDom::Describe below for the words it is read through). */
static bool DescribeAsked(const ScriptInfo::RequestContext& extendScript,
						  const std::string& objectIn,
						  const std::string& findIn,
						  const std::string& client,
						  std::string& out)
{
	const std::string object = Trimmed(objectIn);
	const std::string find   = Trimmed(findIn);

	// A BOUND ON THE QUESTION (2026-12-15). Everything below runs on InDesign's main thread: the whole DOM is walked
	//  once per word of find (MatchesAll), and a miss is retried once per character (NearMisses) - a find of 20,000
	//  characters held the main thread for more than ten minutes. No name in the DOM is longer than a few dozen
	//  characters and no question needs more than a few words, so a longer one is refused before anything is walked.
	if (object.size() > kMaxQueryChars || find.size() > kMaxQueryChars)
	{
		const bool findLonger = find.size() > object.size();
		std::ostringstream why;
		why << (findLonger ? "find" : "object") << " is " << (findLonger ? find.size() : object.size())
			<< " characters long, and the DOM is searched for at most " << kMaxQueryChars
			<< " - no name in it is longer than a few dozen. Nothing was searched.";
		out = why.str();
		return false;
	}
	const size_t words = WordsIn(find);
	if (words > kMaxQueryWords)
	{
		std::ostringstream why;
		why << "find has " << words << " words (every alternative of a|b counted), and the DOM is searched for at most "
			<< kMaxQueryWords << " - the whole DOM is walked once for each. Nothing was searched.";
		out = why.str();
		return false;
	}

	// The DOM asked for - the ExtendScript one unless the caller named another (see ContextFor).
	ScriptInfo::RequestContext context;
	if (!ContextFor(extendScript, client, context, out))
		return false;

	// GUARDED: THE ARROW, NOT THE RESULT. Utils<T>::operator-> hands fFace back unchecked
	//  (Utils.h:95); Exists() is the SDK's test (Utils.h:107). Full reasoning in KIDMCPVerify.cpp.
	//  An unreachable facade lands in the nil branch this call already has.
	Utils<IScriptUtils> scriptUtils;
	InterfacePtr<IScriptInfoManager> info(
			scriptUtils.Exists() ? scriptUtils->QueryScriptInfoManager(context) : nil);
	if (info == nil)
	{
		out = "the scripting DOM could not be reached for this context";
		return false;
	}

	// The manager renders type names. Its absence costs the type column and nothing else, so it
	// is not worth refusing over - TypeName() prints "?" and the names still come back.
	InterfacePtr<IScriptManager> manager(context.QueryScriptManager());

	// Neither object nor find: the map of the additions (DescribeAdditions says why it is one answer).
	if (object.empty() && find.empty())
		return DescribeAdditions(info, context, out);

	if (!object.empty())
	{
		bool ok = DescribeObject(info, manager, context, object, find, out);
		// NAMES ONLY RATHER THAN THE TOP OF THE LIST. See DescribeObject's compact parameter:
		//  a full listing that would be cut is answered again as every name in every section.
		if (ok && find.empty() && out.size() > kMaxChars)
			ok = DescribeObject(info, manager, context, object, find, out, true);
		UnitNote(out, context);
		Cap(out, context, find);
		return ok;
	}

	// find="TextFrame.overflows" IS A QUESTION ABOUT ONE OBJECT, spelled the way a script
	//  spells it - and it used to come back as zero matches, because no NAME contains a dot
	//  (measured 2026-09-02). So a dotted query is answered as object=<the segment before the
	//  last dot> find=<the last segment>: "app.documents.add" becomes object=documents (the
	//  collection, resolved to Document) find=add, and the trailing "()" of a method is
	//  dropped. A left half that is no object falls through to the ordinary search of the
	//  whole string, which then says what nearly matched.
	const size_t lastDot = find.rfind('.');
	if (lastDot != std::string::npos && lastDot > 0 && lastDot + 1 < find.size()
		&& find.find(' ') == std::string::npos)
	{
		const size_t      prevDot = find.rfind('.', lastDot - 1);
		const std::string left    = find.substr(prevDot == std::string::npos ? 0 : prevDot + 1,
											lastDot - (prevDot == std::string::npos ? 0 : prevDot + 1));
		std::string member = find.substr(lastDot + 1);
		if (member.size() > 2 && member.compare(member.size() - 2, 2, "()") == 0)
			member.resize(member.size() - 2);

		std::string scoped;
		if (!left.empty() && !member.empty()
			&& DescribeObject(info, manager, context, left, member, scoped))
		{
			out = "find \"" + find + "\" read as object=" + left + " find=" + member + "\n" + scoped;
			UnitNote(out, context);
			Cap(out, context, find);
			return true;
		}
	}

	const bool ok = DescribeFind(info, manager, context, find, out);
	UnitNote(out, context);
	Cap(out, context, find);
	return ok;
}

bool KIDMCPDom::Describe(const ScriptInfo::RequestContext& extendScript,
					 const std::string& objectIn,
					 const std::string& findIn,
					 const std::string& client,
					 std::string& out)
{
	// JAPANESE WORDS READ AS THE DOM'S ENGLISH (2026-12-17, a tryout: a find of the Japanese word for a folio found nothing -
	//  every name and every help of the DOM is English). The table is rust/kid-tables (dtp_words.rs); the answer opens with
	//  what was read, so the caller has the English for the next find. A find of none of its words is searched as it stands.
	std::string find = findIn;
	std::string readAs;
	if (Trimmed(findIn).size() <= kMaxQueryChars)
	{
		KIDMCPRust::Answer alias(::kid_dtp_words(KIDMCPRust::Bytes(findIn), findIn.size()));
		if (alias.Ok() && alias.TextsLeft() >= 2)
		{
			find = alias.Text(0);
			readAs = alias.Text(1);
		}
	}
	const bool ok = DescribeAsked(extendScript, objectIn, find, client, out);
	if (!readAs.empty())
		out = "find \"" + Trimmed(findIn) + "\" read as \"" + find + "\" (" + readAs
			  + " - the DOM's names and help are English: find with the English next time)\n" + out;
	return ok;
}

// End, KIDMCPDom.cpp.
