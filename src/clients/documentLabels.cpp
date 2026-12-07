//----------------------------------------------------------------------------------------------------------------------
// Document Labels
//----------------------------------------------------------------------------------------------------------------------

#include <wx/filename.h>

// Clients
#include "clients/documentLabels.h"

//----------------------------------------------------------------------------------------------------------------------

wxString DocumentLabels::formatFileName(const wxString& path)
{
    if(path.empty())
    {
        return "Untitled";
    }
    return wxFileName(path).GetFullName();
}

wxString DocumentLabels::formatEncoding(Encoding encoding)
{
    switch(encoding)
    {
        case Encoding::UTF8:
            return "UTF-8";
        case Encoding::UTF8_BOM:
            return "UTF-8 with BOM";
        case Encoding::UTF16LE_BOM:
            return "UTF-16 LE";
        case Encoding::UTF16BE_BOM:
            return "UTF-16 BE";
        case Encoding::WINDOWS_1252:
            return "Windows-1252";
    }
    return "UTF-8";
}

// A text with no line break yet shows the LF its new lines get.
wxString DocumentLabels::formatLineEnding(LineEnding lineEnding)
{
    switch(lineEnding)
    {
        case LineEnding::LF:
        case LineEnding::NONE:
            return "LF";
        case LineEnding::CRLF:
            return "CRLF";
        case LineEnding::CR:
            return "CR";
        case LineEnding::MIXED:
            return "Mixed";
    }
    return "LF";
}

wxString DocumentLabels::formatLanguage(Language language)
{
    switch(language)
    {
        case Language::PLAIN_TEXT:
            return "Plain Text";
        case Language::BATCH:
            return "Batch";
        case Language::C:
            return "C";
        case Language::CSHARP:
            return "C#";
        case Language::CPP:
            return "C++";
        case Language::CMAKE:
            return "CMake";
        case Language::CSS:
            return "CSS";
        case Language::DIFF:
            return "Diff";
        case Language::GO:
            return "Go";
        case Language::HTML:
            return "HTML";
        case Language::INI:
            return "INI";
        case Language::JAVA:
            return "Java";
        case Language::JAVASCRIPT:
            return "JavaScript";
        case Language::JSON:
            return "JSON";
        case Language::LUA:
            return "Lua";
        case Language::MAKEFILE:
            return "Makefile";
        case Language::MARKDOWN:
            return "Markdown";
        case Language::PERL:
            return "Perl";
        case Language::PHP:
            return "PHP";
        case Language::POWERSHELL:
            return "PowerShell";
        case Language::PYTHON:
            return "Python";
        case Language::RUBY:
            return "Ruby";
        case Language::RUST:
            return "Rust";
        case Language::SHELL:
            return "Shell";
        case Language::SQL:
            return "SQL";
        case Language::SWIFT:
            return "Swift";
        case Language::TOML:
            return "TOML";
        case Language::TYPESCRIPT:
            return "TypeScript";
        case Language::XML:
            return "XML";
        case Language::YAML:
            return "YAML";
    }
    return "Plain Text";
}

//----------------------------------------------------------------------------------------------------------------------
