//----------------------------------------------------------------------------------------------------------------------
// Document Manager
//----------------------------------------------------------------------------------------------------------------------

#include <cstddef>
#include <cstdint>
#include <new>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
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

// Utils
#include "utils/overloaded.h"

//----------------------------------------------------------------------------------------------------------------------

namespace
{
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

DocumentLoadResult decodeFile(const wxString& path, std::string bytes, std::optional<Encoding> encoding,
                              const std::optional<FileStamp>& stamp)
{
    // Windows-1252 text can grow to three times its size as UTF-8, so the limit applies to the text.
    std::optional<DecodeResult> decoded = EncodingEngine::toUTF8(std::move(bytes), encoding);
    if(!decoded)
    {
        return DocumentLoad::TooLarge{};
    }

    DocumentLoad::Loaded loaded;
    loaded.unreadable = decoded->unreadable;
    loaded.document.path = path;
    loaded.document.encoding = decoded->encoding;
    loaded.document.fileEncoding = decoded->encoding;
    loaded.document.lineEnding = LineEndingEngine::detect(decoded->text);
    DocumentManager::detectModelineAndLanguage(loaded.document, decoded->text);
    loaded.document.stamp = stamp;
    loaded.text = std::move(decoded->text);
    return loaded;
}

DocumentLoadResult loadFile(const wxString& path, std::optional<Encoding> encoding)
{
    // Taken before reading, so a change made during the read shows up at the next check.
    const std::optional<FileStamp> stamp = FileResourceAccess::getStamp(path);

    FileLoadResult file = FileResourceAccess::load(path, MAX_FILE_SIZE);
    return std::visit(
        Overloaded{
            [&path, encoding, &stamp](FileLoad::Loaded& loaded)
            { return decodeFile(path, std::move(loaded.bytes), encoding, stamp); },
            [](const FileLoad::Missing& missing) -> DocumentLoadResult
            { return DocumentLoad::Failed{ missing.systemErrorCode }; },
            [](const FileLoad::Failed& failed) -> DocumentLoadResult
            { return DocumentLoad::Failed{ failed.systemErrorCode }; },
            [](const FileLoad::TooLarge&) -> DocumentLoadResult { return DocumentLoad::TooLarge{}; },
            [](const FileLoad::NotAFile&) -> DocumentLoadResult { return DocumentLoad::NotAFile{}; },
        },
        file);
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
        return DocumentLoad::OutOfMemory{};
    }
}

DocumentSaveResult DocumentManager::save(const DocumentModel& document, std::string_view text)
{
    // Encoding takes a copy of the text, and often a second, so a large file can run out of memory where opening it
    // didn't.
    std::optional<EncodeResult> encoded;
    try
    {
        encoded = EncodingEngine::fromUTF8(std::string(text), document.encoding);
    }
    catch(const std::bad_alloc&)
    {
        return DocumentSave::OutOfMemory{};
    }
    if(encoded->unencodable)
    {
        return DocumentSave::Unencodable{ *encoded->unencodable };
    }

    const FileSaveResult file = FileResourceAccess::save(document.path, encoded->bytes, FileAccess::USUAL);
    if(file.systemErrorCode)
    {
        return DocumentSave::Failed{ *file.systemErrorCode, file.writtenInPlace };
    }
    return DocumentSave::Saved{ FileResourceAccess::getStamp(document.path) };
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

ReplacementResult DocumentManager::findReplacement(std::string_view text, std::size_t start, std::size_t end,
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

void DocumentManager::detectModelineAndLanguage(DocumentModel& document, std::string_view text)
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

//----------------------------------------------------------------------------------------------------------------------
