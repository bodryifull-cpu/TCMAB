add_executable(tcmab_tests
    test_main.cpp
    pattern_scanner_tests.cpp
    symbol_resolver_tests.cpp
    hook_engine_tests.cpp
    explorer_registry_tests.cpp
    ../core/Logger.cpp
)

target_sources(tcmab_tests PRIVATE
    config_manager_tests.cpp
    loader_tests.cpp
    updater_tests.cpp
    security_fixes_tests.cpp
    ../loader/AutorunCommand.cpp
    ../loader/PathValidation.cpp
)

target_include_directories(tcmab_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/src/loader
)

target_link_libraries(tcmab_tests PRIVATE
    gtest_main
    tcmab_hooking
    tcmab_explorer
    tcmab_updater
    tcmab_core
)

include(GoogleTest)
gtest_discover_tests(tcmab_tests)

if(MSVC)
    target_compile_options(tcmab_tests PRIVATE ${TCMAB_WARNING_FLAGS})
endif()
