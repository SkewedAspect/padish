#-----------------------------------------------------------------------------------------------------------------------
# Dependencies
#-----------------------------------------------------------------------------------------------------------------------

include(FetchContent)

#-----------------------------------------------------------------------------------------------------------------------
# wxWidgets
#-----------------------------------------------------------------------------------------------------------------------

# wxWidgets defines its options as cache entries without overwriting existing ones, so these settings have to be in
# the cache before it loads.
set(wxBUILD_SHARED OFF CACHE BOOL "")
set(wxBUILD_INSTALL OFF CACHE BOOL "")
set(wxBUILD_PRECOMP OFF CACHE STRING "")

set(wxUSE_REGEX builtin CACHE STRING "")
set(wxUSE_ZLIB builtin CACHE STRING "")
set(wxUSE_LIBPNG builtin CACHE STRING "")
set(wxUSE_LIBJPEG OFF CACHE STRING "")
set(wxUSE_LIBTIFF OFF CACHE STRING "")
set(wxUSE_LIBWEBP OFF CACHE STRING "")

# Private fonts are on by default everywhere but GTK. padish needs them on Linux too, to load the Hack it ships beside
# the executable. Without fontconfig's and PangoFT2's development files, wxWidgets turns them off with a warning.
set(wxUSE_PRIVATE_FONTS ON CACHE BOOL "")

set(wxUSE_HTML OFF CACHE BOOL "")
set(wxUSE_WXHTML_HELP OFF CACHE BOOL "")
set(wxUSE_MEDIACTRL OFF CACHE BOOL "")
set(wxUSE_OPENGL OFF CACHE BOOL "")
set(wxUSE_PROPGRID OFF CACHE BOOL "")
set(wxUSE_RIBBON OFF CACHE BOOL "")
set(wxUSE_RICHTEXT OFF CACHE BOOL "")
set(wxUSE_WEBREQUEST OFF CACHE BOOL "")
set(wxUSE_WEBVIEW OFF CACHE BOOL "")
set(wxUSE_XML OFF CACHE BOOL "")
set(wxUSE_XRC OFF CACHE BOOL "")

# wxWidgets 3.3 needs Windows 7. 3.2 still runs on XP, and padish checks wxCHECK_VERSION before using anything newer.
option(PADISH_WX_3_2 "Build against wxWidgets 3.2, for Windows XP" OFF)

if(PADISH_WX_3_2)
    set(PADISH_WX_URL https://github.com/wxWidgets/wxWidgets/releases/download/v3.2.12/wxWidgets-3.2.12.tar.bz2)
    set(PADISH_WX_SHA256 a62719bb5e1dcc41c1a6fc1eecd499c7ee8521f70402c7b1bb3342a1e16344e0)
else()
    set(PADISH_WX_URL https://github.com/wxWidgets/wxWidgets/releases/download/v3.3.4/wxWidgets-3.3.4.tar.bz2)
    set(PADISH_WX_SHA256 815c16cafa4fcbfcf25c5c0a3418309c62257b8a3b6f91d85a1367a134f98c98)
endif()

FetchContent_Declare(wxWidgets
    URL ${PADISH_WX_URL}
    URL_HASH SHA256=${PADISH_WX_SHA256}
    SYSTEM
    EXCLUDE_FROM_ALL
)

#-----------------------------------------------------------------------------------------------------------------------
# doctest
#-----------------------------------------------------------------------------------------------------------------------

set(DOCTEST_NO_INSTALL ON CACHE BOOL "")

FetchContent_Declare(doctest
    URL https://github.com/doctest/doctest/releases/download/v2.5.3/doctest-v2.5.3.tar.gz
    URL_HASH SHA256=eb4a39729d091e43d4d593888bf4d145ee9a0f0e13f7404484b6f2fb60d5d50f
    SYSTEM
    EXCLUDE_FROM_ALL
)

#-----------------------------------------------------------------------------------------------------------------------
# PCRE2
#-----------------------------------------------------------------------------------------------------------------------

# Only the 8-bit static library, for searching the editor's UTF-8 text.
set(PCRE2_SUPPORT_JIT ON CACHE BOOL "")
set(PCRE2_BUILD_PCRE2GREP OFF CACHE BOOL "")
set(PCRE2_BUILD_TESTS OFF CACHE BOOL "")
set(PCRE2_SHOW_REPORT OFF CACHE BOOL "")

FetchContent_Declare(pcre2
    URL https://github.com/PCRE2Project/pcre2/releases/download/pcre2-10.49/pcre2-10.49.tar.bz2
    URL_HASH SHA256=53c156e1ba416a20da8e65395daa132da0d80e76910424caca3fcdae7831d384
    SYSTEM
    EXCLUDE_FROM_ALL
)

#-----------------------------------------------------------------------------------------------------------------------

FetchContent_MakeAvailable(wxWidgets doctest pcre2)

# wxWidgets 3.3's copy of Lexilla calls atoi() in lexlib/OptionSet.h without including <cstdlib>, and the libc++ in
# Clang 23 no longer pulls it in through other headers. Lexilla fixed this upstream in #391. 3.2 builds its lexers
# into wxscintilla and has no wxlexilla target.
if(TARGET wxlexilla)
    target_compile_options(wxlexilla PRIVATE -include cstdlib)
endif()

#-----------------------------------------------------------------------------------------------------------------------
