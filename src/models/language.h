//----------------------------------------------------------------------------------------------------------------------
// Language
//----------------------------------------------------------------------------------------------------------------------

#pragma once

//----------------------------------------------------------------------------------------------------------------------

// In the order View > Language lists them: Plain Text, then by name. LanguageEngine::listLanguages counts up to the
// last one.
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

// What a piece of highlighted text is. A theme gives each role its colour.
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

//----------------------------------------------------------------------------------------------------------------------
