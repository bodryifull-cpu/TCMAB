add_executable(copysab_tests
    test_main.cpp
    pattern_scanner_tests.cpp
    symbol_resolver_tests.cpp
    hook_engine_tests.cpp
    explorer_registry_tests.cpp
    taskbar_metrics_tests.cpp
    search_provider_tests.cpp
    jumplist_provider_tests.cpp
    power_actions_tests.cpp
    startmenu_interception_tests.cpp
    startmenu_layout_tests.cpp
    startmenu_module_tests.cpp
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
    copysab_taskbar
    copysab_startmenu
    copysab_updater
)

target_link_libraries(copysab_tests PRIVATE
    copysab_core
)

include(GoogleTest)
gtest_discover_tests(copysab_tests)

if(MSVC)
    target_compile_options(copysab_tests PRIVATE ${COPYSAB_WARNING_FLAGS})
endif()

# Standalone target for SearchProvider tests.
# The main copysab_tests target depends on copysab_startmenu, which is currently
# blocked by unrelated /W4 warnings in other startmenu sources.
add_executable(copysab_search_provider_tests
    search_provider_tests.cpp
)

target_include_directories(copysab_search_provider_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/src/modules/startmenu
)

target_sources(copysab_search_provider_tests PRIVATE
    ../modules/startmenu/SearchProvider.cpp
)

target_link_libraries(copysab_search_provider_tests PRIVATE
    gtest_main
    user32
    shell32
)

include(GoogleTest)
gtest_discover_tests(copysab_search_provider_tests)

if(MSVC)
    target_compile_options(copysab_search_provider_tests PRIVATE ${COPYSAB_WARNING_FLAGS})
endif()

# Standalone target for the StartMenuInterception state-machine tests.
# The main copysab_tests target is currently blocked by unrelated build errors
# in other test files, so this target lets us run our tests in isolation.
add_executable(copysab_startmenu_interception_tests
    startmenu_interception_tests.cpp
    ../modules/startmenu/StartMenuInterceptionState.cpp
)

target_include_directories(copysab_startmenu_interception_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/src/modules/startmenu
)

target_link_libraries(copysab_startmenu_interception_tests PRIVATE
    gtest_main
)

include(GoogleTest)
gtest_discover_tests(copysab_startmenu_interception_tests)

if(MSVC)
    target_compile_options(copysab_startmenu_interception_tests PRIVATE ${COPYSAB_WARNING_FLAGS})
endif()
