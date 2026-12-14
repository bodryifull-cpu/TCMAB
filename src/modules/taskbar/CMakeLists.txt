add_library(copysab_taskbar STATIC
    TaskbarModule.cpp
    TaskbarHookSpec.cpp
    TaskButtonHooks.cpp
    TaskbarMetrics.cpp
    TrayHooks.cpp
)

target_include_directories(copysab_taskbar PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_include_directories(copysab_taskbar PRIVATE
    ${CMAKE_SOURCE_DIR}/src/core
)

target_link_libraries(copysab_taskbar PUBLIC
    copysab_hooking
    user32
    advapi32
)

if(MSVC)
    target_compile_options(copysab_taskbar PRIVATE ${COPYSAB_WARNING_FLAGS})
endif()
