add_library(copysab_core STATIC
    ConfigManager.cpp
)

target_include_directories(copysab_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

if(MSVC)
    target_compile_options(copysab_core PRIVATE ${COPYSAB_WARNING_FLAGS})
endif()

add_library(CopySAB SHARED
    dllmain.cpp
    CopySAB.cpp
    Loader.cpp
    Injector.cpp
    PipeServer.cpp
    Watchdog.cpp
    Logger.cpp
    CopySAB.def
)

set_target_properties(CopySAB PROPERTIES
    OUTPUT_NAME CopySAB
)

target_include_directories(CopySAB PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/src/hooking
    ${CMAKE_SOURCE_DIR}/src/modules/taskbar
    ${CMAKE_SOURCE_DIR}/src/modules/explorer
    ${CMAKE_SOURCE_DIR}/src/modules/startmenu
)

target_link_libraries(CopySAB PRIVATE
    copysab_core
    copysab_hooking
    copysab_taskbar
    copysab_startmenu
    copysab_explorer
    kernel32
    user32
    advapi32
    dbghelp
)

if(MSVC)
    target_compile_options(CopySAB PRIVATE ${COPYSAB_WARNING_FLAGS})
endif()
