//----------------------------------------------------------------------------------------------------------------------
// Language Engine Tests
//----------------------------------------------------------------------------------------------------------------------

#include <cstddef>
#include <doctest/doctest.h>
#include <set>
#include <string>
#include <string_view>
#include <vector>

// Engines
#include "engines/language.h"

//----------------------------------------------------------------------------------------------------------------------

namespace
{
struct DetectCase
{
    std::string fileName;
    std::string text;
    Language language;
};

void checkDetect(const std::vector<DetectCase>& cases)
{
    for(const DetectCase& detectCase : cases)
    {
        INFO(detectCase.fileName, " / ", detectCase.text);
        CHECK(LanguageEngine::detect(detectCase.fileName, detectCase.text) == detectCase.language);
    }
}
}

//----------------------------------------------------------------------------------------------------------------------

TEST_CASE("detect knows a language by its file name's extension, in any case")
{
    checkDetect({
        { "main.cpp", "", Language::CPP },
        { "Main.CPP", "", Language::CPP },
        { "editorFrame.h", "", Language::CPP },
        { "parse.c", "", Language::C },
        { "Program.cs", "", Language::CSHARP },
        { "deps.cmake", "", Language::CMAKE },
        { "style.css", "", Language::CSS },
        { "fix.patch", "", Language::DIFF },
        { "main.go", "", Language::GO },
        { "index.htm", "", Language::HTML },
        { "setup.cfg", "", Language::INI },
        { "App.java", "", Language::JAVA },
        { "module.mjs", "", Language::JAVASCRIPT },
        { "package.json", "", Language::JSON },
        { "init.lua", "", Language::LUA },
        { "rules.mk", "", Language::MAKEFILE },
        { "README.md", "", Language::MARKDOWN },
        { "Util.pm", "", Language::PERL },
        { "index.php", "", Language::PHP },
        { "build.ps1", "", Language::POWERSHELL },
        { "stubs.pyi", "", Language::PYTHON },
        { "Rakefile.rb", "", Language::RUBY },
        { "lib.rs", "", Language::RUST },
        { "install.sh", "", Language::SHELL },
        { "query.sql", "", Language::SQL },
        { "View.swift", "", Language::SWIFT },
        { "Cargo.toml", "", Language::TOML },
        { "App.tsx", "", Language::TYPESCRIPT },
        { "icon.svg", "", Language::XML },
        { "ci.yml", "", Language::YAML },
        { "run.cmd", "", Language::BATCH },
    });
}

TEST_CASE("detect knows file names that have no extension of their own")
{
    checkDetect({
        { "Makefile", "", Language::MAKEFILE },
        { "makefile", "", Language::MAKEFILE },
        { "GNUmakefile", "", Language::MAKEFILE },
        { "CMakeLists.txt", "", Language::CMAKE },
        { ".bashrc", "", Language::SHELL },
        { ".zshrc", "", Language::SHELL },
        { "Gemfile", "", Language::RUBY },
    });
}

TEST_CASE("detect reads the interpreter from a shebang on the first line")
{
    checkDetect({
        { "build", "#!/usr/bin/env python3", Language::PYTHON },
        { "build", "#!/usr/bin/python3.12 -u", Language::PYTHON },
        { "build", "#!/bin/sh", Language::SHELL },
        { "build", "#! /bin/bash\r", Language::SHELL },
        { "build", "#!/bin/zsh -f", Language::SHELL },
        { "build", "#!/usr/bin/env -S node --no-warnings", Language::JAVASCRIPT },
        { "build", "#!/usr/local/bin/ruby -w", Language::RUBY },
        { "build", "#!/usr/bin/perl", Language::PERL },
        { "build", "#!/usr/bin/env lua5.4", Language::LUA },
        { "build", "#!/usr/bin/env pwsh", Language::POWERSHELL },
        { "", "#!/usr/bin/env python3", Language::PYTHON },
        { "build", "#!/bin/sh\nexec python3 \"$0\"\n", Language::SHELL },
        { "build", "#!/usr/bin/env\npython3\n", Language::PLAIN_TEXT },
        { "build", "\n#!/usr/bin/env python3\n", Language::PLAIN_TEXT },
    });
}

TEST_CASE("detect prefers the extension over a shebang, and otherwise gives plain text")
{
    checkDetect({
        { "script.rb", "#!/usr/bin/env python3", Language::RUBY },
        { "notes.txt", "", Language::PLAIN_TEXT },
        { "README", "Read me first", Language::PLAIN_TEXT },
        { "archive.tar.gz", "", Language::PLAIN_TEXT },
        { "", "", Language::PLAIN_TEXT },
        { "build", "#!/usr/bin/env tclsh", Language::PLAIN_TEXT },
        { "build", "#!", Language::PLAIN_TEXT },
        { "build", "#!/usr/bin/env", Language::PLAIN_TEXT },
    });
}

TEST_CASE("listLanguages gives every language once, in the enum's order")
{
    const std::vector<Language> languages = LanguageEngine::listLanguages();
    REQUIRE(languages.size() == static_cast<std::size_t>(Language::YAML) + 1);
    for(std::size_t index = 0; index < languages.size(); ++index)
    {
        CHECK(languages[index] == static_cast<Language>(index));
    }
}

TEST_CASE("every language's key reads back as the same language")
{
    std::set<std::string_view> keys;
    for(const Language language : LanguageEngine::listLanguages())
    {
        const std::string_view key = LanguageEngine::toKey(language);
        INFO(key);
        CHECK(LanguageEngine::fromKey(key) == language);
        CHECK(keys.insert(key).second);
    }
    CHECK_FALSE(LanguageEngine::fromKey("cobol").has_value());
    CHECK_FALSE(LanguageEngine::fromKey("").has_value());
}

TEST_CASE("fromModelineName reads vim's filetypes and Emacs's mode names")
{
    struct NameCase
    {
        const char* name;
        Language language;
    };

    for(const NameCase& nameCase : {
            NameCase{ "text", Language::PLAIN_TEXT },   NameCase{ "fundamental", Language::PLAIN_TEXT },
            NameCase{ "dosbatch", Language::BATCH },    NameCase{ "cpp", Language::CPP },
            NameCase{ "c++", Language::CPP },           NameCase{ "C++", Language::CPP },
            NameCase{ "cs", Language::CSHARP },         NameCase{ "csharp", Language::CSHARP },
            NameCase{ "dosini", Language::INI },        NameCase{ "conf", Language::INI },
            NameCase{ "js", Language::JAVASCRIPT },     NameCase{ "make", Language::MAKEFILE },
            NameCase{ "makefile", Language::MAKEFILE }, NameCase{ "ps1", Language::POWERSHELL },
            NameCase{ "sh", Language::SHELL },          NameCase{ "shell-script", Language::SHELL },
            NameCase{ "nxml", Language::XML },          NameCase{ "python", Language::PYTHON },
            NameCase{ "Python", Language::PYTHON },
        })
    {
        INFO(nameCase.name);
        CHECK(LanguageEngine::fromModelineName(nameCase.name) == nameCase.language);
    }
}

TEST_CASE("fromModelineName reads every language's key")
{
    for(const Language language : LanguageEngine::listLanguages())
    {
        INFO(LanguageEngine::toKey(language));
        CHECK(LanguageEngine::fromModelineName(LanguageEngine::toKey(language)) == language);
    }
}

TEST_CASE("fromModelineName takes vim's first dotted filetype and drops Emacs's -ts")
{
    CHECK(LanguageEngine::fromModelineName("cpp.doxygen") == Language::CPP);
    CHECK(LanguageEngine::fromModelineName("python-ts") == Language::PYTHON);
    CHECK(LanguageEngine::fromModelineName("c++-ts") == Language::CPP);
}

TEST_CASE("fromModelineName gives nothing for a name it doesn't know")
{
    CHECK_FALSE(LanguageEngine::fromModelineName("cobol").has_value());
    CHECK_FALSE(LanguageEngine::fromModelineName("").has_value());
    CHECK_FALSE(LanguageEngine::fromModelineName("off").has_value());
}

//----------------------------------------------------------------------------------------------------------------------
