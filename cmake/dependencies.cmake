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

set(wxUSE_AUI OFF CACHE BOOL "")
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

FetchContent_Declare(wxWidgets
    URL https://github.com/wxWidgets/wxWidgets/releases/download/v3.3.4/wxWidgets-3.3.4.tar.bz2
    URL_HASH SHA256=815c16cafa4fcbfcf25c5c0a3418309c62257b8a3b6f91d85a1367a134f98c98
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

FetchContent_MakeAvailable(wxWidgets doctest)

#-----------------------------------------------------------------------------------------------------------------------
