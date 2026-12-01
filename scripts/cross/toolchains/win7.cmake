#-----------------------------------------------------------------------------------------------------------------------
# Windows 7: mingw-lite GCC, x86_64, msvcrt
#-----------------------------------------------------------------------------------------------------------------------

set(PADISH_CROSS_ROOT /opt/mingw-win7)
set(PADISH_CROSS_TRIPLE x86_64-w64-mingw32)
set(PADISH_CROSS_PROCESSOR x86_64)
set(PADISH_CROSS_COMPILER gcc)
set(PADISH_WIN32_WINNT 0x0601)

include(${CMAKE_CURRENT_LIST_DIR}/windows.cmake)

#-----------------------------------------------------------------------------------------------------------------------
