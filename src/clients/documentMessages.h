//----------------------------------------------------------------------------------------------------------------------
// Document Messages
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <wx/string.h>

// Managers
#include "managers/document.h"

//----------------------------------------------------------------------------------------------------------------------

// The details that more than one message about a document gives.
namespace DocumentMessages
{
inline constexpr const wchar_t* OUT_OF_MEMORY_DETAILS = L"There isn’t enough memory to hold it.";

// Why a document couldn't be loaded. Empty for one that loaded.
wxString describeLoadFailure(const DocumentLoadResult& result);
}

//----------------------------------------------------------------------------------------------------------------------
