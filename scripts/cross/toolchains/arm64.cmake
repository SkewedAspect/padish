#-----------------------------------------------------------------------------------------------------------------------
# Windows 11 ARM: llvm-mingw, ARM64, UCRT
#-----------------------------------------------------------------------------------------------------------------------

set(PADISH_CROSS_ROOT /opt/llvm-mingw)
set(PADISH_CROSS_TRIPLE aarch64-w64-mingw32)
set(PADISH_CROSS_PROCESSOR aarch64)
set(PADISH_CROSS_COMPILER clang)

include(${CMAKE_CURRENT_LIST_DIR}/windows.cmake)

#-----------------------------------------------------------------------------------------------------------------------
