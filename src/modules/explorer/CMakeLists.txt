add_library(tcmab_explorer STATIC
    ExplorerModule.cpp
    ContextMenuHooks.cpp
)

target_include_directories(tcmab_explorer PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/src/core
)

target_link_libraries(tcmab_explorer PUBLIC
    advapi32
)

if(MSVC)
    target_compile_options(tcmab_explorer PRIVATE ${TCMAB_WARNING_FLAGS})
endif()
