cmake_minimum_required(VERSION 3.20)

# Version
set(APP_VERSION "1.0.0")
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/version.json")
    file(READ "${CMAKE_CURRENT_SOURCE_DIR}/version.json" _VJ)
    string(REGEX MATCH "\"version\"[ \t]*:[ \t]*\"([^\"]+)\"" _ "${_VJ}")
    if(CMAKE_MATCH_1)
        set(APP_VERSION "${CMAKE_MATCH_1}")
    endif()
endif()

# Svn.frame - a tiny, from-scratch, terminal-first Windows live wallpaper app.
project(Svn.frame VERSION ${APP_VERSION} DESCRIPTION "Tiny terminal live-wallpaper for Windows" LANGUAGES CXX RC)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT WIN32)
    message(FATAL_ERROR "Svn.frame targets Windows only.")
endif()

add_executable(Svn.frame WIN32
    src/main.cpp
    src/term.cpp
    src/app.cpp
    src/engine.cpp
    src/settings.cpp
    src/hardware.cpp
    src/update.cpp
    src/library.cpp
    src/tray.cpp
    resources/app.rc)

target_include_directories(Svn.frame PRIVATE src resources)
target_compile_definitions(Svn.frame PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX SEVEN_VERSION="${APP_VERSION}")

if(MSVC)
    target_compile_options(Svn.frame PRIVATE /W3 /utf-8 /EHsc /GS /guard:cf /O2 /Zc:inline)
    target_link_options(Svn.frame PRIVATE /MANIFEST:NO $<$<CONFIG:Release>:/LTCG /OPT:REF /OPT:ICF /DYNAMICBASE /NXCOMPAT /HIGHENTROPYVA /GUARD:CF>)
    find_program(CMAKE_MT NAMES mt)
    if(CMAKE_MT)
        add_custom_command(TARGET Svn.frame POST_BUILD
            COMMAND "${CMAKE_MT}" -nologo -manifest "${CMAKE_SOURCE_DIR}/resources/app.manifest" -outputresource:$<TARGET_FILE_NAME:Svn.frame>$<SEMICOLON>1
            WORKING_DIRECTORY $<TARGET_FILE_DIR:Svn.frame> VERBATIM)
    endif()
endif()

# Only what we actually use. No WinHTTP, no networking, no extra libs.
target_link_libraries(Svn.frame PRIVATE ole32 mf mfplat mfuuid shlwapi shell32 user32 gdi32 dxgi d3d11 comdlg32 advapi32 winhttp)


# Terminal interactive installer
add_executable(Svn.frame-Installer
    installer/installer_main.cpp
    installer/installer.rc)

target_compile_definitions(Svn.frame-Installer PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX SEVEN_VERSION="${APP_VERSION}")

if(MSVC)
    target_compile_options(Svn.frame-Installer PRIVATE /W3 /utf-8 /EHsc /GS /guard:cf /O2 /Zc:inline)
    target_link_options(Svn.frame-Installer PRIVATE /MANIFEST:NO $<$<CONFIG:Release>:/LTCG /OPT:REF /OPT:ICF /DYNAMICBASE /NXCOMPAT /HIGHENTROPYVA /GUARD:CF>)
    if(CMAKE_MT)
        add_custom_command(TARGET Svn.frame-Installer POST_BUILD
            COMMAND "${CMAKE_MT}" -nologo -manifest "${CMAKE_SOURCE_DIR}/resources/app.manifest" -outputresource:$<TARGET_FILE_NAME:Svn.frame-Installer>$<SEMICOLON>1
            WORKING_DIRECTORY $<TARGET_FILE_DIR:Svn.frame-Installer> VERBATIM)
    endif()
endif()

target_link_libraries(Svn.frame-Installer PRIVATE winhttp shell32 ole32 shlwapi advapi32 user32)