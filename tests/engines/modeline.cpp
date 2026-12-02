//----------------------------------------------------------------------------------------------------------------------
// Modeline Engine Tests
//
// The rules come from vim's ":help modeline" and from set-auto-mode and hack-local-variables-prop-line in Emacs's
// lisp/files.el.
//----------------------------------------------------------------------------------------------------------------------

#include <doctest/doctest.h>
#include <optional>
#include <string>

// Engines
#include "engines/modeline.h"

//----------------------------------------------------------------------------------------------------------------------

namespace
{
std::string buildLines(int count)
{
    std::string text;
    for(int line = 1; line <= count; ++line)
    {
        text += "line " + std::to_string(line) + "\n";
    }
    return text;
}
}

//----------------------------------------------------------------------------------------------------------------------
// vim
//----------------------------------------------------------------------------------------------------------------------

TEST_CASE("a vim modeline sets the tab width, indent width, indentation and word wrap")
{
    const ModelineModel modeline = ModelineEngine::parse("// vim: ts=4 sw=2 et nowrap\nint x;\n");
    CHECK(modeline.overrides.tabWidth == 4);
    CHECK(modeline.indentWidth == 2);
    CHECK(modeline.overrides.indentUsingSpaces == true);
    CHECK(modeline.overrides.useWordWrap == false);
    CHECK_FALSE(modeline.overrides.showLineNumbers);
    CHECK_FALSE(modeline.languageName);
}

TEST_CASE("vim's long option names and colons between options work too")
{
    const ModelineModel modeline = ModelineEngine::parse("# vi:noexpandtab:tabstop=8:shiftwidth=4 wrap\n");
    CHECK(modeline.overrides.tabWidth == 8);
    CHECK(modeline.indentWidth == 4);
    CHECK(modeline.overrides.indentUsingSpaces == false);
    CHECK(modeline.overrides.useWordWrap == true);
}

TEST_CASE("the set form ends at its colon, and needs one")
{
    CHECK(ModelineEngine::parse("/* vim: set ts=4 noet: */\n").overrides.tabWidth == 4);
    CHECK(ModelineEngine::parse("/* vim: se ts=3 : ts=5 */\n").overrides.tabWidth == 3);
    CHECK_FALSE(ModelineEngine::parse("# vim: set ts=4\n").overrides.tabWidth);
}

TEST_CASE("the first form reads the rest of the line, skipping what it doesn't know")
{
    const ModelineModel modeline = ModelineEngine::parse("/* vi:ts=4:ai: */\n");
    CHECK(modeline.overrides.tabWidth == 4);
}

TEST_CASE("Vim with a capital V needs the set form")
{
    CHECK_FALSE(ModelineEngine::parse("# Vim: ts=4\n").overrides.tabWidth);
    CHECK(ModelineEngine::parse("# Vim: set ts=4 :\n").overrides.tabWidth == 4);
}

TEST_CASE("the marker needs a blank before it, except vi: and vim: at the start of a line")
{
    CHECK(ModelineEngine::parse("vim: ts=4\n").overrides.tabWidth == 4);
    CHECK(ModelineEngine::parse("vi: ts=4\n").overrides.tabWidth == 4);
    CHECK(ModelineEngine::parse("#\tex: ts=4\n").overrides.tabWidth == 4);
    CHECK_FALSE(ModelineEngine::parse("ex: ts=4\n").overrides.tabWidth);
    CHECK_FALSE(ModelineEngine::parse("# lex: ts=4\n").overrides.tabWidth);
    CHECK_FALSE(ModelineEngine::parse("#vim: ts=4\n").overrides.tabWidth);
}

TEST_CASE("a versioned modeline applies as it would in Vim 9.1")
{
    CHECK(ModelineEngine::parse("/* vim700: set ts=4 : */\n").overrides.tabWidth == 4);
    CHECK(ModelineEngine::parse("/* vim>702: set ts=4 : */\n").overrides.tabWidth == 4);
    CHECK(ModelineEngine::parse("/* vim=901: set ts=4 : */\n").overrides.tabWidth == 4);
    CHECK_FALSE(ModelineEngine::parse("/* vim<700: set ts=4 : */\n").overrides.tabWidth);
    CHECK_FALSE(ModelineEngine::parse("/* vim1000: set ts=4 : */\n").overrides.tabWidth);
    CHECK_FALSE(ModelineEngine::parse("/* vim 700: set ts=4 : */\n").overrides.tabWidth);
}

TEST_CASE("a backslash keeps a colon in a value")
{
    // One option, tags=a:ts=8, rather than tags=a\ and ts=8.
    CHECK_FALSE(ModelineEngine::parse("# vim: tags=a\\:ts=8\n").overrides.tabWidth);
    CHECK(ModelineEngine::parse("# vim: tags=a\\:b:ts=4\n").overrides.tabWidth == 4);
}

TEST_CASE("filetype and syntax name the language")
{
    CHECK(ModelineEngine::parse("# vim: ft=python\n").languageName == "python");
    CHECK(ModelineEngine::parse("# vim: set filetype=ruby :\n").languageName == "ruby");
    CHECK(ModelineEngine::parse("# vim: syn=sh\n").languageName == "sh");
    CHECK(ModelineEngine::parse("# vim: syntax=perl\n").languageName == "perl");
}

TEST_CASE("widths outside 1 to 32 and words that aren't numbers are skipped")
{
    for(const char* text : { "# vim: ts=0\n", "# vim: ts=33\n", "# vim: ts=four\n", "# vim: ts=4x\n", "# vim: ts=\n" })
    {
        INFO(text);
        CHECK_FALSE(ModelineEngine::parse(text).overrides.tabWidth);
    }
}

TEST_CASE("shiftwidth=0 follows the tab width, even after an earlier modeline set it")
{
    const ModelineModel modeline = ModelineEngine::parse("# vim: sw=4\n# vim: sw=0 ts=8\n");
    CHECK_FALSE(modeline.indentWidth);
    CHECK(modeline.overrides.tabWidth == 8);
}

TEST_CASE("modelines are read from the first and last five lines, and later ones win")
{
    std::string text = "# vim: ts=2 sw=2\n" + buildLines(10) + "# vim: ts=4\n";
    const ModelineModel modeline = ModelineEngine::parse(text);
    CHECK(modeline.overrides.tabWidth == 4);
    CHECK(modeline.indentWidth == 2);

    // Line 6 of 12 is neither in the first five nor the last five.
    text = buildLines(5) + "# vim: ts=3\n" + buildLines(6);
    CHECK_FALSE(ModelineEngine::parse(text).overrides.tabWidth);

    // Line 7 of 11 is in the last five.
    text = buildLines(6) + "# vim: ts=3\n" + buildLines(4);
    CHECK(ModelineEngine::parse(text).overrides.tabWidth == 3);
}

TEST_CASE("a final line break doesn't start another line")
{
    // With the break counted as a sixth line, the modeline would be outside the last five.
    const std::string text = buildLines(5) + "# vim: ts=3\n" + buildLines(4);
    CHECK(ModelineEngine::parse(text).overrides.tabWidth == 3);
}

TEST_CASE("CRLF and CR line breaks end lines too")
{
    CHECK(ModelineEngine::parse("# vim: ts=4\r\nx\r\n").overrides.tabWidth == 4);
    CHECK(ModelineEngine::parse("x\r# vim: ts=4\rx\r").overrides.tabWidth == 4);
    CHECK(ModelineEngine::parse("x\r\nx\r\n# vim: ts=4").overrides.tabWidth == 4);
}

TEST_CASE("a text without modelines sets nothing")
{
    for(const char* text : { "", "\n", "int x;", "a\nb\nc\n" })
    {
        INFO(text);
        const ModelineModel modeline = ModelineEngine::parse(text);
        CHECK_FALSE(modeline.overrides.tabWidth);
        CHECK_FALSE(modeline.overrides.indentUsingSpaces);
        CHECK_FALSE(modeline.overrides.useWordWrap);
        CHECK_FALSE(modeline.indentWidth);
        CHECK_FALSE(modeline.languageName);
    }
}

//----------------------------------------------------------------------------------------------------------------------
// Emacs
//----------------------------------------------------------------------------------------------------------------------

TEST_CASE("an Emacs -*- line sets the mode, tab width and indentation")
{
    const ModelineModel modeline =
        ModelineEngine::parse("# -*- mode: Python; tab-width: 4; indent-tabs-mode: nil -*-\nx = 1\n");
    CHECK(modeline.languageName == "python");
    CHECK(modeline.overrides.tabWidth == 4);
    CHECK(modeline.overrides.indentUsingSpaces == true);
    CHECK_FALSE(modeline.indentWidth);
}

TEST_CASE("indent-tabs-mode other than nil indents with tabs")
{
    CHECK(ModelineEngine::parse("/* -*- indent-tabs-mode: t -*- */\n").overrides.indentUsingSpaces == false);
}

TEST_CASE("an Emacs -*- line without a colon is the mode's name")
{
    CHECK(ModelineEngine::parse("/* -*- C++ -*- */\n").languageName == "c++");
    CHECK(ModelineEngine::parse(";-*-Lisp-*-\n").languageName == "lisp");
}

TEST_CASE("an Emacs -*- line with only other variables names no mode")
{
    const ModelineModel modeline = ModelineEngine::parse("# -*- coding: utf-8 -*-\nimport os\n");
    CHECK_FALSE(modeline.languageName);
    CHECK_FALSE(modeline.overrides.tabWidth);
}

TEST_CASE("the -*- line is the first line that isn't blank, or the second after #! or '\\\"")
{
    CHECK(ModelineEngine::parse("\n\n  # -*- ruby -*-\n").languageName == "ruby");
    CHECK(ModelineEngine::parse("#!/bin/sh\n# -*- mode: sh -*-\n").languageName == "sh");
    CHECK(ModelineEngine::parse("'\\\" t\n.\\\" -*- nroff -*-\n").languageName == "nroff");
    CHECK_FALSE(ModelineEngine::parse("x = 1\n# -*- mode: ruby -*-\n").languageName);
    CHECK_FALSE(ModelineEngine::parse("#!/bin/sh\nx\n# -*- mode: ruby -*-\n").languageName);
}

TEST_CASE("an unclosed -*- sets nothing")
{
    CHECK_FALSE(ModelineEngine::parse("# -*- mode: ruby\n# -*-\n").languageName);
}

TEST_CASE("vim's modelines win over the Emacs line")
{
    const ModelineModel modeline = ModelineEngine::parse("# -*- mode: ruby; tab-width: 2 -*-\nx\n# vim: ts=8\n");
    CHECK(modeline.overrides.tabWidth == 8);
    CHECK(modeline.languageName == "ruby");
}

//----------------------------------------------------------------------------------------------------------------------
