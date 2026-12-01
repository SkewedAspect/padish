#-----------------------------------------------------------------------------------------------------------------------
# Windows cross compiling
#
# Included by each target's toolchain file after it sets PADISH_CROSS_ROOT, PADISH_CROSS_TRIPLE,
# PADISH_CROSS_PROCESSOR and PADISH_CROSS_COMPILER (gcc or clang), and PADISH_WIN32_WINNT for targets older than
# Windows 10.
#-----------------------------------------------------------------------------------------------------------------------

set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR ${PADISH_CROSS_PROCESSOR})

if(PADISH_CROSS_COMPILER STREQUAL "gcc")
    set(CMAKE_C_COMPILER ${PADISH_CROSS_ROOT}/bin/${PADISH_CROSS_TRIPLE}-gcc)
    set(CMAKE_CXX_COMPILER ${PADISH_CROSS_ROOT}/bin/${PADISH_CROSS_TRIPLE}-g++)
else()
    set(CMAKE_C_COMPILER ${PADISH_CROSS_ROOT}/bin/${PADISH_CROSS_TRIPLE}-clang)
    set(CMAKE_CXX_COMPILER ${PADISH_CROSS_ROOT}/bin/${PADISH_CROSS_TRIPLE}-clang++)
endif()
set(CMAKE_RC_COMPILER ${PADISH_CROSS_ROOT}/bin/${PADISH_CROSS_TRIPLE}-windres)

# The mingw-w64 headers default to the Windows 10 API level.
if(DEFINED PADISH_WIN32_WINNT)
    set(CMAKE_C_FLAGS_INIT -D_WIN32_WINNT=${PADISH_WIN32_WINNT})
    set(CMAKE_CXX_FLAGS_INIT -D_WIN32_WINNT=${PADISH_WIN32_WINNT})
endif()

# The compiler's runtime libraries are linked in, so an exe runs without DLLs beside it.
set(CMAKE_EXE_LINKER_FLAGS_INIT -static)

set(CMAKE_FIND_ROOT_PATH ${PADISH_CROSS_ROOT})
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)

#-----------------------------------------------------------------------------------------------------------------------
