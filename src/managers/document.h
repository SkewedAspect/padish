//----------------------------------------------------------------------------------------------------------------------
// Document Manager
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <wx/string.h>

// Models
#include "models/document.h"
#include "models/find.h"

//----------------------------------------------------------------------------------------------------------------------

// What loading a document found. A system error code is errno on macOS and Linux and GetLastError() on Windows, and
// wxSysErrorMsgStr() gives the system's message for it.
namespace DocumentLoad
{
struct Loaded
{
    DocumentModel document;

    // UTF-8, ready for the editor.
    std::string text;

    // Set when the file was read in a chosen encoding that couldn't read some of its bytes.
    std::optional<UnreadableBytes> unreadable;
};

// The file isn't there, or couldn't be read.
struct Failed
{
    unsigned long systemErrorCode = 0;
};

// The text is longer than the editor can hold.
struct TooLarge
{
};

// There wasn't enough memory to read the file or convert its text.
struct OutOfMemory
{
};

// The path leads to a device or a pipe, which padish doesn't read.
struct NotAFile
{
};
}

using DocumentLoadResult = std::variant<DocumentLoad::Loaded, DocumentLoad::Failed, DocumentLoad::TooLarge,
                                        DocumentLoad::OutOfMemory, DocumentLoad::NotAFile>;

// What saving a document did.
namespace DocumentSave
{
struct Saved
{
    // The file as it was written.
    std::optional<FileStamp> stamp;
};

struct Failed
{
    unsigned long systemErrorCode = 0;

    // The file itself was being written rather than replaced, so it may now be incomplete.
    bool writtenInPlace = false;
};

// The document's encoding has no bytes for this character. Nothing was written.
struct Unencodable
{
    UnencodableCharacter character;
};

// There wasn't enough memory to encode the text. Nothing was written.
struct OutOfMemory
{
};
}

using DocumentSaveResult =
    std::variant<DocumentSave::Saved, DocumentSave::Failed, DocumentSave::Unencodable, DocumentSave::OutOfMemory>;

enum class DiskStatus
{
    UNCHANGED,
    CHANGED,
    MISSING,
};

struct DiskCheckResult
{
    DiskStatus status = DiskStatus::UNCHANGED;

    // The file as it is now, which the document takes once the change has been dealt with. Empty when it's missing.
    std::optional<FileStamp> stamp;
};

// Loads, saves and checks documents, and is the clients' way to the engines that work on a document's text. Searching,
// replacing and diffing need the editor's text, which only a client can reach, so for those it passes the call on.
namespace DocumentManager
{
// Reads the file in the encoding given, or else the one EncodingEngine detects.
DocumentLoadResult load(const wxString& path, std::optional<Encoding> encoding = std::nullopt);

// Encoding works on a copy of the text, so saving a large document can run out of memory where opening it didn't.
DocumentSaveResult save(const DocumentModel& document, std::string_view text);

// The first character in the UTF-8 text that the encoding has no bytes for, as save() would report it.
std::optional<UnencodableCharacter> findUnencodable(std::string_view text, Encoding encoding);

// Compares the document's file with its stamp. A file that was already missing at the last check counts as unchanged
// while it stays missing, so its absence is reported once. A document without a file is always unchanged.
DiskCheckResult checkDisk(const DocumentModel& document);

// As FileResourceAccess describes them.
bool fileExists(const wxString& path);
bool isSameFile(const wxString& first, const wxString& second);

// Searching and replacing in the editor's UTF-8 text, as SearchEngine describes.
SearchResult findNext(std::string_view text, std::size_t from, const FindOptions& options);
SearchResult findPrevious(std::string_view text, std::size_t from, const FindOptions& options);
ReplacementResult findReplacement(std::string_view text, std::size_t start, std::size_t end,
                                  const FindOptions& options);
ReplaceResult listReplacements(std::string_view text, const FindOptions& options);

// As TextDiffEngine describes.
TextChange findChange(std::string_view before, std::string_view after);

// As LineEndingEngine describes.
LineEnding detectLineEnding(std::string_view text);

// Sets the document's modeline from the text, and its language from the modeline, or else as LanguageEngine detects
// it from the file name in the document's path, which is empty for a document that hasn't been saved.
void detectModelineAndLanguage(DocumentModel& document, std::string_view text);

// The lines detectModelineAndLanguage() reads, as ModelineEngine::buildExcerpt describes, so it can read them alone as
// a text changes.
std::string buildDetectionExcerpt(std::size_t lineCount, const LineReader& readLine);
}

//----------------------------------------------------------------------------------------------------------------------
