add_library(copysab_hooking STATIC
    HookEngine.cpp
    SymbolResolver.cpp
    PatternScanner.cpp
)

target_include_directories(copysab_hooking PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(copysab_hooking PUBLIC
    minhook
    dbghelp
)

if(MSVC)
    target_compile_options(copysab_hooking PRIVATE ${COPYSAB_WARNING_FLAGS})
endif()
