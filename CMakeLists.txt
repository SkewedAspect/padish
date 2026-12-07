#-----------------------------------------------------------------------------------------------------------------------
# padish
#-----------------------------------------------------------------------------------------------------------------------

cmake_minimum_required(VERSION 3.28)

project(padish VERSION 0.0.1 HOMEPAGE_URL "https://github.com/SkewedAspect/padish" LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(PADISH_BUILD_TESTS "Build the unit tests" ON)
option(PADISH_SANITIZE "Build padish's own targets with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

# Off in release builds, where anything that can set the user's environment could choose where updates come from.
option(PADISH_UPDATE_FEED_OVERRIDE "Let PADISH_UPDATE_FEED replace the GitHub releases as the update feed" OFF)

#-----------------------------------------------------------------------------------------------------------------------
# Compiler cache
#-----------------------------------------------------------------------------------------------------------------------

# Set before the dependencies are added, so wxWidgets' targets go through the cache too.
find_program(CCACHE_PROGRAM ccache)
if(CCACHE_PROGRAM)
    foreach(LANGUAGE C CXX OBJC OBJCXX)
        set(CMAKE_${LANGUAGE}_COMPILER_LAUNCHER "${CCACHE_PROGRAM}")
    endforeach()
endif()

include(cmake/dependencies.cmake)

#-----------------------------------------------------------------------------------------------------------------------
# Settings for padish's own targets
#-----------------------------------------------------------------------------------------------------------------------

# Dependencies are built without these flags: their headers come in as system headers, and the sanitizers only
# instrument our code. The flags are for the C and C++ compilers alone; the Windows resource compiler takes none.
function(padish_configure_target TARGET)
    target_include_directories(${TARGET} PRIVATE "${PROJECT_SOURCE_DIR}/src")
    target_compile_options(${TARGET} PRIVATE
        "$<$<COMPILE_LANGUAGE:C,CXX>:-Wall;-Wextra;-Wpedantic;-Wshadow;-Wconversion;-Werror>"
    )

    if(PADISH_SANITIZE)
        target_compile_options(${TARGET} PRIVATE
            "$<$<COMPILE_LANGUAGE:C,CXX>:-fsanitize=address,undefined;-fno-sanitize-recover=undefined>"
            "$<$<COMPILE_LANGUAGE:C,CXX>:-fno-omit-frame-pointer>"
        )
        target_link_options(${TARGET} PRIVATE -fsanitize=address,undefined)
    endif()
endfunction()

#-----------------------------------------------------------------------------------------------------------------------
# Core library
#-----------------------------------------------------------------------------------------------------------------------

# Everything below the clients, so the tests can link it without the GUI.
add_library(padishCore STATIC
    src/engines/editorSettings.cpp
    src/engines/encoding.cpp
    src/engines/language.cpp
    src/engines/lineEnding.cpp
    src/engines/modeline.cpp
    src/engines/search.cpp
    src/engines/textDiff.cpp
    src/engines/theme.cpp
    src/managers/document.cpp
    src/managers/session.cpp
    src/managers/settings.cpp
    src/managers/theme.cpp
    src/managers/update.cpp
    src/resource-access/editorSettings.cpp
    src/resource-access/file.cpp
    src/resource-access/settings.cpp
    src/resource-access/update.cpp
    src/utils/config.cpp
    src/utils/url.cpp
)
target_link_libraries(padishCore PUBLIC wx::base PRIVATE pcre2-8-static)

# pcre2.h declares the functions for one code unit width. padish searches UTF-8, so 8 bits.
target_compile_definitions(padishCore PRIVATE PCRE2_CODE_UNIT_WIDTH=8)

if(PADISH_UPDATER)
    target_link_libraries(padishCore PRIVATE velopack)
    target_compile_definitions(padishCore PRIVATE PADISH_UPDATER)
endif()
if(PADISH_UPDATE_FEED_OVERRIDE)
    target_compile_definitions(padishCore PRIVATE PADISH_UPDATE_FEED_OVERRIDE)
endif()
padish_configure_target(padishCore)

# The built-in themes are compiled in, each as a string of escaped bytes, and named by their file names.
file(GLOB PADISH_THEME_FILES CONFIGURE_DEPENDS
    RELATIVE "${PROJECT_SOURCE_DIR}"
    "${PROJECT_SOURCE_DIR}/resources/themes/*.ini"
)
set(PADISH_THEME_TEXTS "")
set(PADISH_THEME_ENTRIES "")
set(PADISH_THEME_INDEX 0)
foreach(THEME_FILE IN LISTS PADISH_THEME_FILES)
    get_filename_component(THEME_NAME "${THEME_FILE}" NAME_WLE)
    file(READ "${PROJECT_SOURCE_DIR}/${THEME_FILE}" THEME_HEX HEX)
    string(REGEX REPLACE "([0-9a-f][0-9a-f])" "\\\\x\\1" THEME_ESCAPED "${THEME_HEX}")
    set(THEME_TEXT "THEME_TEXT_${PADISH_THEME_INDEX}")
    string(APPEND PADISH_THEME_TEXTS "inline constexpr char ${THEME_TEXT}[] = \"${THEME_ESCAPED}\";\n")
    string(APPEND PADISH_THEME_ENTRIES "    BuiltInTheme{ \"${THEME_NAME}\", ${THEME_TEXT} },\n")
    math(EXPR PADISH_THEME_INDEX "${PADISH_THEME_INDEX} + 1")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/${THEME_FILE}")
endforeach()
configure_file(resources/builtInThemes.h.in "${PROJECT_BINARY_DIR}/generated/builtInThemes.h" @ONLY)

# Each language's sample for the Settings window's preview, compiled in as escaped bytes and named by its file name.
file(GLOB PADISH_PREVIEW_FILES CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/resources/previews/*.txt")
set(PADISH_PREVIEW_TEXTS "")
set(PADISH_PREVIEW_ENTRIES "")
set(PADISH_PREVIEW_INDEX 0)
foreach(PREVIEW_FILE IN LISTS PADISH_PREVIEW_FILES)
    get_filename_component(PREVIEW_KEY "${PREVIEW_FILE}" NAME_WLE)
    file(READ "${PREVIEW_FILE}" PREVIEW_HEX HEX)
    string(REGEX REPLACE "([0-9a-f][0-9a-f])" "\\\\x\\1" PREVIEW_ESCAPED "${PREVIEW_HEX}")
    set(PREVIEW_TEXT "PREVIEW_TEXT_${PADISH_PREVIEW_INDEX}")
    string(APPEND PADISH_PREVIEW_TEXTS "inline constexpr char ${PREVIEW_TEXT}[] = \"${PREVIEW_ESCAPED}\";\n")
    string(APPEND PADISH_PREVIEW_ENTRIES "    BuiltInPreview{ \"${PREVIEW_KEY}\", ${PREVIEW_TEXT} },\n")
    math(EXPR PADISH_PREVIEW_INDEX "${PADISH_PREVIEW_INDEX} + 1")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${PREVIEW_FILE}")
endforeach()
configure_file(resources/builtInPreviews.h.in "${PROJECT_BINARY_DIR}/generated/builtInPreviews.h" @ONLY)
target_include_directories(padishCore PRIVATE "${PROJECT_BINARY_DIR}/generated")

#-----------------------------------------------------------------------------------------------------------------------
# Application
#-----------------------------------------------------------------------------------------------------------------------

add_executable(padish WIN32 MACOSX_BUNDLE
    src/clients/app.cpp
    src/clients/appIcon.cpp
    src/clients/appInfo.cpp
    src/clients/appSettings.cpp
    src/clients/documentLabels.cpp
    src/clients/documentMessages.cpp
    src/clients/editorFrame.cpp
    src/clients/editorFrameMenus.cpp
    src/clients/editorPanel.cpp
    src/clients/editorPrintout.cpp
    src/clients/editorView.cpp
    src/clients/findDialog.cpp
    src/clients/fontDialog.cpp
    src/clients/nativeTabArt.cpp
    src/clients/printPreviewFrame.cpp
    src/clients/sessionKeeper.cpp
    src/clients/settingsWindow.cpp
    src/clients/syntax.cpp
    src/clients/tabGhostFrame.cpp
    src/clients/windowRegistry.cpp
    src/utils/app.cpp
    src/utils/colour.cpp
    src/utils/dialog.cpp
    src/utils/font.cpp
    src/utils/icon.cpp
    src/utils/print.cpp
    src/utils/spinCtrl.cpp
)
target_link_libraries(padish PRIVATE padishCore wx::aui wx::stc wx::core wx::base)
padish_configure_target(padish)

set_target_properties(padish PROPERTIES
    MACOSX_BUNDLE_INFO_PLIST "${PROJECT_SOURCE_DIR}/resources/macos/Info.plist.in"
    MACOSX_BUNDLE_BUNDLE_NAME "Padish"
    MACOSX_BUNDLE_ICON_FILE "padish.icns"
    MACOSX_BUNDLE_GUI_IDENTIFIER "app.padish.padish"
    MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
)

# Mac app bundles are named in title case, and CMake names the bundle after the executable. Other platforms keep the
# lowercase executable name.
if(APPLE)
    set_target_properties(padish PROPERTIES OUTPUT_NAME "Padish")

    # scripts/makeMacIcon.sh makes the icon from resources/padish.svg. The licences go beside it, for anyone who
    # looks inside the bundle.
    target_sources(padish PRIVATE resources/macos/padish.icns LICENSE THIRD_PARTY_NOTICES.md)
    set_source_files_properties(resources/macos/padish.icns LICENSE THIRD_PARTY_NOTICES.md
        PROPERTIES MACOSX_PACKAGE_LOCATION Resources
    )
endif()

# Hack, the default editor font, ships with padish. macOS loads it from the bundle's Resources/Fonts, which Info.plist
# names; elsewhere padish loads it at startup from a fonts folder beside the executable.
set(PADISH_FONT_FILES
    resources/fonts/Hack-Bold.ttf
    resources/fonts/Hack-BoldItalic.ttf
    resources/fonts/Hack-Italic.ttf
    resources/fonts/Hack-Regular.ttf
)
if(APPLE)
    target_sources(padish PRIVATE ${PADISH_FONT_FILES})
    set_source_files_properties(${PADISH_FONT_FILES} PROPERTIES MACOSX_PACKAGE_LOCATION Resources/Fonts)
else()
    list(TRANSFORM PADISH_FONT_FILES PREPEND "${PROJECT_SOURCE_DIR}/" OUTPUT_VARIABLE PADISH_FONT_PATHS)
    add_custom_command(TARGET padish POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:padish>/fonts"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different ${PADISH_FONT_PATHS} "$<TARGET_FILE_DIR:padish>/fonts"
    )
endif()

# macOS takes the app's icon from the bundle. Other systems take it from each window, so the SVG is compiled in for
# windows to draw it at the sizes they need.
file(READ "${PROJECT_SOURCE_DIR}/resources/padish.svg" PADISH_ICON_HEX HEX)
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," PADISH_ICON_BYTES "${PADISH_ICON_HEX}")
configure_file(resources/appIconSVG.h.in "${PROJECT_BINARY_DIR}/generated/appIconSVG.h" @ONLY)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/resources/padish.svg")

# The icons padish draws, such as the Settings pages', are compiled in as SVG text.
file(GLOB PADISH_ICON_FILES CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/resources/icons/*.svg")
set(PADISH_ICON_TEXTS "")
foreach(ICON_FILE IN LISTS PADISH_ICON_FILES)
    get_filename_component(ICON_NAME "${ICON_FILE}" NAME_WLE)
    string(TOUPPER "${ICON_NAME}" ICON_NAME)
    string(REPLACE "-" "_" ICON_NAME "${ICON_NAME}")
    file(READ "${ICON_FILE}" ICON_HEX HEX)
    string(REGEX REPLACE "([0-9a-f][0-9a-f])" "\\\\x\\1" ICON_ESCAPED "${ICON_HEX}")
    string(APPEND PADISH_ICON_TEXTS "inline constexpr char ${ICON_NAME}_ICON_SVG[] = \"${ICON_ESCAPED}\";\n")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${ICON_FILE}")
endforeach()
configure_file(resources/builtInIcons.h.in "${PROJECT_BINARY_DIR}/generated/builtInIcons.h" @ONLY)

# The About box shows the version, LICENSE's copyright line, and LICENSE followed by THIRD_PARTY_NOTICES.md, compiled
# in as escaped bytes.
file(STRINGS "${PROJECT_SOURCE_DIR}/LICENSE" PADISH_COPYRIGHT REGEX "^Copyright " LIMIT_COUNT 1)
string(HEX "${PADISH_COPYRIGHT}" PADISH_COPYRIGHT_HEX)
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "\\\\x\\1" PADISH_COPYRIGHT_ESCAPED "${PADISH_COPYRIGHT_HEX}")
file(READ "${PROJECT_SOURCE_DIR}/LICENSE" PADISH_LICENSE_HEX HEX)
file(READ "${PROJECT_SOURCE_DIR}/THIRD_PARTY_NOTICES.md" PADISH_NOTICES_HEX HEX)
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "\\\\x\\1" PADISH_LICENCES_ESCAPED
    "${PADISH_LICENSE_HEX}0a${PADISH_NOTICES_HEX}"
)
configure_file(resources/about.h.in "${PROJECT_BINARY_DIR}/generated/about.h" @ONLY)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${PROJECT_SOURCE_DIR}/LICENSE"
    "${PROJECT_SOURCE_DIR}/THIRD_PARTY_NOTICES.md"
)

# Finder's Get Info shows it, with the sign the About box also puts in place of (c).
string(REPLACE "(c)" "©" PADISH_BUNDLE_COPYRIGHT "${PADISH_COPYRIGHT}")
set_target_properties(padish PROPERTIES MACOSX_BUNDLE_COPYRIGHT "${PADISH_BUNDLE_COPYRIGHT}")

# Windows takes the exe's icon, version details and manifest from its resources.
if(WIN32)
    configure_file(resources/windows/padish.rc.in "${PROJECT_BINARY_DIR}/generated/padish.rc" @ONLY)
    target_sources(padish PRIVATE "${PROJECT_BINARY_DIR}/generated/padish.rc")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/resources/windows/padish.ico")

    # Windows looks for Velopack's DLL beside the exe first, by the name its import library gives, which isn't the
    # name of the file in Velopack's release.
    if(PADISH_UPDATER)
        add_custom_command(TARGET padish POST_BUILD
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different
                "$<TARGET_FILE:velopack>" "$<TARGET_FILE_DIR:padish>/velopack_libc.dll"
        )
    endif()

    # A 32-bit build gets 4 GB of address space on 64-bit Windows instead of 2 GB.
    if(CMAKE_SIZEOF_VOID_P EQUAL 4)
        target_link_options(padish PRIVATE -Wl,--large-address-aware)
    endif()
endif()

target_include_directories(padish PRIVATE "${PROJECT_BINARY_DIR}/generated")

#-----------------------------------------------------------------------------------------------------------------------
# Tests
#-----------------------------------------------------------------------------------------------------------------------

if(PADISH_BUILD_TESTS)
    enable_testing()

    add_executable(padishTests
        tests/main.cpp
        tests/engines/editorSettings.cpp
        tests/engines/encoding.cpp
        tests/engines/language.cpp
        tests/engines/lineEnding.cpp
        tests/engines/modeline.cpp
        tests/engines/search.cpp
        tests/engines/textDiff.cpp
        tests/engines/theme.cpp
        tests/managers/document.cpp
        tests/managers/session.cpp
        tests/managers/settings.cpp
        tests/managers/theme.cpp
        tests/managers/update.cpp
        tests/resource-access/file.cpp
        tests/resource-access/settings.cpp
        tests/resource-access/update.cpp
        tests/utils/url.cpp
    )
    target_link_libraries(padishTests PRIVATE padishCore doctest::doctest)
    target_include_directories(padishTests PRIVATE "${PROJECT_SOURCE_DIR}/tests" "${PROJECT_BINARY_DIR}/generated")
    padish_configure_target(padishTests)

    add_test(NAME padishTests COMMAND padishTests)
endif()

#-----------------------------------------------------------------------------------------------------------------------
