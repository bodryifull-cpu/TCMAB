add_executable(copysab-loader
    main.cpp
    PathValidation.cpp
)

target_include_directories(copysab-loader PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(copysab-loader PRIVATE dbghelp)

if(MSVC)
    target_compile_options(copysab-loader PRIVATE ${COPYSAB_WARNING_FLAGS})
endif()

set_target_properties(copysab-loader PROPERTIES
    OUTPUT_NAME "copysab-loader"
)
