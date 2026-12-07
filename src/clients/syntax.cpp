//----------------------------------------------------------------------------------------------------------------------
// Syntax Styler
//----------------------------------------------------------------------------------------------------------------------

#include <cstddef>
#include <initializer_list>
#include <utility>
#include <vector>
#include <wx/settings.h>
#include <wx/textctrl.h>

// Clients
#include "clients/syntax.h"

// Utils
#include "utils/colour.h"

//----------------------------------------------------------------------------------------------------------------------

namespace
{
struct StyleRole
{
    int style;
    Role role;
};

struct KeywordSet
{
    // Which of the lexer's word lists, as its WordListDesc array in Lexilla orders them.
    int index;

    // Joined with spaces.
    std::initializer_list<const char*> words;
};

struct LexerProperty
{
    const char* name;
    const char* value;
};

struct Lexer
{
    // Lexilla's name for it. The null lexer gives every character the default style.
    const char* name = "null";

    std::vector<KeywordSet> keywords;
    std::vector<LexerProperty> properties;

    // One of the style tables below. Styles not listed are plain text.
    std::initializer_list<StyleRole> styles;
};

//----------------------------------------------------------------------------------------------------------------------
// Keywords
//----------------------------------------------------------------------------------------------------------------------

// Each keyword and style table is a std::initializer_list: a constant array of its own size, which a Lexer points at
// without copying it. C++17 has no std::span to do the same for a std::array of any size.
constexpr std::initializer_list<const char*> C_KEYWORDS = {
    "auto break case char const continue default do double else enum extern float for goto if inline int long",
    "register restrict return short signed sizeof static struct switch typedef union unsigned void volatile while",
    "_Alignas _Alignof _Atomic _Bool _Complex _Generic _Imaginary _Noreturn _Static_assert _Thread_local",
    "alignas alignof bool constexpr false nullptr static_assert thread_local true typeof typeof_unqual",
};

constexpr std::initializer_list<const char*> C_TYPES = {
    "size_t ssize_t ptrdiff_t intptr_t uintptr_t intmax_t uintmax_t int8_t int16_t int32_t int64_t uint8_t uint16_t",
    "uint32_t uint64_t wchar_t char16_t char32_t FILE va_list NULL",
};

constexpr std::initializer_list<const char*> CPP_KEYWORDS = {
    "alignas alignof and and_eq asm auto bitand bitor bool break case catch char char8_t char16_t char32_t class",
    "co_await co_return co_yield compl concept const const_cast consteval constexpr constinit continue decltype",
    "default delete do double dynamic_cast else enum explicit export extern false final float for friend goto if",
    "import inline int long module mutable namespace new noexcept not not_eq nullptr operator or or_eq override",
    "private protected public register reinterpret_cast requires return short signed sizeof static static_assert",
    "static_cast struct switch template this thread_local throw true try typedef typeid typename union unsigned",
    "using virtual void volatile wchar_t while xor xor_eq",
};

constexpr std::initializer_list<const char*> CPP_TYPES = {
    "std size_t ptrdiff_t nullptr_t intptr_t uintptr_t int8_t int16_t int32_t int64_t uint8_t uint16_t uint32_t",
    "uint64_t string string_view wstring vector array map unordered_map set unordered_set pair tuple optional",
    "variant any function unique_ptr shared_ptr weak_ptr",
};

constexpr std::initializer_list<const char*> CSHARP_KEYWORDS = {
    "abstract as base bool break byte case catch char checked class const continue decimal default delegate do",
    "double else enum event explicit extern false finally fixed float for foreach goto if implicit in int",
    "interface internal is lock long namespace new null object operator out override params private protected",
    "public readonly ref return sbyte sealed short sizeof stackalloc static string struct switch this throw true",
    "try typeof uint ulong unchecked unsafe ushort using virtual void volatile while add and alias async await",
    "by descending dynamic equals file from get global group init into join let managed nameof nint not notnull",
    "nuint on or orderby partial record remove required scoped select set unmanaged value var when where with",
    "yield",
};

constexpr std::initializer_list<const char*> CSHARP_TYPES = {
    "Object String Int32 Int64 Boolean Double Decimal DateTime TimeSpan Guid List Dictionary HashSet IEnumerable",
    "Task Action Func Exception Console Math",
};

constexpr std::initializer_list<const char*> JAVA_KEYWORDS = {
    "abstract assert boolean break byte case catch char class const continue default do double else enum extends",
    "final finally float for goto if implements import instanceof int interface long native new non-sealed",
    "package permits private protected public record return sealed short static strictfp super switch",
    "synchronized this throw throws transient try var void volatile while yield true false null",
};

constexpr std::initializer_list<const char*> JAVA_TYPES = {
    "Object String Integer Long Short Byte Character Boolean Double Float Number Math System Thread Exception",
    "RuntimeException List ArrayList Map HashMap Set HashSet Optional",
};

constexpr std::initializer_list<const char*> JAVASCRIPT_KEYWORDS = {
    "async await break case catch class const continue debugger default delete do else export extends false",
    "finally for function get if import in instanceof let new null of return set static super switch this throw",
    "true try typeof undefined var void while with yield",
};

constexpr std::initializer_list<const char*> JAVASCRIPT_TYPES = {
    "Array ArrayBuffer BigInt Boolean Date Error Function JSON Map Math Number Object Promise Proxy Reflect",
    "RegExp Set String Symbol WeakMap WeakSet console document globalThis window",
};

constexpr std::initializer_list<const char*> TYPESCRIPT_KEYWORDS = {
    "abstract any as asserts async await bigint boolean break case catch class const constructor continue",
    "debugger declare default delete do else enum export extends false finally for from function get if",
    "implements import in infer instanceof interface is keyof let module namespace never new null number object",
    "of override private protected public readonly return satisfies set static string super switch symbol this",
    "throw true try type typeof undefined unique unknown var void while with yield",
};

constexpr std::initializer_list<const char*> GO_KEYWORDS = {
    "break case chan const continue default defer else fallthrough for func go goto if import interface map",
    "package range return select struct switch type var true false nil iota",
};

constexpr std::initializer_list<const char*> GO_TYPES = {
    "any bool byte comparable complex64 complex128 error float32 float64 int int8 int16 int32 int64 rune string",
    "uint uint8 uint16 uint32 uint64 uintptr append cap clear close complex copy delete imag len make max min new",
    "panic print println real recover",
};

constexpr std::initializer_list<const char*> SWIFT_KEYWORDS = {
    "actor any as associatedtype async await break case catch class continue convenience default defer deinit",
    "didSet do dynamic else enum extension fallthrough false fileprivate final for func get guard if import in",
    "indirect init inout internal is lazy let mutating nil nonisolated nonmutating open operator optional",
    "override precedencegroup private protocol public repeat required rethrows return self Self set some static",
    "struct subscript super switch throw throws true try typealias unowned var weak where while willSet",
};

constexpr std::initializer_list<const char*> SWIFT_TYPES = {
    "Any AnyObject Array Bool Character Dictionary Double Error Float Int Int8 Int16 Int32 Int64 Never Optional",
    "Result Set String Substring UInt UInt8 UInt16 UInt32 UInt64 Void",
};

constexpr std::initializer_list<const char*> PYTHON_KEYWORDS = {
    "False None True and as assert async await break class continue def del elif else except finally for from",
    "global if import in is lambda nonlocal not or pass raise return try while with yield",
};

constexpr std::initializer_list<const char*> PYTHON_BUILTINS = {
    "abs all any bin bool bytearray bytes callable chr classmethod dict dir divmod enumerate eval exec filter",
    "float format frozenset getattr globals hasattr hash hex id input int isinstance issubclass iter len list",
    "locals map max min next object oct open ord pow print property range repr reversed round set setattr slice",
    "sorted staticmethod str sum super tuple type vars zip self cls",
};

constexpr std::initializer_list<const char*> RUBY_KEYWORDS = {
    "BEGIN END __ENCODING__ __END__ __FILE__ __LINE__ alias and begin break case class def defined? do else",
    "elsif end ensure false for if in module next nil not or redo rescue retry return self super then true undef",
    "unless until when while yield",
};

constexpr std::initializer_list<const char*> PERL_KEYWORDS = {
    "BEGIN END __DATA__ __END__ __FILE__ __LINE__ __PACKAGE__ and chomp chop cmp continue defined delete die do",
    "each else elsif eq eval exists exit for foreach ge grep gt if join keys last le local lt map my ne next no",
    "not or our package pop print printf push qw redo ref require return say scalar shift sort splice split",
    "sprintf sub undef unless unshift until use values wantarray warn while xor",
};

constexpr std::initializer_list<const char*> LUA_KEYWORDS = {
    "and break do else elseif end false for function goto if in local nil not or repeat return then true until",
    "while",
};

constexpr std::initializer_list<const char*> LUA_BUILTINS = {
    "assert collectgarbage dofile error getmetatable ipairs load loadfile next pairs pcall print rawequal rawget",
    "rawlen rawset require select setmetatable tonumber tostring type xpcall coroutine debug io math os package",
    "string table utf8",
};

constexpr std::initializer_list<const char*> PHP_KEYWORDS = {
    "abstract and array as break callable case catch class clone const continue declare default do echo else",
    "elseif empty enddeclare endfor endforeach endif endswitch endwhile enum extends false final finally fn for",
    "foreach function global goto if implements include include_once instanceof insteadof interface isset list",
    "match namespace new null or parent print private protected public readonly require require_once return",
    "self static switch throw trait true try unset use var while xor yield",
};

constexpr std::initializer_list<const char*> SHELL_KEYWORDS = {
    "alias break case cd continue declare do done echo elif else esac eval exec exit export false fi for",
    "function getopts if in local printf read readonly return select set shift source test then time trap true",
    "typeset unset until wait while",
};

constexpr std::initializer_list<const char*> BATCH_KEYWORDS = {
    "assoc break call cd chcp chdir cls color copy date defined del dir do echo else endlocal equ erase",
    "errorlevel exist exit for ftype geq goto gtr if in leq lss md mkdir mklink move neq not path pause popd",
    "prompt pushd rd rem ren rename rmdir set setlocal shift start time title type ver verify vol",
};

constexpr std::initializer_list<const char*> POWERSHELL_KEYWORDS = {
    "begin break catch class continue data define do dynamicparam else elseif end enum exit filter finally for",
    "foreach from function hidden if in param process return static switch throw trap try until using var",
    "while",
};

constexpr std::initializer_list<const char*> SQL_KEYWORDS = {
    "add all alter and as asc begin between by cascade case check column commit constraint create cross",
    "declare default delete desc distinct drop else end except exists foreign from full function group having",
    "if in index inner insert intersect into is join key left like limit not null offset on or order outer",
    "primary procedure references replace returning returns right rollback select set table then transaction",
    "trigger union unique update using values view when where with",
};

constexpr std::initializer_list<const char*> SQL_TYPES = {
    "bigint binary bit blob bool boolean char date datetime decimal double float int integer json jsonb",
    "numeric real serial smallint text time timestamp tinyint uuid varbinary varchar",
};

constexpr std::initializer_list<const char*> RUST_KEYWORDS = {
    "as async await break const continue crate dyn else enum extern false fn for if impl in let loop match mod",
    "move mut pub ref return self Self static struct super trait true type union unsafe use where while",
};

constexpr std::initializer_list<const char*> RUST_TYPES = {
    "bool char str u8 u16 u32 u64 u128 usize i8 i16 i32 i64 i128 isize f32 f64 String Vec Option Result Box",
    "Some None Ok Err",
};

constexpr std::initializer_list<const char*> CMAKE_COMMANDS = {
    "add_compile_definitions add_compile_options add_custom_command add_custom_target add_definitions",
    "add_dependencies add_executable add_library add_link_options add_subdirectory add_test block break",
    "cmake_language cmake_minimum_required cmake_parse_arguments cmake_path cmake_policy configure_file continue",
    "else elseif enable_language enable_testing endblock endforeach endfunction endif endmacro endwhile",
    "execute_process fetchcontent_declare fetchcontent_makeavailable file find_file find_library find_package",
    "find_path find_program foreach function get_filename_component get_property get_target_property if",
    "include include_directories install list macro math message option project return set set_property",
    "set_source_files_properties set_target_properties source_group string target_compile_definitions",
    "target_compile_features target_compile_options target_include_directories target_link_libraries",
    "target_link_options target_sources unset while",
};

constexpr std::initializer_list<const char*> CMAKE_PARAMETERS = {
    "AND APPEND BOOL CACHE COMMAND COMPONENTS CONFIGURE_DEPENDS DEFINED DEPENDS DESTINATION DIRECTORY EQUAL",
    "EXISTS FALSE FATAL_ERROR GLOB GLOB_RECURSE IN INTERFACE ITEMS LISTS MATCHES NAME NOT OFF ON OR OUTPUT",
    "PARENT_SCOPE PATH PRIVATE PROPERTIES PUBLIC REGEX REPLACE REQUIRED SHARED STATIC STATUS STREQUAL STRING",
    "TARGET TRUE VERSION WARNING WORKING_DIRECTORY",
};

// The hypertext lexer marks an SGML declaration whose command isn't in its list as an error.
constexpr std::initializer_list<const char*> SGML_KEYWORDS = { "ATTLIST DOCTYPE ELEMENT ENTITY NOTATION doctype" };

constexpr std::initializer_list<const char*> JSON_KEYWORDS = { "false null true" };
constexpr std::initializer_list<const char*> YAML_KEYWORDS = { "false no null off on true yes" };

//----------------------------------------------------------------------------------------------------------------------
// Styles
//----------------------------------------------------------------------------------------------------------------------

constexpr std::initializer_list<StyleRole> CPP_STYLES = {
    { wxSTC_C_COMMENT, Role::COMMENT },
    { wxSTC_C_COMMENTLINE, Role::COMMENT },
    { wxSTC_C_COMMENTDOC, Role::COMMENT },
    { wxSTC_C_COMMENTLINEDOC, Role::COMMENT },
    { wxSTC_C_COMMENTDOCKEYWORD, Role::COMMENT },
    { wxSTC_C_COMMENTDOCKEYWORDERROR, Role::COMMENT },
    { wxSTC_C_PREPROCESSORCOMMENT, Role::COMMENT },
    { wxSTC_C_PREPROCESSORCOMMENTDOC, Role::COMMENT },
    { wxSTC_C_TASKMARKER, Role::COMMENT },
    { wxSTC_C_NUMBER, Role::NUMBER },
    { wxSTC_C_UUID, Role::NUMBER },
    { wxSTC_C_USERLITERAL, Role::NUMBER },
    { wxSTC_C_WORD, Role::KEYWORD },
    { wxSTC_C_WORD2, Role::TYPE },
    { wxSTC_C_GLOBALCLASS, Role::TYPE },
    { wxSTC_C_STRING, Role::STRING },
    { wxSTC_C_CHARACTER, Role::STRING },
    { wxSTC_C_VERBATIM, Role::STRING },
    { wxSTC_C_REGEX, Role::STRING },
    { wxSTC_C_STRINGRAW, Role::STRING },
    { wxSTC_C_TRIPLEVERBATIM, Role::STRING },
    { wxSTC_C_HASHQUOTEDSTRING, Role::STRING },
    { wxSTC_C_ESCAPESEQUENCE, Role::STRING },
    { wxSTC_C_PREPROCESSOR, Role::PREPROCESSOR },
    { wxSTC_C_OPERATOR, Role::OPERATOR },
    { wxSTC_C_STRINGEOL, Role::INVALID },
};

constexpr std::initializer_list<StyleRole> PYTHON_STYLES = {
    { wxSTC_P_COMMENTLINE, Role::COMMENT }, { wxSTC_P_COMMENTBLOCK, Role::COMMENT },
    { wxSTC_P_NUMBER, Role::NUMBER },       { wxSTC_P_STRING, Role::STRING },
    { wxSTC_P_CHARACTER, Role::STRING },    { wxSTC_P_TRIPLE, Role::STRING },
    { wxSTC_P_TRIPLEDOUBLE, Role::STRING },
#if wxCHECK_VERSION(3, 3, 0)
    { wxSTC_P_FSTRING, Role::STRING },      { wxSTC_P_FCHARACTER, Role::STRING },
    { wxSTC_P_FTRIPLE, Role::STRING },      { wxSTC_P_FTRIPLEDOUBLE, Role::STRING },
#endif
    { wxSTC_P_WORD, Role::KEYWORD },        { wxSTC_P_WORD2, Role::TYPE },
    { wxSTC_P_CLASSNAME, Role::TYPE },      { wxSTC_P_DECORATOR, Role::PREPROCESSOR },
    { wxSTC_P_OPERATOR, Role::OPERATOR },   { wxSTC_P_STRINGEOL, Role::INVALID },
};

// HTML, XML and PHP, with the scripts the hypertext lexer finds in HTML. The lexer calls a tag or attribute unknown
// when its word list doesn't have it, and padish gives it no word list.
constexpr std::initializer_list<StyleRole> MARKUP_STYLES = {
    { wxSTC_H_TAG, Role::TAG },
    { wxSTC_H_TAGUNKNOWN, Role::TAG },
    { wxSTC_H_TAGEND, Role::TAG },
    { wxSTC_H_SGML_DEFAULT, Role::TAG },
    { wxSTC_H_ATTRIBUTE, Role::ATTRIBUTE },
    { wxSTC_H_ATTRIBUTEUNKNOWN, Role::ATTRIBUTE },
    { wxSTC_H_SGML_1ST_PARAM, Role::ATTRIBUTE },
    { wxSTC_H_NUMBER, Role::NUMBER },
    { wxSTC_H_DOUBLESTRING, Role::STRING },
    { wxSTC_H_SINGLESTRING, Role::STRING },
    { wxSTC_H_VALUE, Role::STRING },
    { wxSTC_H_CDATA, Role::STRING },
    { wxSTC_H_SGML_DOUBLESTRING, Role::STRING },
    { wxSTC_H_SGML_SIMPLESTRING, Role::STRING },
    { wxSTC_H_COMMENT, Role::COMMENT },
    { wxSTC_H_XCCOMMENT, Role::COMMENT },
    { wxSTC_H_SGML_COMMENT, Role::COMMENT },
    { wxSTC_H_SGML_1ST_PARAM_COMMENT, Role::COMMENT },
    { wxSTC_H_ENTITY, Role::KEYWORD },
    { wxSTC_H_SGML_COMMAND, Role::KEYWORD },
    { wxSTC_H_SGML_SPECIAL, Role::KEYWORD },
    { wxSTC_H_SGML_ENTITY, Role::KEYWORD },
    { wxSTC_H_XMLSTART, Role::PREPROCESSOR },
    { wxSTC_H_XMLEND, Role::PREPROCESSOR },
    { wxSTC_H_QUESTION, Role::PREPROCESSOR },
    { wxSTC_H_ASP, Role::PREPROCESSOR },
    { wxSTC_H_ASPAT, Role::PREPROCESSOR },
    { wxSTC_H_SGML_ERROR, Role::INVALID },
    { wxSTC_HJ_COMMENT, Role::COMMENT },
    { wxSTC_HJ_COMMENTLINE, Role::COMMENT },
    { wxSTC_HJ_COMMENTDOC, Role::COMMENT },
    { wxSTC_HJ_NUMBER, Role::NUMBER },
    { wxSTC_HJ_KEYWORD, Role::KEYWORD },
    { wxSTC_HJ_DOUBLESTRING, Role::STRING },
    { wxSTC_HJ_SINGLESTRING, Role::STRING },
    { wxSTC_HJ_REGEX, Role::STRING },
#if wxCHECK_VERSION(3, 3, 0)
    { wxSTC_HJ_TEMPLATELITERAL, Role::STRING },
#endif
    { wxSTC_HJ_SYMBOLS, Role::OPERATOR },
    { wxSTC_HJ_STRINGEOL, Role::INVALID },
    { wxSTC_HPHP_COMMENT, Role::COMMENT },
    { wxSTC_HPHP_COMMENTLINE, Role::COMMENT },
    { wxSTC_HPHP_NUMBER, Role::NUMBER },
    { wxSTC_HPHP_WORD, Role::KEYWORD },
    { wxSTC_HPHP_HSTRING, Role::STRING },
    { wxSTC_HPHP_SIMPLESTRING, Role::STRING },
    { wxSTC_HPHP_HSTRING_VARIABLE, Role::STRING },
    { wxSTC_HPHP_OPERATOR, Role::OPERATOR },
};

// Properties the lexer has no word list for are unknown, and styled like the rest.
constexpr std::initializer_list<StyleRole> CSS_STYLES = {
    { wxSTC_CSS_TAG, Role::TAG },
    { wxSTC_CSS_CLASS, Role::TYPE },
    { wxSTC_CSS_ID, Role::TYPE },
    { wxSTC_CSS_VARIABLE, Role::TYPE },
    { wxSTC_CSS_PSEUDOCLASS, Role::KEYWORD },
    { wxSTC_CSS_UNKNOWN_PSEUDOCLASS, Role::KEYWORD },
    { wxSTC_CSS_PSEUDOELEMENT, Role::KEYWORD },
    { wxSTC_CSS_EXTENDED_PSEUDOCLASS, Role::KEYWORD },
    { wxSTC_CSS_EXTENDED_PSEUDOELEMENT, Role::KEYWORD },
    { wxSTC_CSS_IMPORTANT, Role::KEYWORD },
    { wxSTC_CSS_IDENTIFIER, Role::ATTRIBUTE },
    { wxSTC_CSS_IDENTIFIER2, Role::ATTRIBUTE },
    { wxSTC_CSS_IDENTIFIER3, Role::ATTRIBUTE },
    { wxSTC_CSS_UNKNOWN_IDENTIFIER, Role::ATTRIBUTE },
    { wxSTC_CSS_EXTENDED_IDENTIFIER, Role::ATTRIBUTE },
    { wxSTC_CSS_ATTRIBUTE, Role::ATTRIBUTE },
    { wxSTC_CSS_VALUE, Role::NUMBER },
    { wxSTC_CSS_COMMENT, Role::COMMENT },
    { wxSTC_CSS_DIRECTIVE, Role::PREPROCESSOR },
#if wxCHECK_VERSION(3, 3, 0)
    { wxSTC_CSS_GROUP_RULE, Role::PREPROCESSOR },
#endif
    { wxSTC_CSS_DOUBLESTRING, Role::STRING },
    { wxSTC_CSS_SINGLESTRING, Role::STRING },
    { wxSTC_CSS_OPERATOR, Role::OPERATOR },
};

constexpr std::initializer_list<StyleRole> JSON_STYLES = {
    { wxSTC_JSON_PROPERTYNAME, Role::ATTRIBUTE }, { wxSTC_JSON_STRING, Role::STRING },
    { wxSTC_JSON_ESCAPESEQUENCE, Role::STRING },  { wxSTC_JSON_URI, Role::STRING },
    { wxSTC_JSON_COMPACTIRI, Role::STRING },      { wxSTC_JSON_NUMBER, Role::NUMBER },
    { wxSTC_JSON_KEYWORD, Role::KEYWORD },        { wxSTC_JSON_LDKEYWORD, Role::KEYWORD },
    { wxSTC_JSON_LINECOMMENT, Role::COMMENT },    { wxSTC_JSON_BLOCKCOMMENT, Role::COMMENT },
    { wxSTC_JSON_OPERATOR, Role::OPERATOR },      { wxSTC_JSON_STRINGEOL, Role::INVALID },
    { wxSTC_JSON_ERROR, Role::INVALID },
};

constexpr std::initializer_list<StyleRole> LUA_STYLES = {
    { wxSTC_LUA_COMMENT, Role::COMMENT },    { wxSTC_LUA_COMMENTLINE, Role::COMMENT },
    { wxSTC_LUA_COMMENTDOC, Role::COMMENT }, { wxSTC_LUA_STRING, Role::STRING },
    { wxSTC_LUA_CHARACTER, Role::STRING },   { wxSTC_LUA_LITERALSTRING, Role::STRING },
    { wxSTC_LUA_NUMBER, Role::NUMBER },      { wxSTC_LUA_WORD, Role::KEYWORD },
    { wxSTC_LUA_WORD2, Role::TYPE },         { wxSTC_LUA_PREPROCESSOR, Role::PREPROCESSOR },
    { wxSTC_LUA_OPERATOR, Role::OPERATOR },  { wxSTC_LUA_STRINGEOL, Role::INVALID },
};

constexpr std::initializer_list<StyleRole> PERL_STYLES = {
    { wxSTC_PL_COMMENTLINE, Role::COMMENT },  { wxSTC_PL_POD, Role::COMMENT },
    { wxSTC_PL_POD_VERB, Role::COMMENT },     { wxSTC_PL_DATASECTION, Role::COMMENT },
    { wxSTC_PL_NUMBER, Role::NUMBER },        { wxSTC_PL_WORD, Role::KEYWORD },
    { wxSTC_PL_STRING, Role::STRING },        { wxSTC_PL_CHARACTER, Role::STRING },
    { wxSTC_PL_LONGQUOTE, Role::STRING },     { wxSTC_PL_BACKTICKS, Role::STRING },
    { wxSTC_PL_REGEX, Role::STRING },         { wxSTC_PL_REGSUBST, Role::STRING },
    { wxSTC_PL_XLAT, Role::STRING },          { wxSTC_PL_HERE_DELIM, Role::STRING },
    { wxSTC_PL_HERE_Q, Role::STRING },        { wxSTC_PL_HERE_QQ, Role::STRING },
    { wxSTC_PL_HERE_QX, Role::STRING },       { wxSTC_PL_STRING_Q, Role::STRING },
    { wxSTC_PL_STRING_QQ, Role::STRING },     { wxSTC_PL_STRING_QX, Role::STRING },
    { wxSTC_PL_STRING_QR, Role::STRING },     { wxSTC_PL_STRING_QW, Role::STRING },
    { wxSTC_PL_STRING_VAR, Role::STRING },    { wxSTC_PL_REGEX_VAR, Role::STRING },
    { wxSTC_PL_REGSUBST_VAR, Role::STRING },  { wxSTC_PL_BACKTICKS_VAR, Role::STRING },
    { wxSTC_PL_HERE_QQ_VAR, Role::STRING },   { wxSTC_PL_HERE_QX_VAR, Role::STRING },
    { wxSTC_PL_STRING_QQ_VAR, Role::STRING }, { wxSTC_PL_STRING_QX_VAR, Role::STRING },
    { wxSTC_PL_STRING_QR_VAR, Role::STRING }, { wxSTC_PL_FORMAT, Role::STRING },
    { wxSTC_PL_FORMAT_IDENT, Role::STRING },  { wxSTC_PL_PREPROCESSOR, Role::PREPROCESSOR },
    { wxSTC_PL_OPERATOR, Role::OPERATOR },    { wxSTC_PL_PUNCTUATION, Role::OPERATOR },
    { wxSTC_PL_ERROR, Role::INVALID },
};

constexpr std::initializer_list<StyleRole> RUBY_STYLES = {
    { wxSTC_RB_COMMENTLINE, Role::COMMENT }, { wxSTC_RB_POD, Role::COMMENT },
    { wxSTC_RB_DATASECTION, Role::COMMENT }, { wxSTC_RB_NUMBER, Role::NUMBER },
    { wxSTC_RB_SYMBOL, Role::NUMBER },       { wxSTC_RB_WORD, Role::KEYWORD },
    { wxSTC_RB_CLASSNAME, Role::TYPE },      { wxSTC_RB_MODULE_NAME, Role::TYPE },
    { wxSTC_RB_STRING, Role::STRING },       { wxSTC_RB_CHARACTER, Role::STRING },
    { wxSTC_RB_REGEX, Role::STRING },        { wxSTC_RB_BACKTICKS, Role::STRING },
    { wxSTC_RB_HERE_DELIM, Role::STRING },   { wxSTC_RB_HERE_Q, Role::STRING },
    { wxSTC_RB_HERE_QQ, Role::STRING },      { wxSTC_RB_HERE_QX, Role::STRING },
    { wxSTC_RB_STRING_Q, Role::STRING },     { wxSTC_RB_STRING_QQ, Role::STRING },
    { wxSTC_RB_STRING_QX, Role::STRING },    { wxSTC_RB_STRING_QR, Role::STRING },
    { wxSTC_RB_STRING_QW, Role::STRING },
#if wxCHECK_VERSION(3, 3, 0)
    { wxSTC_RB_STRING_W, Role::STRING },     { wxSTC_RB_STRING_I, Role::STRING },
    { wxSTC_RB_STRING_QI, Role::STRING },    { wxSTC_RB_STRING_QS, Role::STRING },
#endif
    { wxSTC_RB_OPERATOR, Role::OPERATOR },   { wxSTC_RB_ERROR, Role::INVALID },
};

constexpr std::initializer_list<StyleRole> SHELL_STYLES = {
    { wxSTC_SH_COMMENTLINE, Role::COMMENT }, { wxSTC_SH_NUMBER, Role::NUMBER },
    { wxSTC_SH_WORD, Role::KEYWORD },        { wxSTC_SH_STRING, Role::STRING },
    { wxSTC_SH_CHARACTER, Role::STRING },    { wxSTC_SH_BACKTICKS, Role::STRING },
    { wxSTC_SH_HERE_DELIM, Role::STRING },   { wxSTC_SH_HERE_Q, Role::STRING },
    { wxSTC_SH_OPERATOR, Role::OPERATOR },   { wxSTC_SH_ERROR, Role::INVALID },
};

constexpr std::initializer_list<StyleRole> BATCH_STYLES = {
    { wxSTC_BAT_COMMENT, Role::COMMENT },
#if wxCHECK_VERSION(3, 3, 0)
    { wxSTC_BAT_AFTER_LABEL, Role::COMMENT },
#endif
    { wxSTC_BAT_WORD, Role::KEYWORD },        { wxSTC_BAT_COMMAND, Role::TYPE },
    { wxSTC_BAT_LABEL, Role::PREPROCESSOR },  { wxSTC_BAT_HIDE, Role::OPERATOR },
    { wxSTC_BAT_OPERATOR, Role::OPERATOR },
};

constexpr std::initializer_list<StyleRole> POWERSHELL_STYLES = {
    { wxSTC_POWERSHELL_COMMENT, Role::COMMENT },
    { wxSTC_POWERSHELL_COMMENTSTREAM, Role::COMMENT },
    { wxSTC_POWERSHELL_COMMENTDOCKEYWORD, Role::COMMENT },
    { wxSTC_POWERSHELL_STRING, Role::STRING },
    { wxSTC_POWERSHELL_CHARACTER, Role::STRING },
    { wxSTC_POWERSHELL_HERE_STRING, Role::STRING },
    { wxSTC_POWERSHELL_HERE_CHARACTER, Role::STRING },
    { wxSTC_POWERSHELL_NUMBER, Role::NUMBER },
    { wxSTC_POWERSHELL_KEYWORD, Role::KEYWORD },
    { wxSTC_POWERSHELL_CMDLET, Role::TYPE },
    { wxSTC_POWERSHELL_ALIAS, Role::TYPE },
    { wxSTC_POWERSHELL_FUNCTION, Role::TYPE },
    { wxSTC_POWERSHELL_OPERATOR, Role::OPERATOR },
};

constexpr std::initializer_list<StyleRole> DIFF_STYLES = {
    { wxSTC_DIFF_COMMENT, Role::COMMENT },
    { wxSTC_DIFF_COMMAND, Role::KEYWORD },
    { wxSTC_DIFF_HEADER, Role::HEADING },
    { wxSTC_DIFF_POSITION, Role::PREPROCESSOR },
    { wxSTC_DIFF_CHANGED, Role::TYPE },
    { wxSTC_DIFF_ADDED, Role::INSERTED },
    { wxSTC_DIFF_DELETED, Role::DELETED },
#if wxCHECK_VERSION(3, 3, 0)
    { wxSTC_DIFF_PATCH_ADD, Role::INSERTED },
    { wxSTC_DIFF_PATCH_DELETE, Role::INSERTED },
    { wxSTC_DIFF_REMOVED_PATCH_ADD, Role::DELETED },
    { wxSTC_DIFF_REMOVED_PATCH_DELETE, Role::DELETED },
#endif
};

constexpr std::initializer_list<StyleRole> MAKEFILE_STYLES = {
    { wxSTC_MAKE_COMMENT, Role::COMMENT }, { wxSTC_MAKE_PREPROCESSOR, Role::PREPROCESSOR },
    { wxSTC_MAKE_TARGET, Role::KEYWORD },  { wxSTC_MAKE_OPERATOR, Role::OPERATOR },
    { wxSTC_MAKE_IDEOL, Role::INVALID },
};

constexpr std::initializer_list<StyleRole> CMAKE_STYLES = {
    { wxSTC_CMAKE_COMMENT, Role::COMMENT },    { wxSTC_CMAKE_STRINGDQ, Role::STRING },
    { wxSTC_CMAKE_STRINGLQ, Role::STRING },    { wxSTC_CMAKE_STRINGRQ, Role::STRING },
    { wxSTC_CMAKE_COMMANDS, Role::KEYWORD },   { wxSTC_CMAKE_WHILEDEF, Role::KEYWORD },
    { wxSTC_CMAKE_FOREACHDEF, Role::KEYWORD }, { wxSTC_CMAKE_IFDEFINEDEF, Role::KEYWORD },
    { wxSTC_CMAKE_MACRODEF, Role::KEYWORD },   { wxSTC_CMAKE_PARAMETERS, Role::ATTRIBUTE },
    { wxSTC_CMAKE_VARIABLE, Role::TYPE },      { wxSTC_CMAKE_STRINGVAR, Role::TYPE },
    { wxSTC_CMAKE_NUMBER, Role::NUMBER },
};

constexpr std::initializer_list<StyleRole> MARKDOWN_STYLES = {
    { wxSTC_MARKDOWN_HEADER1, Role::HEADING },     { wxSTC_MARKDOWN_HEADER2, Role::HEADING },
    { wxSTC_MARKDOWN_HEADER3, Role::HEADING },     { wxSTC_MARKDOWN_HEADER4, Role::HEADING },
    { wxSTC_MARKDOWN_HEADER5, Role::HEADING },     { wxSTC_MARKDOWN_HEADER6, Role::HEADING },
    { wxSTC_MARKDOWN_LINK, Role::LINK },           { wxSTC_MARKDOWN_CODE, Role::STRING },
    { wxSTC_MARKDOWN_CODE2, Role::STRING },        { wxSTC_MARKDOWN_CODEBK, Role::STRING },
    { wxSTC_MARKDOWN_BLOCKQUOTE, Role::COMMENT },  { wxSTC_MARKDOWN_ULIST_ITEM, Role::OPERATOR },
    { wxSTC_MARKDOWN_OLIST_ITEM, Role::OPERATOR }, { wxSTC_MARKDOWN_HRULE, Role::OPERATOR },
    { wxSTC_MARKDOWN_STRONG1, Role::STRONG },      { wxSTC_MARKDOWN_STRONG2, Role::STRONG },
    { wxSTC_MARKDOWN_EM1, Role::EMPHASIS },        { wxSTC_MARKDOWN_EM2, Role::EMPHASIS },
};

constexpr std::initializer_list<StyleRole> YAML_STYLES = {
    { wxSTC_YAML_COMMENT, Role::COMMENT }, { wxSTC_YAML_IDENTIFIER, Role::ATTRIBUTE },
    { wxSTC_YAML_KEYWORD, Role::KEYWORD }, { wxSTC_YAML_NUMBER, Role::NUMBER },
    { wxSTC_YAML_REFERENCE, Role::TYPE },  { wxSTC_YAML_DOCUMENT, Role::HEADING },
    { wxSTC_YAML_TEXT, Role::STRING },     { wxSTC_YAML_OPERATOR, Role::OPERATOR },
    { wxSTC_YAML_ERROR, Role::INVALID },
};

constexpr std::initializer_list<StyleRole> INI_STYLES = {
    { wxSTC_PROPS_COMMENT, Role::COMMENT },     { wxSTC_PROPS_SECTION, Role::HEADING },
    { wxSTC_PROPS_KEY, Role::ATTRIBUTE },       { wxSTC_PROPS_ASSIGNMENT, Role::OPERATOR },
    { wxSTC_PROPS_DEFVAL, Role::PREPROCESSOR },
};

#if wxCHECK_VERSION(3, 3, 0)
constexpr std::initializer_list<StyleRole> TOML_STYLES = {
    { wxSTC_TOML_COMMENT, Role::COMMENT },         { wxSTC_TOML_TABLE, Role::HEADING },
    { wxSTC_TOML_KEY, Role::ATTRIBUTE },           { wxSTC_TOML_KEYWORD, Role::KEYWORD },
    { wxSTC_TOML_NUMBER, Role::NUMBER },           { wxSTC_TOML_DATETIME, Role::NUMBER },
    { wxSTC_TOML_STRING_SQ, Role::STRING },        { wxSTC_TOML_STRING_DQ, Role::STRING },
    { wxSTC_TOML_TRIPLE_STRING_SQ, Role::STRING }, { wxSTC_TOML_TRIPLE_STRING_DQ, Role::STRING },
    { wxSTC_TOML_ESCAPECHAR, Role::STRING },       { wxSTC_TOML_OPERATOR, Role::OPERATOR },
    { wxSTC_TOML_STRINGEOL, Role::INVALID },       { wxSTC_TOML_ERROR, Role::INVALID },
};

constexpr std::initializer_list<const char*> TOML_KEYWORDS = { "false inf nan true" };
#endif

constexpr std::initializer_list<StyleRole> SQL_STYLES = {
    { wxSTC_SQL_COMMENT, Role::COMMENT },
    { wxSTC_SQL_COMMENTLINE, Role::COMMENT },
    { wxSTC_SQL_COMMENTDOC, Role::COMMENT },
    { wxSTC_SQL_COMMENTLINEDOC, Role::COMMENT },
    { wxSTC_SQL_COMMENTDOCKEYWORD, Role::COMMENT },
    { wxSTC_SQL_COMMENTDOCKEYWORDERROR, Role::COMMENT },
    { wxSTC_SQL_SQLPLUS_COMMENT, Role::COMMENT },
    { wxSTC_SQL_NUMBER, Role::NUMBER },
    { wxSTC_SQL_WORD, Role::KEYWORD },
    { wxSTC_SQL_WORD2, Role::TYPE },
    { wxSTC_SQL_STRING, Role::STRING },
    { wxSTC_SQL_CHARACTER, Role::STRING },
    { wxSTC_SQL_SQLPLUS, Role::PREPROCESSOR },
    { wxSTC_SQL_OPERATOR, Role::OPERATOR },
};

constexpr std::initializer_list<StyleRole> RUST_STYLES = {
    { wxSTC_RUST_COMMENTBLOCK, Role::COMMENT },
    { wxSTC_RUST_COMMENTLINE, Role::COMMENT },
    { wxSTC_RUST_COMMENTBLOCKDOC, Role::COMMENT },
    { wxSTC_RUST_COMMENTLINEDOC, Role::COMMENT },
    { wxSTC_RUST_NUMBER, Role::NUMBER },
    { wxSTC_RUST_WORD, Role::KEYWORD },
    { wxSTC_RUST_WORD2, Role::TYPE },
    { wxSTC_RUST_STRING, Role::STRING },
    { wxSTC_RUST_STRINGR, Role::STRING },
    { wxSTC_RUST_CHARACTER, Role::STRING },
    { wxSTC_RUST_BYTESTRING, Role::STRING },
    { wxSTC_RUST_BYTESTRINGR, Role::STRING },
    { wxSTC_RUST_BYTECHARACTER, Role::STRING },
#if wxCHECK_VERSION(3, 3, 0)
    { wxSTC_RUST_CSTRING, Role::STRING },
    { wxSTC_RUST_CSTRINGR, Role::STRING },
#endif
    { wxSTC_RUST_LIFETIME, Role::ATTRIBUTE },
    { wxSTC_RUST_MACRO, Role::PREPROCESSOR },
    { wxSTC_RUST_OPERATOR, Role::OPERATOR },
    { wxSTC_RUST_LEXERROR, Role::INVALID },
};

//----------------------------------------------------------------------------------------------------------------------
// Lexers
//----------------------------------------------------------------------------------------------------------------------

// Values for lexer.cpp.backquoted.strings. Scintilla before Lexilla reads it as on or off, and takes both values as
// raw strings.
constexpr const char* NO_BACKQUOTED_STRINGS = "0";
constexpr const char* RAW_BACKQUOTED_STRINGS = "1";
constexpr const char* TEMPLATE_LITERALS = "2";

// The C++ lexer, for the languages whose syntax is close enough to C's.
Lexer buildCPPLexer(std::initializer_list<const char*> keywords, std::initializer_list<const char*> types,
                    const char* backQuotedStrings, bool hasTripleQuotedStrings)
{
    Lexer lexer;
    lexer.name = "cpp";
    lexer.keywords = { { 0, keywords }, { 1, types } };
    lexer.properties = {
        // The lexer can't know which macros a build defines, so it would grey out one side of every #ifdef.
        { "lexer.cpp.track.preprocessor", "0" },
        { "lexer.cpp.backquoted.strings", backQuotedStrings },
        { "lexer.cpp.triplequoted.strings", hasTripleQuotedStrings ? "1" : "0" },
    };
    lexer.styles = CPP_STYLES;
    return lexer;
}

Lexer buildMarkupLexer(const char* name)
{
    Lexer lexer;
    lexer.name = name;
    lexer.keywords = {
        { 1, JAVASCRIPT_KEYWORDS },
        { 4, PHP_KEYWORDS },
        { 5, SGML_KEYWORDS },
    };
    lexer.styles = MARKUP_STYLES;
    return lexer;
}

Lexer buildINILexer()
{
    Lexer lexer;
    lexer.name = "props";
    lexer.styles = INI_STYLES;
    return lexer;
}

Lexer buildLexer(const char* name, std::initializer_list<StyleRole> styles, std::vector<KeywordSet> keywords = {})
{
    Lexer lexer;
    lexer.name = name;
    lexer.keywords = std::move(keywords);
    lexer.styles = styles;
    return lexer;
}

Lexer getLexer(Language language)
{
    switch(language)
    {
        case Language::PLAIN_TEXT:
            return {};
        case Language::BATCH:
            return buildLexer("batch", BATCH_STYLES, { { 0, BATCH_KEYWORDS } });
        case Language::C:
            return buildCPPLexer(C_KEYWORDS, C_TYPES, NO_BACKQUOTED_STRINGS, false);
        case Language::CSHARP:
            return buildCPPLexer(CSHARP_KEYWORDS, CSHARP_TYPES, NO_BACKQUOTED_STRINGS, true);
        case Language::CPP:
            return buildCPPLexer(CPP_KEYWORDS, CPP_TYPES, NO_BACKQUOTED_STRINGS, false);
        case Language::CMAKE:
            return buildLexer("cmake", CMAKE_STYLES, { { 0, CMAKE_COMMANDS }, { 1, CMAKE_PARAMETERS } });
        case Language::CSS:
            return buildLexer("css", CSS_STYLES);
        case Language::DIFF:
            return buildLexer("diff", DIFF_STYLES);
        case Language::GO:
            return buildCPPLexer(GO_KEYWORDS, GO_TYPES, RAW_BACKQUOTED_STRINGS, false);
        case Language::HTML:
            return buildMarkupLexer("hypertext");
        case Language::INI:
            return buildINILexer();
        case Language::JAVA:
            return buildCPPLexer(JAVA_KEYWORDS, JAVA_TYPES, NO_BACKQUOTED_STRINGS, true);
        case Language::JAVASCRIPT:
            return buildCPPLexer(JAVASCRIPT_KEYWORDS, JAVASCRIPT_TYPES, TEMPLATE_LITERALS, false);
        case Language::JSON:
        {
            Lexer lexer = buildLexer("json", JSON_STYLES, { { 0, JSON_KEYWORDS } });
            lexer.properties = { { "lexer.json.allow.comments", "1" }, { "lexer.json.escape.sequence", "1" } };
            return lexer;
        }
        case Language::LUA:
            return buildLexer("lua", LUA_STYLES, { { 0, LUA_KEYWORDS }, { 1, LUA_BUILTINS } });
        case Language::MAKEFILE:
            return buildLexer("makefile", MAKEFILE_STYLES);
        case Language::MARKDOWN:
        {
            Lexer lexer = buildLexer("markdown", MARKDOWN_STYLES);
            lexer.properties = { { "lexer.markdown.header.eolfill", "1" } };
            return lexer;
        }
        case Language::PERL:
            return buildLexer("perl", PERL_STYLES, { { 0, PERL_KEYWORDS } });
        case Language::PHP:
            return buildMarkupLexer("hypertext");
        case Language::POWERSHELL:
            return buildLexer("powershell", POWERSHELL_STYLES, { { 0, POWERSHELL_KEYWORDS } });
        case Language::PYTHON:
            return buildLexer("python", PYTHON_STYLES, { { 0, PYTHON_KEYWORDS }, { 1, PYTHON_BUILTINS } });
        case Language::RUBY:
            return buildLexer("ruby", RUBY_STYLES, { { 0, RUBY_KEYWORDS } });
        case Language::RUST:
            return buildLexer("rust", RUST_STYLES, { { 0, RUST_KEYWORDS }, { 1, RUST_TYPES } });
        case Language::SHELL:
            return buildLexer("bash", SHELL_STYLES, { { 0, SHELL_KEYWORDS } });
        case Language::SQL:
            return buildLexer("sql", SQL_STYLES, { { 0, SQL_KEYWORDS }, { 1, SQL_TYPES } });
        case Language::SWIFT:
            return buildCPPLexer(SWIFT_KEYWORDS, SWIFT_TYPES, NO_BACKQUOTED_STRINGS, true);
        case Language::TOML:
#if wxCHECK_VERSION(3, 3, 0)
            return buildLexer("toml", TOML_STYLES, { { 0, TOML_KEYWORDS } });
#else
            // Scintilla before Lexilla has no TOML lexer. Its INI lexer gets the tables and keys.
            return buildINILexer();
#endif
        case Language::TYPESCRIPT:
            // TypeScript's built-in types are JavaScript's.
            // NOLINTNEXTLINE(readability-suspicious-call-argument)
            return buildCPPLexer(TYPESCRIPT_KEYWORDS, JAVASCRIPT_TYPES, TEMPLATE_LITERALS, false);
        case Language::XML:
            return buildMarkupLexer("xml");
        case Language::YAML:
            break;
    }
    return buildLexer("yaml", YAML_STYLES, { { 0, YAML_KEYWORDS } });
}

wxString joinWords(std::initializer_list<const char*> words)
{
    wxString joined;
    for(const char* piece : words)
    {
        if(!joined.empty())
        {
            joined += ' ';
        }
        joined += piece;
    }
    return joined;
}

//----------------------------------------------------------------------------------------------------------------------
// Colours
//----------------------------------------------------------------------------------------------------------------------

wxColour toColour(const RGBColour& colour)
{
    return { colour.red, colour.green, colour.blue };
}

// Mixes the given share of the foreground into the background.
wxColour blendColours(const wxColour& foreground, const wxColour& background, double share)
{
    return { wxColour::AlphaBlend(foreground.Red(), background.Red(), share),
             wxColour::AlphaBlend(foreground.Green(), background.Green(), share),
             wxColour::AlphaBlend(foreground.Blue(), background.Blue(), share) };
}

//----------------------------------------------------------------------------------------------------------------------
// Squiggles
//----------------------------------------------------------------------------------------------------------------------

// Scintilla's documentation measures the pixmap squiggle 3 to 6 times faster on GTK, and says it looks worse on macOS
// at high resolution.
#ifdef __WXGTK__
constexpr int SQUIGGLE_STYLE = wxSTC_INDIC_SQUIGGLEPIXMAP;
#else
constexpr int SQUIGGLE_STYLE = wxSTC_INDIC_SQUIGGLE;
#endif

// Indicators below wxSTC_INDIC_CONTAINER belong to lexers. Each role has its own, since an indicator has one colour.
int getSquiggleIndicator(Role role)
{
    return wxSTC_INDIC_CONTAINER + static_cast<int>(role);
}
}

//----------------------------------------------------------------------------------------------------------------------

void SyntaxStyler::setLanguage(wxStyledTextCtrl* editor, Language language)
{
    const Lexer lexer = getLexer(language);

    // Properties and word lists belong to the lexer, so they go after it.
    editor->SetLexerLanguage(lexer.name);
    for(const LexerProperty& property : lexer.properties)
    {
        editor->SetProperty(property.name, property.value);
    }
    for(const KeywordSet& keywordSet : lexer.keywords)
    {
        editor->SetKeyWords(keywordSet.index, joinWords(keywordSet.words));
    }

    // A new lexer starts where the old one stopped, so the text it already styled would keep the old lexer's style
    // numbers. The null lexer takes every style as already 0, so the old styles are cleared, and the new lexer styles
    // the text from the start as it's shown.
    editor->ClearDocumentStyle();
    editor->StartStyling(0);
}

void SyntaxStyler::applyTheme(wxStyledTextCtrl* editor, Language language, const ThemeModel& theme)
{
    // The colours wxStyledTextCtrl picks when it's created, for the current light or dark mode.
    const wxVisualAttributes system = wxTextCtrl::GetClassDefaultAttributes();
    const wxColour background = theme.background ? toColour(*theme.background) : ColourUtil::toOpaqueRGB(system.colBg);
    const wxColour text = theme.text ? toColour(*theme.text) : ColourUtil::toOpaqueRGB(system.colFg, background);
    editor->StyleSetForeground(wxSTC_STYLE_DEFAULT, text);
    editor->StyleSetBackground(wxSTC_STYLE_DEFAULT, background);

    // Copies the default style, font included, to every other style.
    editor->StyleClearAll();

    // Bold and italic Markdown text stays bold and italic in a theme that leaves its role out.
    for(const StyleRole& styleRole : getLexer(language).styles)
    {
        const auto found = theme.roles.find(styleRole.role);
        const RoleStyle roleStyle = found != theme.roles.end() ? found->second : RoleStyle{};
        if(roleStyle.colour)
        {
            editor->StyleSetForeground(styleRole.style, toColour(*roleStyle.colour));
        }
        if(roleStyle.bold || styleRole.role == Role::STRONG)
        {
            editor->StyleSetBold(styleRole.style, true);
        }
        if(roleStyle.italic || styleRole.role == Role::EMPHASIS)
        {
            editor->StyleSetItalic(styleRole.style, true);
        }
    }

    for(const auto& [role, roleStyle] : theme.roles)
    {
        if(roleStyle.squiggle)
        {
            const int indicator = getSquiggleIndicator(role);
            editor->IndicatorSetStyle(indicator, SQUIGGLE_STYLE);
            editor->IndicatorSetForeground(indicator, roleStyle.colour ? toColour(*roleStyle.colour) : text);
        }
    }

    // macOS has no system colour for a margin beside text: its window background matches the text background. So the
    // margin is the background with a little of the text colour mixed in. The numbers are the text colour at half
    // strength, as macOS draws secondary text; wxWidgets has no system colour for that.
    const wxColour gutter =
        theme.lineNumberBackground ? toColour(*theme.lineNumberBackground) : blendColours(text, background, 0.06);
    editor->StyleSetBackground(wxSTC_STYLE_LINENUMBER, gutter);
    editor->StyleSetForeground(wxSTC_STYLE_LINENUMBER, theme.lineNumberText ? toColour(*theme.lineNumberText)
                                                                            : blendColours(text, gutter, 0.5));

    editor->SetCaretForeground(theme.caret ? toColour(*theme.caret) : text);

    // Selected text keeps its colour, as in macOS's own text views. With a selection text colour, Scintilla also draws
    // the text on each side of a selection edge separately, which moves the letters there slightly.
    editor->SetSelForeground(false, text);
    editor->SetSelBackground(
        true, theme.selection
                  ? toColour(*theme.selection)
                  : ColourUtil::toOpaqueRGB(wxSystemSettings::GetColour(wxSYS_COLOUR_HIGHLIGHT), background));
}

std::vector<SyntaxStyler::SquiggledStyle> SyntaxStyler::listSquiggledStyles(Language language, const ThemeModel& theme)
{
    std::vector<SquiggledStyle> squiggled;
    for(const StyleRole& styleRole : getLexer(language).styles)
    {
        const auto found = theme.roles.find(styleRole.role);
        if(found != theme.roles.end() && found->second.squiggle)
        {
            squiggled.push_back(SquiggledStyle{ styleRole.style, getSquiggleIndicator(styleRole.role) });
        }
    }
    return squiggled;
}

std::vector<int> SyntaxStyler::listSquiggleIndicators()
{
    std::vector<int> indicators;
    indicators.reserve(ROLES.size());
    for(const Role role : ROLES)
    {
        indicators.push_back(getSquiggleIndicator(role));
    }
    return indicators;
}

//----------------------------------------------------------------------------------------------------------------------
