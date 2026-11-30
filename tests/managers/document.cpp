//----------------------------------------------------------------------------------------------------------------------
// Document Manager Tests
//----------------------------------------------------------------------------------------------------------------------

#include <cerrno>
#include <doctest/doctest.h>
#include <string>
#include <sys/stat.h>
#include <utility>
#include <vector>

// Managers
#include "managers/document.h"

// Resource Access
#include "resource-access/file.h"

// Test Support
#include "support/temporaryFolder.h"

//----------------------------------------------------------------------------------------------------------------------

// The s suffix makes a std::string that keeps embedded NUL bytes.
using namespace std::string_literals;

//----------------------------------------------------------------------------------------------------------------------

TEST_CASE("a file opened and saved without edits keeps every byte")
{
    struct Fixture
    {
        std::string name;
        std::string bytes;
        Encoding encoding;
        LineEnding lineEnding;
    };

    const std::vector<Fixture> fixtures = {
        { "UTF-8 LF", "one\ntwo\n"s, Encoding::UTF8, LineEnding::LF },
        { "UTF-8 BOM CRLF", "\xEF\xBB\xBF" "one\r\ntwo"s, Encoding::UTF8_BOM, LineEnding::CRLF },
        { "UTF-16 LE CR", "\xFF\xFE" "a\0\r\0\x3D\xD8\x00\xDE"s, Encoding::UTF16LE_BOM, LineEnding::CR },
        { "UTF-16 BE LF", "\xFE\xFF" "\0a\0\n\0b"s, Encoding::UTF16BE_BOM, LineEnding::LF },
        { "Windows-1252 mixed", "caf\xE9\r\nna\xEF" "ve\n"s, Encoding::WINDOWS_1252, LineEnding::MIXED },
        { "UTF-16 without BOM", "a\0b\0"s, Encoding::UTF8, LineEnding::NONE },
        { "NUL bytes", "one\0two"s, Encoding::UTF8, LineEnding::NONE },
        { "empty", ""s, Encoding::UTF8, LineEnding::NONE },
    };

    const TemporaryFolder folder;
    for(const Fixture& fixture : fixtures)
    {
        INFO(fixture.name);
        const wxString path = folder.getPath(fixture.name + ".txt");
        createFile(path, fixture.bytes);

        DocumentLoadResult loaded = DocumentManager::load(path);
        CHECK_FALSE(loaded.systemErrorCode.has_value());
        CHECK_FALSE(loaded.tooLarge);
        CHECK(loaded.document.path == path);
        CHECK(loaded.document.encoding == fixture.encoding);
        CHECK(loaded.document.lineEnding == fixture.lineEnding);

        const DocumentSaveResult saved = DocumentManager::save(loaded.document, std::move(loaded.text));
        CHECK_FALSE(saved.systemErrorCode.has_value());
        CHECK_FALSE(saved.unencodable.has_value());
        CHECK(FileResourceAccess::load(path).bytes == fixture.bytes);
    }
}

TEST_CASE("load reports a file that can't be read")
{
    const TemporaryFolder folder;
    const DocumentLoadResult loaded = DocumentManager::load(folder.getPath("missing.txt"));
    CHECK(loaded.systemErrorCode == ENOENT);
    CHECK_FALSE(loaded.tooLarge);
    CHECK(loaded.text.empty());
}

TEST_CASE("save reports a character the document's encoding can't hold and writes nothing")
{
    const TemporaryFolder folder;
    const wxString path = folder.getPath("notes.txt");
    createFile(path, "caf\xE9"s);

    const DocumentLoadResult loaded = DocumentManager::load(path);
    REQUIRE(loaded.document.encoding == Encoding::WINDOWS_1252);

    const DocumentSaveResult saved = DocumentManager::save(loaded.document, loaded.text + "\xE2\x86\x92");
    REQUIRE(saved.unencodable.has_value());
    CHECK(saved.unencodable->offset == 5);
    CHECK(saved.unencodable->codePoint == U'→');
    CHECK_FALSE(saved.systemErrorCode.has_value());
    CHECK(FileResourceAccess::load(path).bytes == "caf\xE9"s);
}

TEST_CASE("save reports the system's error")
{
    const TemporaryFolder folder;
    const wxString path = folder.getPath("readOnly.txt");
    createFile(path, "old");
    chmod(path.fn_str(), 0444);

    DocumentModel document;
    document.path = path;

    const DocumentSaveResult saved = DocumentManager::save(document, "new");
    CHECK(saved.systemErrorCode == EACCES);
    CHECK_FALSE(saved.unencodable.has_value());
}

//----------------------------------------------------------------------------------------------------------------------
