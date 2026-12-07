//----------------------------------------------------------------------------------------------------------------------
// Document Manager
//----------------------------------------------------------------------------------------------------------------------

#include <climits>
#include <cstddef>
#include <cstdint>
#include <new>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <wx/filename.h>

// Managers
#include "managers/document.h"

// Engines
#include "engines/encoding.h"
#include "engines/language.h"
#include "engines/lineEnding.h"
#include "engines/modeline.h"
#include "engines/search.h"
#include "engines/textDiff.h"

// Resource Access
#include "resource-access/file.h"

//----------------------------------------------------------------------------------------------------------------------

namespace
{
// wxStyledTextCtrl addresses text with int positions.
constexpr std::size_t MAX_TEXT_SIZE = INT_MAX;

// UTF-16 text shrinks the most as UTF-8, to half its size less the byte order mark, so a larger file can't fit whatever
// its encoding. Checking first spares reading one that can't.
constexpr std::uint64_t MAX_FILE_SIZE = (2 * static_cast<std::uint64_t>(MAX_TEXT_SIZE)) + 2;

bool isSameStamp(const std::optional<FileStamp>& first, const std::optional<FileStamp>& second)
{
    if(!first || !second)
    {
        return !first && !second;
    }
    return first->modified == second->modified && first->size == second->size && first->index == second->index;
}

DocumentLoadResult loadFile(const wxString& path, std::optional<Encoding> encoding)
{
    DocumentLoadResult result;

    // Taken before reading, so a change made during the read shows up at the next check.
    const std::optional<FileStamp> stamp = FileResourceAccess::getStamp(path);

    FileLoadResult file = FileResourceAccess::load(path, MAX_FILE_SIZE);
    if(file.systemErrorCode)
    {
        result.systemErrorCode = file.systemErrorCode;
        return result;
    }
    if(file.tooLarge)
    {
        result.tooLarge = true;
        return result;
    }

    // Windows-1252 text can grow to three times its size as UTF-8, so the limit applies after converting.
    DecodedText decoded;
    std::optional<UnreadableBytes> unreadable;
    if(encoding)
    {
        DecodeResult chosen = EncodingEngine::decode(std::move(file.bytes), *encoding);
        decoded = DecodedText{ chosen.encoding, std::move(chosen.text) };
        unreadable = chosen.unreadable;
    }
    else
    {
        decoded = EncodingEngine::toUTF8(std::move(file.bytes));
    }
    if(decoded.text.size() > MAX_TEXT_SIZE)
    {
        result.tooLarge = true;
        return result;
    }

    result.unreadable = unreadable;
    result.document.path = path;
    result.document.encoding = decoded.encoding;
    result.document.fileEncoding = decoded.encoding;
    result.document.lineEnding = LineEndingEngine::detect(decoded.text);
    DocumentManager::detectLanguage(result.document, decoded.text);
    result.document.stamp = stamp;
    result.text = std::move(decoded.text);
    return result;
}
}

//----------------------------------------------------------------------------------------------------------------------

DocumentLoadResult DocumentManager::load(const wxString& path, std::optional<Encoding> encoding)
{
    // A 32-bit build runs out of address space long before the size limit, at a size that depends on what else is
    // open.
    try
    {
        return loadFile(path, encoding);
    }
    catch(const std::bad_alloc&)
    {
        DocumentLoadResult result;
        result.outOfMemory = true;
        return result;
    }
}

DocumentSaveResult DocumentManager::save(const DocumentModel& document, std::string_view text)
{
    DocumentSaveResult result;

    // Encoding takes a copy of the text, and often a second, so a large file can run out of memory where opening it
    // didn't.
    std::optional<EncodeResult> encoded;
    try
    {
        encoded = EncodingEngine::fromUTF8(std::string(text), document.encoding);
    }
    catch(const std::bad_alloc&)
    {
        result.outOfMemory = true;
        return result;
    }
    if(encoded->unencodable)
    {
        result.unencodable = encoded->unencodable;
        return result;
    }

    const FileSaveResult file = FileResourceAccess::save(document.path, encoded->bytes);
    result.systemErrorCode = file.systemErrorCode;
    result.writtenInPlace = file.writtenInPlace;
    if(!file.systemErrorCode)
    {
        result.stamp = FileResourceAccess::getStamp(document.path);
    }
    return result;
}

std::optional<UnencodableCharacter> DocumentManager::findUnencodable(std::string_view text, Encoding encoding)
{
    return EncodingEngine::findUnencodable(text, encoding);
}

DiskCheckResult DocumentManager::checkDisk(const DocumentModel& document)
{
    if(document.path.empty())
    {
        return {};
    }

    const std::optional<FileStamp> stamp = FileResourceAccess::getStamp(document.path);
    if(isSameStamp(stamp, document.stamp))
    {
        return { DiskStatus::UNCHANGED, stamp };
    }
    if(!stamp)
    {
        return { DiskStatus::MISSING, std::nullopt };
    }
    return { DiskStatus::CHANGED, stamp };
}

bool DocumentManager::fileExists(const wxString& path)
{
    return FileResourceAccess::exists(path);
}

bool DocumentManager::isSameFile(const wxString& first, const wxString& second)
{
    return FileResourceAccess::isSameFile(first, second);
}

SearchResult DocumentManager::findNext(std::string_view text, std::size_t from, const FindOptions& options)
{
    return SearchEngine::findNext(text, from, options);
}

SearchResult DocumentManager::findPrevious(std::string_view text, std::size_t from, const FindOptions& options)
{
    return SearchEngine::findPrevious(text, from, options);
}

ReplaceResult DocumentManager::findReplacement(std::string_view text, std::size_t start, std::size_t end,
                                               const FindOptions& options)
{
    return SearchEngine::findReplacement(text, start, end, options);
}

ReplaceResult DocumentManager::listReplacements(std::string_view text, const FindOptions& options)
{
    return SearchEngine::listReplacements(text, options);
}

TextChange DocumentManager::findChange(std::string_view before, std::string_view after)
{
    return TextDiffEngine::findChange(before, after);
}

LineEnding DocumentManager::detectLineEnding(std::string_view text)
{
    return LineEndingEngine::detect(text);
}

void DocumentManager::detectLanguage(DocumentModel& document, std::string_view text)
{
    document.modeline = ModelineEngine::parse(text);
    std::optional<Language> language;
    if(document.modeline.languageName)
    {
        language = LanguageEngine::fromModelineName(*document.modeline.languageName);
    }
    document.language =
        language.value_or(LanguageEngine::detect(wxFileName(document.path).GetFullName().utf8_string(), text));
}

std::string DocumentManager::buildDetectionExcerpt(std::size_t lineCount, const LineReader& readLine)
{
    return ModelineEngine::buildExcerpt(lineCount, readLine);
}

std::vector<Language> DocumentManager::listLanguages()
{
    return LanguageEngine::listLanguages();
}

//----------------------------------------------------------------------------------------------------------------------
