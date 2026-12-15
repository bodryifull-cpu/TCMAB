add_library(tcmab_core STATIC
    ConfigManager.cpp
)

target_include_directories(tcmab_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

if(MSVC)
    target_compile_options(tcmab_core PRIVATE ${TCMAB_WARNING_FLAGS})
endif()

add_library(TCMAB SHARED
    dllmain.cpp
    TCMAB.cpp
    Loader.cpp
    Injector.cpp
    PipeServer.cpp
    Watchdog.cpp
    Logger.cpp
    TCMAB.def
)

set_target_properties(TCMAB PROPERTIES
    OUTPUT_NAME TCMAB
)

target_include_directories(TCMAB PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/src/modules/explorer
)

target_link_libraries(TCMAB PRIVATE
    tcmab_core
    tcmab_explorer
    kernel32
    user32
    advapi32
    dbghelp
)

if(MSVC)
    target_compile_options(TCMAB PRIVATE ${TCMAB_WARNING_FLAGS})
endif()
