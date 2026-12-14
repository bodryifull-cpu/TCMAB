cmake_minimum_required(VERSION 3.24)

project(CopySAB
    VERSION 0.1.0
    DESCRIPTION "Windows 11/10 customization utility (classic taskbar, start menu, explorer)"
    LANGUAGES CXX C
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_compile_definitions(
    UNICODE
    _UNICODE
)

option(COPYSAB_BUILD_TESTS "Build CopySAB unit tests" ON)

if(MSVC)
    set(COPYSAB_WARNING_FLAGS /W4 /WX)
    # Static CRT: the DLL must not depend on whatever MSVCP140 happens to
    # resolve inside explorer.exe (e.g. an outdated Office VFS copy).
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

include(FetchContent)

FetchContent_Declare(
    minhook
    GIT_REPOSITORY https://github.com/TsudaKageyu/minhook.git
    GIT_TAG        v1.3.3
)

# MinHook v1.3.3 ships no CMakeLists.txt, so define the target ourselves.
FetchContent_GetProperties(minhook)
if(NOT minhook_POPULATED)
    FetchContent_Populate(minhook)
endif()
add_library(minhook STATIC
    ${minhook_SOURCE_DIR}/src/buffer.c
    ${minhook_SOURCE_DIR}/src/hook.c
    ${minhook_SOURCE_DIR}/src/trampoline.c
    ${minhook_SOURCE_DIR}/src/hde/hde32.c
    ${minhook_SOURCE_DIR}/src/hde/hde64.c
)
target_include_directories(minhook PUBLIC ${minhook_SOURCE_DIR}/include)

if(COPYSAB_BUILD_TESTS)
    FetchContent_Declare(
        googletest
        GIT_REPOSITORY https://github.com/google/googletest.git
        GIT_TAG        v1.15.2
    )

    FetchContent_MakeAvailable(googletest)

    enable_testing()
endif()

add_subdirectory(src/hooking)
add_subdirectory(src/core)
add_subdirectory(src/updater)
add_subdirectory(src/modules/taskbar)
add_subdirectory(src/modules/startmenu)
add_subdirectory(src/modules/explorer)
add_subdirectory(src/loader)

if(COPYSAB_BUILD_TESTS)
    add_subdirectory(src/tests)
endif()
