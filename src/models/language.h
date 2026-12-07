//----------------------------------------------------------------------------------------------------------------------
// Language
//----------------------------------------------------------------------------------------------------------------------

#pragma once

#include <array>

// Utils
#include "utils/enum.h"

//----------------------------------------------------------------------------------------------------------------------

// In the order View > Language lists them: Plain Text, then by name. A new language goes in LANGUAGES too.
enum class Language
{
    PLAIN_TEXT,
    BATCH,
    C,
    CSHARP,
    CPP,
    CMAKE,
    CSS,
    DIFF,
    GO,
    HTML,
    INI,
    JAVA,
    JAVASCRIPT,
    JSON,
    LUA,
    MAKEFILE,
    MARKDOWN,
    PERL,
    PHP,
    POWERSHELL,
    PYTHON,
    RUBY,
    RUST,
    SHELL,
    SQL,
    SWIFT,
    TOML,
    TYPESCRIPT,
    XML,
    YAML,
};

inline constexpr std::array LANGUAGES = {
    Language::PLAIN_TEXT, Language::BATCH,    Language::C,          Language::CSHARP, Language::CPP,
    Language::CMAKE,      Language::CSS,      Language::DIFF,       Language::GO,     Language::HTML,
    Language::INI,        Language::JAVA,     Language::JAVASCRIPT, Language::JSON,   Language::LUA,
    Language::MAKEFILE,   Language::MARKDOWN, Language::PERL,       Language::PHP,    Language::POWERSHELL,
    Language::PYTHON,     Language::RUBY,     Language::RUST,       Language::SHELL,  Language::SQL,
    Language::SWIFT,      Language::TOML,     Language::TYPESCRIPT, Language::XML,    Language::YAML,
};
static_assert(EnumUtil::isInEnumOrder(LANGUAGES), "LANGUAGES lists every language in the enum's order.");

// What a piece of highlighted text is. A theme gives each role its colour. A new role goes in ROLES too.
enum class Role
{
    COMMENT,
    STRING,
    NUMBER,
    KEYWORD,
    TYPE,
    PREPROCESSOR,
    OPERATOR,
    TAG,
    ATTRIBUTE,
    HEADING,

    // Markdown's **bold** and *italic* text, always shown bold and italic whatever the theme says.
    STRONG,
    EMPHASIS,

    LINK,
    INSERTED,
    DELETED,

    // Text the lexer can't make sense of, such as a string without its closing quote. Themes call it "error", which
    // Windows' headers define as a macro.
    INVALID,
};

inline constexpr std::array ROLES = {
    Role::COMMENT,  Role::STRING,   Role::NUMBER,    Role::KEYWORD, Role::TYPE,   Role::PREPROCESSOR,
    Role::OPERATOR, Role::TAG,      Role::ATTRIBUTE, Role::HEADING, Role::STRONG, Role::EMPHASIS,
    Role::LINK,     Role::INSERTED, Role::DELETED,   Role::INVALID,
};
static_assert(EnumUtil::isInEnumOrder(ROLES), "ROLES lists every role in the enum's order.");

//----------------------------------------------------------------------------------------------------------------------
