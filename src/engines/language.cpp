//----------------------------------------------------------------------------------------------------------------------
// Language Engine
//----------------------------------------------------------------------------------------------------------------------

#include <array>
#include <cstddef>
#include <string>
#include <vector>

// Engines
#include "engines/language.h"

//----------------------------------------------------------------------------------------------------------------------

namespace
{
struct NamedLanguage
{
    std::string_view name;
    Language language;
};

constexpr Language LAST_LANGUAGE = Language::YAML;

constexpr std::array WHOLE_NAMES = {
    NamedLanguage{ "CMakeLists.txt", Language::CMAKE }, NamedLanguage{ "GNUmakefile", Language::MAKEFILE },
    NamedLanguage{ "Makefile", Language::MAKEFILE },    NamedLanguage{ "makefile", Language::MAKEFILE },
    NamedLanguage{ "Gemfile", Language::RUBY },         NamedLanguage{ "Rakefile", Language::RUBY },
    NamedLanguage{ ".bashrc", Language::SHELL },        NamedLanguage{ ".bash_profile", Language::SHELL },
    NamedLanguage{ ".bash_logout", Language::SHELL },   NamedLanguage{ ".profile", Language::SHELL },
    NamedLanguage{ ".zshrc", Language::SHELL },         NamedLanguage{ ".zshenv", Language::SHELL },
    NamedLanguage{ ".zprofile", Language::SHELL },      NamedLanguage{ ".kshrc", Language::SHELL },
    NamedLanguage{ ".editorconfig", Language::INI },    NamedLanguage{ ".gitconfig", Language::INI },
};

// In lowercase. Plain text files are listed so a shebang can't make them a script.
constexpr std::array EXTENSIONS = {
    NamedLanguage{ "txt", Language::PLAIN_TEXT },
    NamedLanguage{ "text", Language::PLAIN_TEXT },
    NamedLanguage{ "log", Language::PLAIN_TEXT },
    NamedLanguage{ "bat", Language::BATCH },
    NamedLanguage{ "cmd", Language::BATCH },
    NamedLanguage{ "c", Language::C },
    NamedLanguage{ "cs", Language::CSHARP },
    NamedLanguage{ "cpp", Language::CPP },
    NamedLanguage{ "cc", Language::CPP },
    NamedLanguage{ "cxx", Language::CPP },
    NamedLanguage{ "c++", Language::CPP },
    NamedLanguage{ "h", Language::CPP },
    NamedLanguage{ "hh", Language::CPP },
    NamedLanguage{ "hpp", Language::CPP },
    NamedLanguage{ "hxx", Language::CPP },
    NamedLanguage{ "h++", Language::CPP },
    NamedLanguage{ "inl", Language::CPP },
    NamedLanguage{ "ipp", Language::CPP },
    NamedLanguage{ "tpp", Language::CPP },
    NamedLanguage{ "cmake", Language::CMAKE },
    NamedLanguage{ "css", Language::CSS },
    NamedLanguage{ "diff", Language::DIFF },
    NamedLanguage{ "patch", Language::DIFF },
    NamedLanguage{ "go", Language::GO },
    NamedLanguage{ "html", Language::HTML },
    NamedLanguage{ "htm", Language::HTML },
    NamedLanguage{ "xhtml", Language::HTML },
    NamedLanguage{ "ini", Language::INI },
    NamedLanguage{ "cfg", Language::INI },
    NamedLanguage{ "conf", Language::INI },
    NamedLanguage{ "properties", Language::INI },
    NamedLanguage{ "java", Language::JAVA },
    NamedLanguage{ "js", Language::JAVASCRIPT },
    NamedLanguage{ "mjs", Language::JAVASCRIPT },
    NamedLanguage{ "cjs", Language::JAVASCRIPT },
    NamedLanguage{ "jsx", Language::JAVASCRIPT },
    NamedLanguage{ "json", Language::JSON },
    NamedLanguage{ "jsonc", Language::JSON },
    NamedLanguage{ "lua", Language::LUA },
    NamedLanguage{ "mk", Language::MAKEFILE },
    NamedLanguage{ "mak", Language::MAKEFILE },
    NamedLanguage{ "md", Language::MARKDOWN },
    NamedLanguage{ "markdown", Language::MARKDOWN },
    NamedLanguage{ "pl", Language::PERL },
    NamedLanguage{ "pm", Language::PERL },
    NamedLanguage{ "php", Language::PHP },
    NamedLanguage{ "phtml", Language::PHP },
    NamedLanguage{ "ps1", Language::POWERSHELL },
    NamedLanguage{ "psm1", Language::POWERSHELL },
    NamedLanguage{ "psd1", Language::POWERSHELL },
    NamedLanguage{ "py", Language::PYTHON },
    NamedLanguage{ "pyw", Language::PYTHON },
    NamedLanguage{ "pyi", Language::PYTHON },
    NamedLanguage{ "rb", Language::RUBY },
    NamedLanguage{ "rake", Language::RUBY },
    NamedLanguage{ "gemspec", Language::RUBY },
    NamedLanguage{ "rs", Language::RUST },
    NamedLanguage{ "sh", Language::SHELL },
    NamedLanguage{ "bash", Language::SHELL },
    NamedLanguage{ "zsh", Language::SHELL },
    NamedLanguage{ "ksh", Language::SHELL },
    NamedLanguage{ "sql", Language::SQL },
    NamedLanguage{ "swift", Language::SWIFT },
    NamedLanguage{ "toml", Language::TOML },
    NamedLanguage{ "ts", Language::TYPESCRIPT },
    NamedLanguage{ "tsx", Language::TYPESCRIPT },
    NamedLanguage{ "mts", Language::TYPESCRIPT },
    NamedLanguage{ "cts", Language::TYPESCRIPT },
    NamedLanguage{ "xml", Language::XML },
    NamedLanguage{ "svg", Language::XML },
    NamedLanguage{ "xsd", Language::XML },
    NamedLanguage{ "xsl", Language::XML },
    NamedLanguage{ "xslt", Language::XML },
    NamedLanguage{ "plist", Language::XML },
    NamedLanguage{ "xaml", Language::XML },
    NamedLanguage{ "yaml", Language::YAML },
    NamedLanguage{ "yml", Language::YAML },
};

// Without a version number: python3.12 is looked up as python.
constexpr std::array INTERPRETERS = {
    NamedLanguage{ "python", Language::PYTHON },
    NamedLanguage{ "sh", Language::SHELL },
    NamedLanguage{ "ash", Language::SHELL },
    NamedLanguage{ "bash", Language::SHELL },
    NamedLanguage{ "dash", Language::SHELL },
    NamedLanguage{ "ksh", Language::SHELL },
    NamedLanguage{ "mksh", Language::SHELL },
    NamedLanguage{ "zsh", Language::SHELL },
    NamedLanguage{ "node", Language::JAVASCRIPT },
    NamedLanguage{ "nodejs", Language::JAVASCRIPT },
    NamedLanguage{ "ruby", Language::RUBY },
    NamedLanguage{ "perl", Language::PERL },
    NamedLanguage{ "lua", Language::LUA },
    NamedLanguage{ "luajit", Language::LUA },
    NamedLanguage{ "php", Language::PHP },
    NamedLanguage{ "pwsh", Language::POWERSHELL },
    NamedLanguage{ "powershell", Language::POWERSHELL },
    NamedLanguage{ "make", Language::MAKEFILE },
};

// vim's filetypes and Emacs's mode names without "-mode", in lowercase. Each language's padish key is here too.
constexpr std::array MODELINE_NAMES = {
    NamedLanguage{ "plaintext", Language::PLAIN_TEXT },
    NamedLanguage{ "text", Language::PLAIN_TEXT },
    NamedLanguage{ "fundamental", Language::PLAIN_TEXT },
    NamedLanguage{ "batch", Language::BATCH },
    NamedLanguage{ "dosbatch", Language::BATCH },
    NamedLanguage{ "bat", Language::BATCH },
    NamedLanguage{ "c", Language::C },
    NamedLanguage{ "csharp", Language::CSHARP },
    NamedLanguage{ "cs", Language::CSHARP },
    NamedLanguage{ "cpp", Language::CPP },
    NamedLanguage{ "c++", Language::CPP },
    NamedLanguage{ "cmake", Language::CMAKE },
    NamedLanguage{ "css", Language::CSS },
    NamedLanguage{ "diff", Language::DIFF },
    NamedLanguage{ "go", Language::GO },
    NamedLanguage{ "html", Language::HTML },
    NamedLanguage{ "mhtml", Language::HTML },
    NamedLanguage{ "ini", Language::INI },
    NamedLanguage{ "dosini", Language::INI },
    NamedLanguage{ "conf", Language::INI },
    NamedLanguage{ "conf-unix", Language::INI },
    NamedLanguage{ "conf-windows", Language::INI },
    NamedLanguage{ "java", Language::JAVA },
    NamedLanguage{ "javascript", Language::JAVASCRIPT },
    NamedLanguage{ "js", Language::JAVASCRIPT },
    NamedLanguage{ "js2", Language::JAVASCRIPT },
    NamedLanguage{ "json", Language::JSON },
    NamedLanguage{ "js-json", Language::JSON },
    NamedLanguage{ "lua", Language::LUA },
    NamedLanguage{ "makefile", Language::MAKEFILE },
    NamedLanguage{ "make", Language::MAKEFILE },
    NamedLanguage{ "makefile-gmake", Language::MAKEFILE },
    NamedLanguage{ "makefile-bsdmake", Language::MAKEFILE },
    NamedLanguage{ "markdown", Language::MARKDOWN },
    NamedLanguage{ "gfm", Language::MARKDOWN },
    NamedLanguage{ "perl", Language::PERL },
    NamedLanguage{ "cperl", Language::PERL },
    NamedLanguage{ "php", Language::PHP },
    NamedLanguage{ "powershell", Language::POWERSHELL },
    NamedLanguage{ "ps1", Language::POWERSHELL },
    NamedLanguage{ "python", Language::PYTHON },
    NamedLanguage{ "ruby", Language::RUBY },
    NamedLanguage{ "rust", Language::RUST },
    NamedLanguage{ "shell", Language::SHELL },
    NamedLanguage{ "sh", Language::SHELL },
    NamedLanguage{ "bash", Language::SHELL },
    NamedLanguage{ "zsh", Language::SHELL },
    NamedLanguage{ "shell-script", Language::SHELL },
    NamedLanguage{ "sql", Language::SQL },
    NamedLanguage{ "swift", Language::SWIFT },
    NamedLanguage{ "toml", Language::TOML },
    NamedLanguage{ "conf-toml", Language::TOML },
    NamedLanguage{ "typescript", Language::TYPESCRIPT },
    NamedLanguage{ "xml", Language::XML },
    NamedLanguage{ "nxml", Language::XML },
    NamedLanguage{ "yaml", Language::YAML },
};

// A template, so each name table can stay a constexpr array of its own size, made when padish is compiled with nothing
// to allocate, or fail, before main(). C++17 has no std::span to take an array of any size.
template<std::size_t Size>
std::optional<Language> findName(const std::array<NamedLanguage, Size>& table, std::string_view name)
{
    for(const NamedLanguage& entry : table)
    {
        if(entry.name == name)
        {
            return entry.language;
        }
    }
    return std::nullopt;
}

std::string toLowerASCII(std::string_view text)
{
    std::string lower(text);
    for(char& character : lower)
    {
        if(character >= 'A' && character <= 'Z')
        {
            character = static_cast<char>(character - 'A' + 'a');
        }
    }
    return lower;
}

bool isSpace(char character)
{
    return character == ' ' || character == '\t' || character == '\r' || character == '\n';
}

// Takes the first word off the front of rest. Empty when only spaces are left.
std::string_view takeWord(std::string_view& rest)
{
    std::size_t start = 0;
    while(start < rest.size() && isSpace(rest[start]))
    {
        ++start;
    }
    std::size_t end = start;
    while(end < rest.size() && !isSpace(rest[end]))
    {
        ++end;
    }

    const std::string_view word = rest.substr(start, end - start);
    rest.remove_prefix(end);
    return word;
}

std::string_view stripFolders(std::string_view path)
{
    const std::size_t slash = path.rfind('/');
    return slash == std::string_view::npos ? path : path.substr(slash + 1);
}

std::optional<Language> detectShebang(std::string_view text)
{
    if(text.substr(0, 2) != "#!")
    {
        return std::nullopt;
    }

    std::string_view rest = text.substr(0, text.find('\n')).substr(2);
    std::string_view interpreter = stripFolders(takeWord(rest));
    if(interpreter == "env")
    {
        // env's options, such as -S, and variable assignments come before the command.
        std::string_view word = takeWord(rest);
        while(!word.empty() && (word[0] == '-' || word.find('=') != std::string_view::npos))
        {
            word = takeWord(rest);
        }
        interpreter = stripFolders(word);
    }

    while(!interpreter.empty() &&
          (interpreter.back() == '.' || (interpreter.back() >= '0' && interpreter.back() <= '9')))
    {
        interpreter.remove_suffix(1);
    }
    return findName(INTERPRETERS, interpreter);
}
}

//----------------------------------------------------------------------------------------------------------------------

Language LanguageEngine::detect(std::string_view fileName, std::string_view text)
{
    if(const std::optional<Language> language = findName(WHOLE_NAMES, fileName))
    {
        return *language;
    }

    // A name that starts with its only dot, such as .bashrc, has no extension.
    const std::size_t dot = fileName.rfind('.');
    if(dot != std::string_view::npos && dot != 0)
    {
        if(const std::optional<Language> language = findName(EXTENSIONS, toLowerASCII(fileName.substr(dot + 1))))
        {
            return *language;
        }
    }

    return detectShebang(text).value_or(Language::PLAIN_TEXT);
}

std::vector<Language> LanguageEngine::listLanguages()
{
    std::vector<Language> languages;
    for(int index = 0; index <= static_cast<int>(LAST_LANGUAGE); ++index)
    {
        languages.push_back(static_cast<Language>(index));
    }
    return languages;
}

std::string_view LanguageEngine::toKey(Language language)
{
    switch(language)
    {
        case Language::PLAIN_TEXT:
            return "plainText";
        case Language::BATCH:
            return "batch";
        case Language::C:
            return "c";
        case Language::CSHARP:
            return "csharp";
        case Language::CPP:
            return "cpp";
        case Language::CMAKE:
            return "cmake";
        case Language::CSS:
            return "css";
        case Language::DIFF:
            return "diff";
        case Language::GO:
            return "go";
        case Language::HTML:
            return "html";
        case Language::INI:
            return "ini";
        case Language::JAVA:
            return "java";
        case Language::JAVASCRIPT:
            return "javascript";
        case Language::JSON:
            return "json";
        case Language::LUA:
            return "lua";
        case Language::MAKEFILE:
            return "makefile";
        case Language::MARKDOWN:
            return "markdown";
        case Language::PERL:
            return "perl";
        case Language::PHP:
            return "php";
        case Language::POWERSHELL:
            return "powershell";
        case Language::PYTHON:
            return "python";
        case Language::RUBY:
            return "ruby";
        case Language::RUST:
            return "rust";
        case Language::SHELL:
            return "shell";
        case Language::SQL:
            return "sql";
        case Language::SWIFT:
            return "swift";
        case Language::TOML:
            return "toml";
        case Language::TYPESCRIPT:
            return "typescript";
        case Language::XML:
            return "xml";
        case Language::YAML:
            break;
    }
    return "yaml";
}

std::optional<Language> LanguageEngine::fromKey(std::string_view key)
{
    for(const Language language : listLanguages())
    {
        if(toKey(language) == key)
        {
            return language;
        }
    }
    return std::nullopt;
}

// vim joins filetypes with dots, as in cpp.doxygen, and Emacs 29 names its tree-sitter modes python-ts-mode.
std::optional<Language> LanguageEngine::fromModelineName(std::string_view name)
{
    std::string lower = toLowerASCII(name.substr(0, name.find('.')));
    const std::string_view treeSitterSuffix = "-ts";
    if(lower.size() > treeSitterSuffix.size() &&
       std::string_view(lower).substr(lower.size() - treeSitterSuffix.size()) == treeSitterSuffix)
    {
        lower.resize(lower.size() - treeSitterSuffix.size());
    }
    return findName(MODELINE_NAMES, lower);
}

//----------------------------------------------------------------------------------------------------------------------
