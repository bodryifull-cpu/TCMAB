add_library(tcmab_updater STATIC
    VersionCompare.cpp
    UpdateManifest.cpp
    UpdateChecker.cpp
    UpdateDownloader.cpp
    Updater.cpp
    AuthenticodeVerifier.cpp
)

target_include_directories(tcmab_updater PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/src/core
)

target_link_libraries(tcmab_updater PUBLIC
    winhttp
    advapi32
    bcrypt
    wintrust
    crypt32
)

if(MSVC)
    target_compile_options(tcmab_updater PRIVATE ${TCMAB_WARNING_FLAGS})
endif()
