add_library(copysab_explorer STATIC
    ExplorerModule.cpp
    ContextMenuHooks.cpp
    RibbonHooks.cpp
)

target_include_directories(copysab_explorer PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/src/hooking
    ${CMAKE_SOURCE_DIR}/src/core
)

target_link_libraries(copysab_explorer PUBLIC
    copysab_hooking
    advapi32
)

if(MSVC)
    target_compile_options(copysab_explorer PRIVATE ${COPYSAB_WARNING_FLAGS})
endif()
