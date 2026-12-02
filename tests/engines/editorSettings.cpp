//----------------------------------------------------------------------------------------------------------------------
// Editor Settings Engine Tests
//----------------------------------------------------------------------------------------------------------------------

#include <doctest/doctest.h>

// Engines
#include "engines/editorSettings.h"

//----------------------------------------------------------------------------------------------------------------------

TEST_CASE("resolve uses the defaults where no level sets a value")
{
    SettingsModel defaults;
    defaults.useWordWrap = true;
    defaults.showLineNumbers = false;
    defaults.tabWidth = 3;
    defaults.indentUsingSpaces = true;

    const EditorSettingsModel resolved = EditorSettingsEngine::resolve(defaults, {}, {});
    CHECK(resolved.useWordWrap);
    CHECK_FALSE(resolved.showLineNumbers);
    CHECK(resolved.tabWidth == 3);
    CHECK(resolved.indentUsingSpaces);
}

TEST_CASE("resolve takes a language's overrides over the defaults")
{
    SettingsModel defaults;
    defaults.useWordWrap = true;
    defaults.tabWidth = 4;

    EditorOverridesModel language;
    language.useWordWrap = false;
    language.tabWidth = 2;
    language.indentUsingSpaces = true;

    const EditorSettingsModel resolved = EditorSettingsEngine::resolve(defaults, language, {});
    CHECK_FALSE(resolved.useWordWrap);
    CHECK_FALSE(resolved.showLineNumbers);
    CHECK(resolved.tabWidth == 2);
    CHECK(resolved.indentUsingSpaces);
}

TEST_CASE("resolve takes a tab's overrides over the language's and the defaults")
{
    SettingsModel defaults;
    defaults.useWordWrap = true;
    defaults.showLineNumbers = false;
    defaults.tabWidth = 4;

    EditorOverridesModel language;
    language.showLineNumbers = true;
    language.tabWidth = 2;
    language.indentUsingSpaces = true;

    EditorOverridesModel tab;
    tab.useWordWrap = false;
    tab.tabWidth = 8;

    const EditorSettingsModel resolved = EditorSettingsEngine::resolve(defaults, language, tab);
    CHECK_FALSE(resolved.useWordWrap);
    CHECK(resolved.showLineNumbers);
    CHECK(resolved.tabWidth == 8);
    CHECK(resolved.indentUsingSpaces);
}

//----------------------------------------------------------------------------------------------------------------------
