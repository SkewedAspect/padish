#-----------------------------------------------------------------------------------------------------------------------
# Windows XP: mingw-lite GCC, i686, msvcrt
#-----------------------------------------------------------------------------------------------------------------------

set(PADISH_CROSS_ROOT /opt/mingw-xp)
set(PADISH_CROSS_TRIPLE i686-w64-mingw32)
set(PADISH_CROSS_PROCESSOR i686)
set(PADISH_CROSS_COMPILER gcc)

# Vista, not XP: wxWidgets 3.2 is built against Vista's headers and checks the Windows version before using anything
# newer than XP. A post-XP API that padish imports directly only shows up when the exe fails to load on the XP guest.
set(PADISH_WIN32_WINNT 0x0600)

include(${CMAKE_CURRENT_LIST_DIR}/windows.cmake)

#-----------------------------------------------------------------------------------------------------------------------
