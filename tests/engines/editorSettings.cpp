//----------------------------------------------------------------------------------------------------------------------
// Editor Settings Engine Tests
//----------------------------------------------------------------------------------------------------------------------

#include <doctest/doctest.h>

// Engines
#include "engines/editorSettings.h"

//----------------------------------------------------------------------------------------------------------------------

TEST_CASE("resolve uses the defaults where no level sets a value")
{
    EditorSettingsModel defaults;
    defaults.useWordWrap = true;
    defaults.showLineNumbers = false;
    defaults.tabWidth = 3;
    defaults.useSpacesForIndent = true;

    const EditorSettingsModel resolved = EditorSettingsEngine::resolve(defaults, {}, {}, {});
    CHECK(resolved.useWordWrap);
    CHECK_FALSE(resolved.showLineNumbers);
    CHECK(resolved.tabWidth == 3);
    CHECK(resolved.useSpacesForIndent);
    CHECK(getIndentWidth(resolved) == 3);
}

TEST_CASE("resolve takes a language's overrides over the defaults")
{
    EditorSettingsModel defaults;
    defaults.useWordWrap = true;
    defaults.tabWidth = 4;

    EditorOverridesModel language;
    language.useWordWrap = false;
    language.tabWidth = 2;
    language.useSpacesForIndent = true;

    const EditorSettingsModel resolved = EditorSettingsEngine::resolve(defaults, language, {}, {});
    CHECK_FALSE(resolved.useWordWrap);
    CHECK_FALSE(resolved.showLineNumbers);
    CHECK(resolved.tabWidth == 2);
    CHECK(resolved.useSpacesForIndent);
}

TEST_CASE("resolve takes a tab's overrides over the language's and the defaults")
{
    EditorSettingsModel defaults;
    defaults.useWordWrap = true;
    defaults.showLineNumbers = false;
    defaults.tabWidth = 4;

    EditorOverridesModel language;
    language.showLineNumbers = true;
    language.tabWidth = 2;
    language.useSpacesForIndent = true;

    EditorOverridesModel tab;
    tab.useWordWrap = false;
    tab.tabWidth = 8;

    const EditorSettingsModel resolved = EditorSettingsEngine::resolve(defaults, language, {}, tab);
    CHECK_FALSE(resolved.useWordWrap);
    CHECK(resolved.showLineNumbers);
    CHECK(resolved.tabWidth == 8);
    CHECK(resolved.useSpacesForIndent);
}

TEST_CASE("resolve takes a modeline over the language's overrides, and a tab's over the modeline")
{
    EditorSettingsModel defaults;
    defaults.tabWidth = 4;

    EditorOverridesModel language;
    language.tabWidth = 2;
    language.useWordWrap = true;

    ModelineModel modeline;
    modeline.overrides.tabWidth = 8;
    modeline.overrides.useSpacesForIndent = true;

    EditorOverridesModel tab;
    tab.useSpacesForIndent = false;

    const EditorSettingsModel resolved = EditorSettingsEngine::resolve(defaults, language, modeline, tab);
    CHECK(resolved.tabWidth == 8);
    CHECK(resolved.useWordWrap);
    CHECK_FALSE(resolved.useSpacesForIndent);
}

TEST_CASE("resolve takes the tab's font, else the language's, else the default font")
{
    EditorSettingsModel defaults;
    defaults.font = FontModel{ "Hack", 12 };

    EditorOverridesModel language;
    language.font = FontModel{ "Georgia", 14 };
    EditorOverridesModel tab;
    tab.font = FontModel{ "Menlo", 10 };

    CHECK(EditorSettingsEngine::resolve(defaults, {}, {}, {}).font == FontModel{ "Hack", 12 });
    CHECK(EditorSettingsEngine::resolve(defaults, language, {}, {}).font == FontModel{ "Georgia", 14 });
    CHECK(EditorSettingsEngine::resolve(defaults, language, {}, tab).font == FontModel{ "Menlo", 10 });
    CHECK(EditorSettingsEngine::resolve(defaults, {}, {}, tab).font == FontModel{ "Menlo", 10 });
}

TEST_CASE("the indent width is the modeline's, or else the tab width the levels give")
{
    EditorSettingsModel defaults;
    defaults.tabWidth = 4;

    ModelineModel modeline;
    modeline.overrides.tabWidth = 8;
    modeline.indentWidth = 2;

    EditorOverridesModel tab;
    tab.tabWidth = 3;

    EditorSettingsModel resolved = EditorSettingsEngine::resolve(defaults, {}, modeline, tab);
    CHECK(resolved.tabWidth == 3);
    CHECK(getIndentWidth(resolved) == 2);

    modeline.indentWidth.reset();
    resolved = EditorSettingsEngine::resolve(defaults, {}, modeline, tab);
    CHECK(getIndentWidth(resolved) == 3);
}

//----------------------------------------------------------------------------------------------------------------------
