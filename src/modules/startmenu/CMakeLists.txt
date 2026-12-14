add_library(copysab_startmenu STATIC
    StartMenuModule.cpp
    IconCache.cpp
    JumpListProvider.cpp
    PowerActions.cpp
    SearchProvider.cpp
    StartMenuInterception.cpp
    StartMenuInterceptionState.cpp
    StartMenuWindow.cpp
    StartMenuWindowLayout.cpp
)

target_include_directories(copysab_startmenu PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_include_directories(copysab_startmenu PRIVATE
    ${CMAKE_SOURCE_DIR}/src/core
)

target_link_libraries(copysab_startmenu PUBLIC
    shell32
    ole32
    user32
    advapi32
    powrprof
    copysab_hooking
)

if(MSVC)
    target_compile_options(copysab_startmenu PRIVATE ${COPYSAB_WARNING_FLAGS})
endif()
