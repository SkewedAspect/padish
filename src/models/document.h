//----------------------------------------------------------------------------------------------------------------------
// Document
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <cstddef>
#include <wx/string.h>

//----------------------------------------------------------------------------------------------------------------------

enum class Encoding
{
    UTF8,
    UTF8_BOM,
    UTF16LE_BOM,
    UTF16BE_BOM,
    WINDOWS_1252,
};

enum class LineEnding
{
    LF,
    CRLF,
    CR,
    MIXED,
    NONE,
};

struct DocumentModel
{
    // Empty for a document that hasn't been saved yet.
    wxString path;

    Encoding encoding = Encoding::UTF8;

    // As detected when the file was opened.
    LineEnding lineEnding = LineEnding::NONE;
};

struct UnencodableCharacter
{
    // A byte offset into the UTF-8 text, which is also the editor's position.
    std::size_t offset = 0;

    // U+FFFD when the text at offset isn't valid UTF-8.
    char32_t codePoint = 0;
};

// Byte offsets where one text differs from another: replacing the first text's bytes from start to beforeEnd with
// the second text's bytes from start to afterEnd makes the second text.
struct TextChange
{
    std::size_t start = 0;
    std::size_t beforeEnd = 0;
    std::size_t afterEnd = 0;
};

//----------------------------------------------------------------------------------------------------------------------
