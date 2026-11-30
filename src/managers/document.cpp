//----------------------------------------------------------------------------------------------------------------------
// Document Manager
//----------------------------------------------------------------------------------------------------------------------

#include <climits>
#include <cstddef>
#include <utility>

// Managers
#include "managers/document.h"

// Engines
#include "engines/encoding.h"
#include "engines/lineEnding.h"

// Resource Access
#include "resource-access/file.h"

//----------------------------------------------------------------------------------------------------------------------

namespace
{
// wxStyledTextCtrl addresses text with int positions.
constexpr std::size_t MAX_TEXT_SIZE = INT_MAX;
}

//----------------------------------------------------------------------------------------------------------------------

DocumentLoadResult DocumentManager::load(const wxString& path)
{
    DocumentLoadResult result;

    FileLoadResult file = FileResourceAccess::load(path);
    if(file.systemErrorCode)
    {
        result.systemErrorCode = file.systemErrorCode;
        return result;
    }

    // Windows-1252 text can grow to three times its size as UTF-8, so the limit applies after converting.
    DecodedText decoded = EncodingEngine::toUTF8(std::move(file.bytes));
    if(decoded.text.size() > MAX_TEXT_SIZE)
    {
        result.tooLarge = true;
        return result;
    }

    result.document.path = path;
    result.document.encoding = decoded.encoding;
    result.document.lineEnding = LineEndingEngine::detect(decoded.text);
    result.text = std::move(decoded.text);
    return result;
}

DocumentSaveResult DocumentManager::save(const DocumentModel& document, std::string text)
{
    DocumentSaveResult result;

    const EncodeResult encoded = EncodingEngine::fromUTF8(std::move(text), document.encoding);
    if(encoded.unencodable)
    {
        result.unencodable = encoded.unencodable;
        return result;
    }

    const FileSaveResult file = FileResourceAccess::save(document.path, encoded.bytes);
    result.systemErrorCode = file.systemErrorCode;
    return result;
}

//----------------------------------------------------------------------------------------------------------------------
