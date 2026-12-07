//----------------------------------------------------------------------------------------------------------------------
// Modeline Engine Tests
//
// The rules come from vim's ":help modeline" and from set-auto-mode and hack-local-variables-prop-line in Emacs's
// lisp/files.el.
//----------------------------------------------------------------------------------------------------------------------

#include <cstddef>
#include <doctest/doctest.h>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

// Engines
#include "engines/language.h"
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

struct EditorLine
{
    std::string text;
    std::string lineBreak;
};

// The lines as Scintilla splits them: a final line break is followed by an empty last line.
std::vector<EditorLine> splitLines(std::string_view text)
{
    std::vector<EditorLine> lines(1);
    for(std::size_t index = 0; index < text.size(); ++index)
    {
        const char character = text[index];
        if(character == '\r' && index + 1 < text.size() && text[index + 1] == '\n')
        {
            lines.back().lineBreak = "\r\n";
            ++index;
            lines.emplace_back();
        }
        else if(character == '\r' || character == '\n')
        {
            lines.back().lineBreak = std::string(1, character);
            lines.emplace_back();
        }
        else
        {
            lines.back().text += character;
        }
    }
    return lines;
}

// Builds the text's excerpt and records which lines it read.
std::string buildExcerpt(std::string_view text, std::set<std::size_t>* readLines = nullptr)
{
    const std::vector<EditorLine> lines = splitLines(text);
    return ModelineEngine::buildExcerpt(lines.size(),
                                        [&](std::size_t line, std::size_t maxLength)
                                        {
                                            if(readLines != nullptr)
                                            {
                                                readLines->insert(line);
                                            }
                                            const EditorLine& read = lines.at(line);
                                            return read.text.substr(0, maxLength) + read.lineBreak;
                                        });
}

void checkSameModeline(const ModelineModel& found, const ModelineModel& expected)
{
    CHECK(found.overrides.tabWidth == expected.overrides.tabWidth);
    CHECK(found.overrides.useSpacesForIndent == expected.overrides.useSpacesForIndent);
    CHECK(found.overrides.useWordWrap == expected.overrides.useWordWrap);
    CHECK(found.indentWidth == expected.indentWidth);
    CHECK(found.languageName == expected.languageName);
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
    CHECK(modeline.overrides.useSpacesForIndent == true);
    CHECK(modeline.overrides.useWordWrap == false);
    CHECK_FALSE(modeline.overrides.showLineNumbers);
    CHECK_FALSE(modeline.languageName);
}

TEST_CASE("vim's long option names and colons between options work too")
{
    const ModelineModel modeline = ModelineEngine::parse("# vi:noexpandtab:tabstop=8:shiftwidth=4 wrap\n");
    CHECK(modeline.overrides.tabWidth == 8);
    CHECK(modeline.indentWidth == 4);
    CHECK(modeline.overrides.useSpacesForIndent == false);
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
        CHECK_FALSE(modeline.overrides.useSpacesForIndent);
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
    CHECK(modeline.overrides.useSpacesForIndent == true);
    CHECK_FALSE(modeline.indentWidth);
}

TEST_CASE("indent-tabs-mode other than nil indents with tabs")
{
    CHECK(ModelineEngine::parse("/* -*- indent-tabs-mode: t -*- */\n").overrides.useSpacesForIndent == false);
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
// Excerpts
//----------------------------------------------------------------------------------------------------------------------

TEST_CASE("an excerpt reads as the whole text does")
{
    const std::vector<std::string> texts = {
        "",
        "\n",
        "int x;",
        "# vim: ts=2 sw=2\n" + buildLines(10) + "# vim: ts=4\n",
        buildLines(5) + "# vim: ts=3\n" + buildLines(6),
        buildLines(6) + "# vim: ts=3\n" + buildLines(4),
        buildLines(5) + "# vim: ts=3\n" + buildLines(4),
        buildLines(5) + "# vim: ts=3\n" + buildLines(5) + "x",
        "x\r\nx\r\n# vim: ts=4",
        "x\r# vim: ts=4\rx\r",
        "#!/usr/bin/env python3\n" + buildLines(30),
        "\n\n\n\n\n\n\n  # -*- ruby -*-\n" + buildLines(30),
        "\n\n\n\n\n\n#!/bin/sh\n# -*- mode: ruby; tab-width: 3 -*-\n" + buildLines(30),
        "\n\n\n\n#!/bin/sh\n# -*- mode: ruby -*-\n" + buildLines(30),
        "\n\n\n\n\n\n\nx = 1\n# -*- mode: ruby -*-\n" + buildLines(30),
        "#!/bin/sh\n# -*- mode: perl -*-\n" + buildLines(30) + "# vim: ft=ruby ts=8\n",
        "\n\n\n\n\n\n\n\n\n\n\n\n",
    };
    for(const std::string& text : texts)
    {
        INFO(text);
        const std::string excerpt = buildExcerpt(text);
        checkSameModeline(ModelineEngine::parse(excerpt), ModelineEngine::parse(text));
        CHECK(LanguageEngine::detect("", excerpt) == LanguageEngine::detect("", text));
    }
}

TEST_CASE("an excerpt reads only the first and last lines")
{
    std::set<std::size_t> readLines;
    const std::string text = buildLines(10000) + "# vim: ts=3\n";
    const std::string excerpt = buildExcerpt(text, &readLines);
    CHECK(ModelineEngine::parse(excerpt).overrides.tabWidth == 3);
    CHECK(readLines == std::set<std::size_t>{ 0, 1, 2, 3, 4, 9996, 9997, 9998, 9999, 10000, 10001 });
}

TEST_CASE("parse and an excerpt both stop reading a line at EXCERPT_LINE_LENGTH bytes")
{
    const std::string longLine(EXCERPT_LINE_LENGTH, ' ');
    const std::string text = "# " + longLine + "vim: ts=3\n" + buildLines(20);
    CHECK_FALSE(ModelineEngine::parse(text).overrides.tabWidth);
    const std::string excerpt = buildExcerpt(text);
    CHECK(excerpt.find('\n') == EXCERPT_LINE_LENGTH);
    CHECK_FALSE(ModelineEngine::parse(excerpt).overrides.tabWidth);

    // A modeline that ends at the limit counts, in the first lines and the last.
    const std::string edge = std::string(EXCERPT_LINE_LENGTH - 10, ' ') + " vim: ts=3";
    for(const std::string& atEdge : { edge + "\n" + buildLines(20), buildLines(20) + edge + "\n" })
    {
        CHECK(ModelineEngine::parse(atEdge).overrides.tabWidth == 3);
        CHECK(ModelineEngine::parse(buildExcerpt(atEdge)).overrides.tabWidth == 3);
    }

    // One byte further, in the last lines too, and neither reads it.
    const std::string past = buildLines(20) + " " + edge + "\n";
    CHECK_FALSE(ModelineEngine::parse(past).overrides.tabWidth);
    CHECK_FALSE(ModelineEngine::parse(buildExcerpt(past)).overrides.tabWidth);
}

TEST_CASE("an Emacs line past the first EXCERPT_LINE_LENGTH bytes of its line isn't read")
{
    const std::string text = std::string(EXCERPT_LINE_LENGTH, ' ') + "-*- ruby -*-\n" + buildLines(20);
    CHECK_FALSE(ModelineEngine::parse(text).languageName);
    CHECK_FALSE(ModelineEngine::parse(buildExcerpt(text)).languageName);
}

TEST_CASE("parse and an excerpt both leave out an Emacs line after more than 1,000 blank lines")
{
    std::set<std::size_t> readLines;
    const std::string text = std::string(1500, '\n') + "# -*- ruby -*-\n" + buildLines(20);
    CHECK_FALSE(ModelineEngine::parse(text).languageName);
    const std::string excerpt = buildExcerpt(text, &readLines);
    CHECK_FALSE(ModelineEngine::parse(excerpt).languageName);
    CHECK(readLines.size() < 1010);

    // At 1,000 it's still found.
    const std::string closer = std::string(1000, '\n') + "# -*- ruby -*-\n" + buildLines(20);
    CHECK(ModelineEngine::parse(closer).languageName == "ruby");
    CHECK(ModelineEngine::parse(buildExcerpt(closer)).languageName == "ruby");
}

//----------------------------------------------------------------------------------------------------------------------
