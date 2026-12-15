add_executable(tcmab-loader
    main.cpp
    AutorunCommand.cpp
    PathValidation.cpp
)

target_include_directories(tcmab-loader PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(tcmab-loader PRIVATE dbghelp)

if(MSVC)
    target_compile_options(tcmab-loader PRIVATE ${TCMAB_WARNING_FLAGS})
endif()

set_target_properties(tcmab-loader PROPERTIES
    OUTPUT_NAME "tcmab-loader"
)
