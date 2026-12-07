//----------------------------------------------------------------------------------------------------------------------
// Document Messages
//----------------------------------------------------------------------------------------------------------------------

#include <climits>
#include <variant>
#include <wx/log.h>

// Clients
#include "clients/documentMessages.h"

// Models
#include "models/document.h"

// Utils
#include "utils/overloaded.h"

//----------------------------------------------------------------------------------------------------------------------

namespace
{
// INT_MAX bytes is 2 GiB less one byte, which the message rounds to the unit people know.
static_assert(MAX_TEXT_SIZE == INT_MAX, "The too-large message gives the limit as 2 GB.");
constexpr const wchar_t* TOO_LARGE_DETAILS = L"Padish can open files with up to 2 GB of text.";
constexpr const wchar_t* NOT_A_FILE_DETAILS = L"It’s a device or a pipe rather than a file.";
}

//----------------------------------------------------------------------------------------------------------------------

wxString DocumentMessages::describeLoadFailure(const DocumentLoadResult& result)
{
    return std::visit(
        Overloaded{
            [](const DocumentLoad::Loaded&) { return wxString(); },
            [](const DocumentLoad::Failed& failed) { return wxSysErrorMsgStr(failed.systemErrorCode); },
            [](const DocumentLoad::TooLarge&) { return wxString(TOO_LARGE_DETAILS); },
            [](const DocumentLoad::OutOfMemory&) { return wxString(OUT_OF_MEMORY_DETAILS); },
            [](const DocumentLoad::NotAFile&) { return wxString(NOT_A_FILE_DETAILS); },
        },
        result);
}

//----------------------------------------------------------------------------------------------------------------------
