//========================================================================================
//
//  KIDMCPOverrides.h - text / story .kesOverrides (2026-11-08): what of a text's formatting is its own - the local overrides the
//  Paragraph Styles and Character Styles panels mark with a "+" - by the DOM's own names and values.
//
//  WHAT A SCRIPT HAS INSTEAD: styleOverridden says whether there is any; what is overridden it has to find by comparing every one
//   of a text's several hundred properties with its paragraph style's and its character style's (each through its basedOn chain),
//   a character style's unset ones read as NothingEnum - slow, and easy to get wrong.
//  WHAT C++ HAS: the local overrides themselves - IAttributeStrand::GetLocalOverrides of the character and the paragraph attribute
//   strands, run by run - and the DOM's own map from an attribute to its properties: every text property is declared with the
//   attribute it reads (ScriptInfo's PropertyScriptElement::GetAttributeID), found by ObjectScriptElement::FindProperties. The
//   values are then read as a script reads them (the request handler's DoGetProperty on the run).
//
//========================================================================================

#pragma once
#ifndef __KIDMCPOverrides_h__
#define __KIDMCPOverrides_h__

#include "IPMUnknown.h"

#include <string>

class IScript;
class IScriptRequestData;

namespace KIDMCPOverrides
{
	/** text / story .kesOverrides, read-only: [[text, {property: value, ...}], ...] - each run of the text with local overrides (its
		own and its paragraph's), as a Text object, with the overridden properties by the DOM's names and their values now, as
		text.properties gives them; [] when the text has none. An override with no DOM property of its own is not listed.
		Of a Table or a Cell (2026-12-21): [[object, {property: value, ...}], ...] - the table's own settings, each row's, column's and
		cell's against the table style and the cell styles (edge strokes included), the objects being the Table, Row, Column or Cell. */
	ErrorCode Get(IScriptRequestData* data, IScript* script, std::string& why);
}

#endif // __KIDMCPOverrides_h__
