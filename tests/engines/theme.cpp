//----------------------------------------------------------------------------------------------------------------------
// Theme Engine Tests
//----------------------------------------------------------------------------------------------------------------------

#include <cstddef>
#include <doctest/doctest.h>
#include <optional>

// Engines
#include "engines/theme.h"

//----------------------------------------------------------------------------------------------------------------------

namespace
{
bool isColour(const std::optional<RGBColour>& colour, int red, int green, int blue)
{
    return colour.has_value() && colour->red == red && colour->green == green && colour->blue == blue;
}
}

//----------------------------------------------------------------------------------------------------------------------

TEST_CASE("parse reads the editor colours and each role's style")
{
    const ThemeModel theme = ThemeEngine::parse("Paper", R"([editor]
background = #fdf6e3
text = #657B83
caret = #000000
selection = #eee8d5
lineNumberBackground = #EEE8D5
lineNumberText = #93a1a1

[roles]
comment = #93a1a1 italic
keyword = #859900   bold
heading = #268bd2 bold italic
string = #2aa198
error = #dc322f
)");

    CHECK(theme.name == "Paper");
    CHECK(isColour(theme.background, 0xfd, 0xf6, 0xe3));
    CHECK(isColour(theme.text, 0x65, 0x7b, 0x83));
    CHECK(isColour(theme.caret, 0, 0, 0));
    CHECK(isColour(theme.selection, 0xee, 0xe8, 0xd5));
    CHECK(isColour(theme.lineNumberBackground, 0xee, 0xe8, 0xd5));
    CHECK(isColour(theme.lineNumberText, 0x93, 0xa1, 0xa1));

    REQUIRE(theme.roles.size() == 5);
    const RoleStyle& comment = theme.roles.at(Role::COMMENT);
    CHECK(isColour(comment.colour, 0x93, 0xa1, 0xa1));
    CHECK_FALSE(comment.bold);
    CHECK(comment.italic);

    const RoleStyle& keyword = theme.roles.at(Role::KEYWORD);
    CHECK(keyword.bold);
    CHECK_FALSE(keyword.italic);

    const RoleStyle& heading = theme.roles.at(Role::HEADING);
    CHECK(heading.bold);
    CHECK(heading.italic);

    const RoleStyle& string = theme.roles.at(Role::STRING);
    CHECK(isColour(string.colour, 0x2a, 0xa1, 0x98));
    CHECK_FALSE(string.bold);
    CHECK_FALSE(string.italic);

    CHECK(isColour(theme.roles.at(Role::INVALID).colour, 0xdc, 0x32, 0x2f));
}

TEST_CASE("parse knows every role by its key")
{
    const ThemeModel theme = ThemeEngine::parse("All", R"([roles]
comment = #000001
string = #000002
number = #000003
keyword = #000004
type = #000005
preprocessor = #000006
operator = #000007
tag = #000008
attribute = #000009
heading = #00000a
link = #00000b
inserted = #00000c
deleted = #00000d
error = #00000e
)");

    REQUIRE(theme.roles.size() == static_cast<std::size_t>(Role::INVALID) + 1);
    for(const auto& [role, style] : theme.roles)
    {
        CHECK(isColour(style.colour, 0, 0, static_cast<int>(role) + 1));
    }
}

TEST_CASE("parse takes a role style without a colour")
{
    const ThemeModel theme = ThemeEngine::parse("Bold", "[roles]\nkeyword = bold\n");

    REQUIRE(theme.roles.count(Role::KEYWORD) == 1);
    CHECK_FALSE(theme.roles.at(Role::KEYWORD).colour.has_value());
    CHECK(theme.roles.at(Role::KEYWORD).bold);
}

TEST_CASE("parse leaves out unknown keys and values it can't read, and keeps the rest")
{
    const ThemeModel theme = ThemeEngine::parse("Broken", R"([editor]
background = #12345
text = #gggggg
caret = red
selection = #123456 bold
lineNumberText = #1234567
lineNumberBackground = #abcdef
gutter = #ffffff

[roles]
comment = #123456 underline
string = italic #123456
number =
regex = #123456
keyword = #654321

[colours]
comment = #ffffff
)");

    CHECK_FALSE(theme.background.has_value());
    CHECK_FALSE(theme.text.has_value());
    CHECK_FALSE(theme.caret.has_value());
    CHECK_FALSE(theme.selection.has_value());
    CHECK_FALSE(theme.lineNumberText.has_value());
    CHECK(isColour(theme.lineNumberBackground, 0xab, 0xcd, 0xef));

    REQUIRE(theme.roles.size() == 1);
    CHECK(isColour(theme.roles.at(Role::KEYWORD).colour, 0x65, 0x43, 0x21));
}

TEST_CASE("parse gives an empty theme for text that isn't a theme")
{
    for(const char* text : { "", "just some words", "[editor\nbackground #ffffff\n", "= #ffffff\n" })
    {
        INFO(text);
        const ThemeModel theme = ThemeEngine::parse("Empty", text);
        CHECK(theme.name == "Empty");
        CHECK_FALSE(theme.background.has_value());
        CHECK_FALSE(theme.text.has_value());
        CHECK(theme.roles.empty());
    }
}

//----------------------------------------------------------------------------------------------------------------------
