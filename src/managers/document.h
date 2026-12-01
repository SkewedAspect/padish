//----------------------------------------------------------------------------------------------------------------------
// Document Manager
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <wx/string.h>

// Models
#include "models/document.h"
#include "models/find.h"

//----------------------------------------------------------------------------------------------------------------------

// At most one of the failure fields is set.
struct DocumentLoadResult
{
    DocumentModel document;

    // UTF-8, ready for the editor.
    std::string text;

    // errno on macOS and Linux when the file couldn't be read.
    std::optional<unsigned long> systemErrorCode;

    // The text is longer than the editor can hold.
    bool tooLarge = false;
};

// At most one of the failure fields is set.
struct DocumentSaveResult
{
    // errno on macOS and Linux when the file couldn't be written.
    std::optional<unsigned long> systemErrorCode;

    // The document's encoding has no bytes for this character. Nothing was written.
    std::optional<UnencodableCharacter> unencodable;
};

namespace DocumentManager
{
DocumentLoadResult load(const wxString& path);

// The text is taken by value so a UTF-8 document's text becomes the file's bytes without a copy.
DocumentSaveResult save(const DocumentModel& document, std::string text);

// As FileResourceAccess describes them.
bool fileExists(const wxString& path);
bool isSameFile(const wxString& first, const wxString& second);

// Searching and replacing in the editor's UTF-8 text, as SearchEngine describes.
SearchResult findNext(std::string_view text, std::size_t from, const FindOptions& options);
SearchResult findPrevious(std::string_view text, std::size_t from, const FindOptions& options);
ReplaceResult findReplacement(std::string_view text, std::size_t start, std::size_t end, const FindOptions& options);
ReplaceResult listReplacements(std::string_view text, const FindOptions& options);

// As TextDiffEngine describes.
TextChange findChange(std::string_view before, std::string_view after);
}

//----------------------------------------------------------------------------------------------------------------------
