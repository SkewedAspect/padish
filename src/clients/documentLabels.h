//----------------------------------------------------------------------------------------------------------------------
// Document Labels
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <wx/string.h>

// Models
#include "models/document.h"
#include "models/language.h"

//----------------------------------------------------------------------------------------------------------------------

// The names menus, tabs, the status bar and messages show for a document and what it's written in.
namespace DocumentLabels
{
// The file's name without its folder, or "Untitled" for a document that hasn't been saved yet.
wxString formatFileName(const wxString& path);

wxString formatEncoding(Encoding encoding);
wxString formatLineEnding(LineEnding lineEnding);
wxString formatLanguage(Language language);
}

//----------------------------------------------------------------------------------------------------------------------
