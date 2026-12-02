//----------------------------------------------------------------------------------------------------------------------
// Document Manager Tests
//----------------------------------------------------------------------------------------------------------------------

#include <cerrno>
#include <doctest/doctest.h>
#include <string>
#include <string_view>
#include <sys/stat.h>
#include <utility>
#include <vector>
#include <wx/datetime.h>
#include <wx/filefn.h>
#include <wx/filename.h>

// Managers
#include "managers/document.h"

// Resource Access
#include "resource-access/file.h"

// Test Support
#include "support/temporaryFolder.h"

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

DocumentModel detectLanguage(const wxString& path, std::string_view text)
{
    DocumentModel document;
    document.path = path;
    DocumentManager::detectLanguage(document, text);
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

TEST_CASE("load detects the language from the file's name, or a shebang in its decoded text")
{
    const TemporaryFolder folder;
    const wxString python = folder.getPath(wxString::FromUTF8("caf\xC3\xA9.py"));
    createFile(python, "print()\n");
    CHECK(DocumentManager::load(python).document.language == Language::PYTHON);

    const wxString script = folder.getPath("build");
    createFile(script, "\xFF\xFE" "#\0!\0/\0b\0i\0n\0/\0s\0h\0\n\0"s);
    CHECK(DocumentManager::load(script).document.language == Language::SHELL);
}

TEST_CASE("detectLanguage reads the file name from a path, and a shebang without one")
{
    CHECK(detectLanguage("/projects/padish/CMakeLists.txt", "").language == Language::CMAKE);
    CHECK(detectLanguage("/projects/padish/main.rb", "#!/bin/sh\n").language == Language::RUBY);
    CHECK(detectLanguage("", "#!/usr/bin/env ruby\n").language == Language::RUBY);
    CHECK(detectLanguage("", "").language == Language::PLAIN_TEXT);
}

TEST_CASE("detectLanguage takes a modeline's language over the file name, unless it doesn't know the name")
{
    CHECK(detectLanguage("/projects/main.py", "# vim: ft=ruby\n").language == Language::RUBY);
    CHECK(detectLanguage("/projects/notes.txt", "-*- mode: python -*-\n").language == Language::PYTHON);

    const DocumentModel unknown = detectLanguage("/projects/main.py", "# vim: ft=cobol ts=2\n");
    CHECK(unknown.language == Language::PYTHON);
    CHECK(unknown.modeline.languageName == "cobol");
    CHECK(unknown.modeline.overrides.tabWidth == 2);
}

TEST_CASE("load reads the file's modeline")
{
    const TemporaryFolder folder;
    const wxString path = folder.getPath("notes.txt");
    createFile(path, "# -*- mode: ruby; tab-width: 2 -*-\nputs 1\n# vim: sw=4 et\n");

    const DocumentModel document = DocumentManager::load(path).document;
    CHECK(document.language == Language::RUBY);
    CHECK(document.modeline.overrides.tabWidth == 2);
    CHECK(document.modeline.overrides.indentUsingSpaces == true);
    CHECK(document.modeline.indentWidth == 4);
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
    CHECK_FALSE(saved.stamp.has_value());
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

    const DocumentModel document = DocumentManager::load(path).document;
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

    const DocumentModel document = DocumentManager::load(path).document;
    REQUIRE(wxRenameFile(replacement, path));
    CHECK(DocumentManager::checkDisk(document).status == DiskStatus::CHANGED);
}

TEST_CASE("checkDisk reports a deleted file once, and finds it again when it comes back")
{
    const TemporaryFolder folder;
    const wxString path = folder.getPath("notes.txt");
    createFile(path, "text");

    const DocumentModel document = DocumentManager::load(path).document;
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

    DocumentModel document = DocumentManager::load(path).document;
    const DocumentSaveResult saved = DocumentManager::save(document, "new");
    REQUIRE(saved.stamp.has_value());
    CHECK(DocumentManager::checkDisk(document).status == DiskStatus::CHANGED);

    document.stamp = saved.stamp;
    CHECK(DocumentManager::checkDisk(document).status == DiskStatus::UNCHANGED);
    CHECK(DocumentManager::checkDisk(DocumentModel{}).status == DiskStatus::UNCHANGED);
}

//----------------------------------------------------------------------------------------------------------------------
