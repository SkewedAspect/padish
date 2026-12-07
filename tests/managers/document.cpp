//----------------------------------------------------------------------------------------------------------------------
// Document Manager Tests
//----------------------------------------------------------------------------------------------------------------------

#include <cerrno>
#include <doctest/doctest.h>
#include <optional>
#include <string>
#include <string_view>
#include <sys/stat.h>
#include <unistd.h>
#include <utility>
#include <variant>
#include <vector>
#include <wx/datetime.h>
#include <wx/filefn.h>
#include <wx/filename.h>

// Managers
#include "managers/document.h"

// Test Support
#include "support/temporaryFolder.h"
#include "support/variant.h"

//----------------------------------------------------------------------------------------------------------------------

// The s suffix makes a std::string that keeps embedded NUL bytes.
using namespace std::string_literals;

namespace
{
// Linux reads the time for a file's modification from a clock that moves in steps of a few milliseconds, so two writes
// in a row can share it. A time years ago makes the next write change it.
void setOldModifiedTime(const wxString& path)
{
    const wxDateTime old(1, wxDateTime::Jan, 2020);
    REQUIRE(wxFileName(path).SetTimes(&old, &old, nullptr));
}

// The document as the user has seen it after a check.
DocumentModel takeStamp(DocumentModel document, const DiskCheckResult& checked)
{
    document.stamp = checked.stamp;
    return document;
}

DocumentModel detectModelineAndLanguage(const wxString& path, std::string_view text)
{
    DocumentModel document;
    document.path = path;
    DocumentManager::detectModelineAndLanguage(document, text);
    return document;
}
}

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

        const auto loaded = requireAlternative<DocumentLoad::Loaded>(DocumentManager::load(path));
        CHECK(loaded.document.path == path);
        CHECK(loaded.document.encoding == fixture.encoding);
        CHECK(loaded.document.lineEnding == fixture.lineEnding);

        CHECK(std::holds_alternative<DocumentSave::Saved>(DocumentManager::save(loaded.document, loaded.text)));
        CHECK(readFile(path) == fixture.bytes);
    }
}

TEST_CASE("load reports a file that can't be read")
{
    const TemporaryFolder folder;
    const DocumentLoadResult result = DocumentManager::load(folder.getPath("missing.txt"));
    CHECK(requireAlternative<DocumentLoad::Failed>(result).systemErrorCode == ENOENT);
}

TEST_CASE("load refuses a file too large for any encoding to fit, without reading it")
{
    const TemporaryFolder folder;
    const wxString path = folder.getPath("huge.bin");
    createFile(path, "");

    // A sparse file: 5 GB long, with nothing written, so it takes no space and reading it would take minutes.
    constexpr off_t fiveGigabytes = static_cast<off_t>(5) * 1024 * 1024 * 1024;
    REQUIRE(truncate(path.fn_str(), fiveGigabytes) == 0);

    CHECK(std::holds_alternative<DocumentLoad::TooLarge>(DocumentManager::load(path)));
}

TEST_CASE("load reads a file in the encoding it's given, and says where bytes couldn't be read")
{
    const TemporaryFolder folder;
    const wxString path = folder.getPath("stray.txt");
    createFile(path, "caf\xE9 au lait\nna\xC3\xAFve\n");

    const auto detected = requireAlternative<DocumentLoad::Loaded>(DocumentManager::load(path));
    CHECK(detected.document.encoding == Encoding::WINDOWS_1252);
    CHECK(detected.document.fileEncoding == Encoding::WINDOWS_1252);
    CHECK_FALSE(detected.unreadable);

    const auto chosen = requireAlternative<DocumentLoad::Loaded>(DocumentManager::load(path, Encoding::UTF8));
    CHECK(chosen.document.encoding == Encoding::UTF8);
    CHECK(chosen.document.fileEncoding == Encoding::UTF8);
    CHECK(chosen.text == "caf\xEF\xBF\xBD au lait\nna\xC3\xAFve\n");
    CHECK(chosen.document.lineEnding == LineEnding::LF);
    REQUIRE(chosen.document.stamp.has_value());
    CHECK(chosen.document.stamp->size == 20);
    REQUIRE(chosen.unreadable);
    CHECK(chosen.unreadable->count == 1);
    CHECK(chosen.unreadable->firstOffset == 3);
}

TEST_CASE("load as UTF-8 keeps a file's UTF-8 BOM, so saving writes it again")
{
    const TemporaryFolder folder;
    const wxString path = folder.getPath("bom.txt");
    createFile(path, "\xEF\xBB\xBFna\xC3\xAFve");

    const auto loaded = requireAlternative<DocumentLoad::Loaded>(DocumentManager::load(path, Encoding::UTF8));
    CHECK(loaded.text == "na\xC3\xAFve");
    CHECK(loaded.document.encoding == Encoding::UTF8_BOM);
    CHECK(loaded.document.fileEncoding == Encoding::UTF8_BOM);
    CHECK_FALSE(loaded.unreadable);
}

TEST_CASE("load in the encoding detection would choose reads the file the same")
{
    const TemporaryFolder folder;
    for(const auto& [name, bytes] : {
            std::pair{ "utf8.txt", "na\xC3\xAFve"s },
            std::pair{ "bom.txt", "\xEF\xBB\xBFna\xC3\xAFve"s },
            std::pair{ "little.txt", "\xFF\xFEn\0a\0\xEF\0"s },
            std::pair{ "big.txt", "\xFE\xFF\0n\0a\0\xEF"s },
            std::pair{ "windows.txt", "na\xEFve"s },
        })
    {
        // INFO captures what it's given, and C++17 can't capture a structured binding.
        const char* fileName = name;
        INFO(fileName);
        const wxString path = folder.getPath(fileName);
        createFile(path, bytes);
        const auto detected = requireAlternative<DocumentLoad::Loaded>(DocumentManager::load(path));
        const auto chosen =
            requireAlternative<DocumentLoad::Loaded>(DocumentManager::load(path, detected.document.encoding));
        CHECK(chosen.text == detected.text);
        CHECK(chosen.document.encoding == detected.document.encoding);
        CHECK_FALSE(chosen.unreadable);
    }
}

TEST_CASE("findUnencodable finds the first character an encoding has no byte for")
{
    const std::string text = "caf\xC3\xA9 \xF0\x9F\x98\x80 \xE2\x98\x83";
    for(const Encoding encoding : { Encoding::UTF8, Encoding::UTF8_BOM, Encoding::UTF16LE_BOM, Encoding::UTF16BE_BOM })
    {
        INFO(static_cast<int>(encoding));
        CHECK_FALSE(DocumentManager::findUnencodable(text, encoding));
    }

    const std::optional<UnencodableCharacter> unencodable =
        DocumentManager::findUnencodable(text, Encoding::WINDOWS_1252);
    REQUIRE(unencodable);
    CHECK(unencodable->offset == 6);
    CHECK(unencodable->codePoint == 0x1F600);
}

TEST_CASE("load detects the language from the file's name, or a shebang in its decoded text")
{
    const TemporaryFolder folder;
    const wxString python = folder.getPath(wxString::FromUTF8("caf\xC3\xA9.py"));
    createFile(python, "print()\n");
    CHECK(requireAlternative<DocumentLoad::Loaded>(DocumentManager::load(python)).document.language ==
          Language::PYTHON);

    const wxString script = folder.getPath("build");
    createFile(script, "\xFF\xFE" "#\0!\0/\0b\0i\0n\0/\0s\0h\0\n\0"s);
    CHECK(requireAlternative<DocumentLoad::Loaded>(DocumentManager::load(script)).document.language == Language::SHELL);
}

TEST_CASE("detectModelineAndLanguage reads the file name from a path, and a shebang without one")
{
    CHECK(detectModelineAndLanguage("/projects/padish/CMakeLists.txt", "").language == Language::CMAKE);
    CHECK(detectModelineAndLanguage("/projects/padish/main.rb", "#!/bin/sh\n").language == Language::RUBY);
    CHECK(detectModelineAndLanguage("", "#!/usr/bin/env ruby\n").language == Language::RUBY);
    CHECK(detectModelineAndLanguage("", "").language == Language::PLAIN_TEXT);
}

TEST_CASE("detectModelineAndLanguage takes a modeline's language over the file name, unless it doesn't know the name")
{
    CHECK(detectModelineAndLanguage("/projects/main.py", "# vim: ft=ruby\n").language == Language::RUBY);
    CHECK(detectModelineAndLanguage("/projects/notes.txt", "-*- mode: python -*-\n").language == Language::PYTHON);

    const DocumentModel unknown = detectModelineAndLanguage("/projects/main.py", "# vim: ft=cobol ts=2\n");
    CHECK(unknown.language == Language::PYTHON);
    CHECK(unknown.modeline.languageName == "cobol");
    CHECK(unknown.modeline.overrides.tabWidth == 2);
}

TEST_CASE("load reads the file's modeline")
{
    const TemporaryFolder folder;
    const wxString path = folder.getPath("notes.txt");
    createFile(path, "# -*- mode: ruby; tab-width: 2 -*-\nputs 1\n# vim: sw=4 et\n");

    const DocumentModel document = requireAlternative<DocumentLoad::Loaded>(DocumentManager::load(path)).document;
    CHECK(document.language == Language::RUBY);
    CHECK(document.modeline.overrides.tabWidth == 2);
    CHECK(document.modeline.overrides.useSpacesForIndent == true);
    CHECK(document.modeline.indentWidth == 4);
}

TEST_CASE("save reports a character the document's encoding can't hold and writes nothing")
{
    const TemporaryFolder folder;
    const wxString path = folder.getPath("notes.txt");
    createFile(path, "caf\xE9"s);

    const auto loaded = requireAlternative<DocumentLoad::Loaded>(DocumentManager::load(path));
    REQUIRE(loaded.document.encoding == Encoding::WINDOWS_1252);

    const auto unencodable = requireAlternative<DocumentSave::Unencodable>(
        DocumentManager::save(loaded.document, loaded.text + "\xE2\x86\x92"));
    CHECK(unencodable.character.offset == 5);
    CHECK(unencodable.character.codePoint == U'→');
    CHECK(readFile(path) == "caf\xE9"s);
}

TEST_CASE("save reports the system's error")
{
    const TemporaryFolder folder;
    const wxString path = folder.getPath("readOnly.txt");
    createFile(path, "old");
    chmod(path.fn_str(), 0444);

    DocumentModel document;
    document.path = path;

    const auto failed = requireAlternative<DocumentSave::Failed>(DocumentManager::save(document, "new"));
    CHECK(failed.systemErrorCode == EACCES);
    CHECK_FALSE(failed.writtenInPlace);
}

//----------------------------------------------------------------------------------------------------------------------
// Changes on disk
//----------------------------------------------------------------------------------------------------------------------

TEST_CASE("checkDisk finds a file rewritten in place, even at the same size")
{
    const TemporaryFolder folder;
    const wxString path = folder.getPath("notes.txt");
    createFile(path, "first");
    setOldModifiedTime(path);

    const DocumentModel document = requireAlternative<DocumentLoad::Loaded>(DocumentManager::load(path)).document;
    CHECK(DocumentManager::checkDisk(document).status == DiskStatus::UNCHANGED);

    createFile(path, "other");
    const DiskCheckResult sameSize = DocumentManager::checkDisk(document);
    CHECK(sameSize.status == DiskStatus::CHANGED);
    CHECK(DocumentManager::checkDisk(takeStamp(document, sameSize)).status == DiskStatus::UNCHANGED);

    setOldModifiedTime(path);
    const DocumentModel seen = takeStamp(document, DocumentManager::checkDisk(document));
    createFile(path, "longer text");
    setOldModifiedTime(path);
    const DiskCheckResult longer = DocumentManager::checkDisk(seen);
    CHECK(longer.status == DiskStatus::CHANGED);
    REQUIRE(longer.stamp.has_value());
    CHECK(longer.stamp->size == 11);
}

TEST_CASE("checkDisk finds a file replaced by another renamed over it")
{
    const TemporaryFolder folder;
    const wxString path = folder.getPath("notes.txt");
    const wxString replacement = folder.getPath("replacement.txt");
    createFile(path, "same");
    createFile(replacement, "same");
    setOldModifiedTime(path);
    setOldModifiedTime(replacement);

    const DocumentModel document = requireAlternative<DocumentLoad::Loaded>(DocumentManager::load(path)).document;
    REQUIRE(wxRenameFile(replacement, path));
    CHECK(DocumentManager::checkDisk(document).status == DiskStatus::CHANGED);
}

TEST_CASE("checkDisk reports a deleted file once, and finds it again when it comes back")
{
    const TemporaryFolder folder;
    const wxString path = folder.getPath("notes.txt");
    createFile(path, "text");

    const DocumentModel document = requireAlternative<DocumentLoad::Loaded>(DocumentManager::load(path)).document;
    REQUIRE(wxRemoveFile(path));
    const DiskCheckResult missing = DocumentManager::checkDisk(document);
    CHECK(missing.status == DiskStatus::MISSING);
    CHECK_FALSE(missing.stamp.has_value());

    const DocumentModel seen = takeStamp(document, missing);
    CHECK(DocumentManager::checkDisk(seen).status == DiskStatus::UNCHANGED);

    createFile(path, "back");
    CHECK(DocumentManager::checkDisk(seen).status == DiskStatus::CHANGED);
}

TEST_CASE("checkDisk finds a saved file unchanged, and an untitled document always")
{
    const TemporaryFolder folder;
    const wxString path = folder.getPath("notes.txt");
    createFile(path, "old");
    setOldModifiedTime(path);

    DocumentModel document = requireAlternative<DocumentLoad::Loaded>(DocumentManager::load(path)).document;
    const auto saved = requireAlternative<DocumentSave::Saved>(DocumentManager::save(document, "new"));
    REQUIRE(saved.stamp.has_value());
    CHECK(DocumentManager::checkDisk(document).status == DiskStatus::CHANGED);

    document.stamp = saved.stamp;
    CHECK(DocumentManager::checkDisk(document).status == DiskStatus::UNCHANGED);
    CHECK(DocumentManager::checkDisk(DocumentModel{}).status == DiskStatus::UNCHANGED);
}

//----------------------------------------------------------------------------------------------------------------------
