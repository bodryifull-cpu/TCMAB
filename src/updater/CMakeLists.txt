add_library(copysab_updater STATIC
    VersionCompare.cpp
    UpdateManifest.cpp
    UpdateChecker.cpp
    UpdateDownloader.cpp
    Updater.cpp
    AuthenticodeVerifier.cpp
)

target_include_directories(copysab_updater PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/src/core
)

target_link_libraries(copysab_updater PUBLIC
    winhttp
    advapi32
    bcrypt
    wintrust
    crypt32
)

if(MSVC)
    target_compile_options(copysab_updater PRIVATE ${COPYSAB_WARNING_FLAGS})
endif()
