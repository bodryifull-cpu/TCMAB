add_library(tcmab_hooking STATIC
    HookEngine.cpp
    SymbolResolver.cpp
    PatternScanner.cpp
)

target_include_directories(tcmab_hooking PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(tcmab_hooking PUBLIC
    minhook
    dbghelp
)

if(MSVC)
    target_compile_options(tcmab_hooking PRIVATE ${TCMAB_WARNING_FLAGS})
endif()
