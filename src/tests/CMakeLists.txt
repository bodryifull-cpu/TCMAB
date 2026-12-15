add_executable(copysab_tests
    test_main.cpp
    pattern_scanner_tests.cpp
    symbol_resolver_tests.cpp
    hook_engine_tests.cpp
    explorer_registry_tests.cpp
    ../core/Logger.cpp
)

target_sources(copysab_tests PRIVATE
    config_manager_tests.cpp
    updater_tests.cpp
    security_fixes_tests.cpp
    ../loader/PathValidation.cpp
)

target_include_directories(copysab_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/src/loader
)

target_link_libraries(copysab_tests PRIVATE
    gtest_main
    copysab_hooking
    copysab_explorer
    copysab_updater
    copysab_core
)

include(GoogleTest)
gtest_discover_tests(copysab_tests)

if(MSVC)
    target_compile_options(copysab_tests PRIVATE ${COPYSAB_WARNING_FLAGS})
endif()
