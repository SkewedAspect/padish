//----------------------------------------------------------------------------------------------------------------------
// Document
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <array>
#include <climits>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <wx/string.h>

// Models
#include "models/language.h"
#include "models/modeline.h"

// Utils
#include "utils/enum.h"

//----------------------------------------------------------------------------------------------------------------------

// The most UTF-8 bytes a document's text can hold, since wxStyledTextCtrl addresses text with int positions.
inline constexpr std::size_t MAX_TEXT_SIZE = INT_MAX;

// What the system reports about a file, to tell whether another program has changed it. A program that saves by
// writing a new file and renaming it over the old one changes the index, even within the same moment and size.
struct FileStamp
{
    // In the system's own units, so it's only compared.
    std::int64_t modified = 0;

    std::uint64_t size = 0;

    // The inode on macOS and Linux, the file index on Windows.
    std::uint64_t index = 0;
};

// A new encoding goes in ENCODINGS too.
enum class Encoding
{
    UTF8,
    UTF8_BOM,
    UTF16LE_BOM,
    UTF16BE_BOM,
    WINDOWS_1252,
};

inline constexpr std::array ENCODINGS = {
    Encoding::UTF8, Encoding::UTF8_BOM, Encoding::UTF16LE_BOM, Encoding::UTF16BE_BOM, Encoding::WINDOWS_1252,
};
static_assert(EnumUtil::isInEnumOrder(ENCODINGS), "ENCODINGS lists every encoding in the enum's order.");

// A new line ending goes in LINE_ENDINGS too.
enum class LineEnding
{
    LF,
    CRLF,
    CR,
    MIXED,
    NONE,
};

inline constexpr std::array LINE_ENDINGS = {
    LineEnding::LF, LineEnding::CRLF, LineEnding::CR, LineEnding::MIXED, LineEnding::NONE,
};
static_assert(EnumUtil::isInEnumOrder(LINE_ENDINGS), "LINE_ENDINGS lists every line ending in the enum's order.");

struct DocumentModel
{
    // Empty for a document that hasn't been saved yet.
    wxString path;

    // What saving writes.
    Encoding encoding = Encoding::UTF8;

    // What padish last read or wrote the file in. Format > Encoding changes only the encoding above, until a save.
    Encoding fileEncoding = Encoding::UTF8;

    // As detected when the file was opened.
    LineEnding lineEnding = LineEnding::NONE;

    // Read from the text when the file was opened, reloaded or saved under a new name.
    ModelineModel modeline;

    // The modeline's, or else detected from the file's name and first line, at the same times as the modeline.
    Language language = Language::PLAIN_TEXT;

    // The file as padish last read, wrote or checked it. Empty when it was missing then, and for a document without a
    // file.
    std::optional<FileStamp> stamp;
};

struct UnencodableCharacter
{
    // A byte offset into the UTF-8 text, which is also the editor's position.
    std::size_t offset = 0;

    // U+FFFD when the text at offset isn't valid UTF-8.
    char32_t codePoint = 0;
};

// Bytes a file's encoding couldn't read, each run of them now U+FFFD in the text.
struct UnreadableBytes
{
    // How many U+FFFD were put in.
    std::size_t count = 0;

    // The first one's byte offset into the UTF-8 text, which is also the editor's position.
    std::size_t firstOffset = 0;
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
