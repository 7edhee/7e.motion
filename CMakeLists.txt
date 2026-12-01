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

# 7e.motion - a tiny, from-scratch, terminal-first Windows live wallpaper app.
project(7e.motion VERSION ${APP_VERSION} DESCRIPTION "Tiny terminal live-wallpaper for Windows" LANGUAGES CXX RC)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT WIN32)
    message(FATAL_ERROR "7e.motion targets Windows only.")
endif()

add_executable(7e.motion WIN32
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

target_include_directories(7e.motion PRIVATE src resources)
target_compile_definitions(7e.motion PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX SEVEN_VERSION="${APP_VERSION}")

if(MSVC)
    target_compile_options(7e.motion PRIVATE /W3 /utf-8 /EHsc /GS /guard:cf /O2 /Zc:inline)
    target_link_options(7e.motion PRIVATE /MANIFEST:NO $<$<CONFIG:Release>:/LTCG /OPT:REF /OPT:ICF /DYNAMICBASE /NXCOMPAT /HIGHENTROPYVA /GUARD:CF>)
    find_program(CMAKE_MT NAMES mt)
    if(CMAKE_MT)
        add_custom_command(TARGET 7e.motion POST_BUILD
            COMMAND "${CMAKE_MT}" -nologo -manifest "${CMAKE_SOURCE_DIR}/resources/app.manifest" -outputresource:$<TARGET_FILE_NAME:7e.motion>$<SEMICOLON>1
            WORKING_DIRECTORY $<TARGET_FILE_DIR:7e.motion> VERBATIM)
    endif()
endif()

# Only what we actually use. No WinHTTP, no networking, no extra libs.
target_link_libraries(7e.motion PRIVATE ole32 mf mfplat mfuuid shlwapi shell32 user32 gdi32 dxgi d3d11 comdlg32 advapi32 winhttp)


# Terminal interactive installer
add_executable(7e.motion-Installer
    installer/installer_main.cpp
    installer/installer.rc)

target_compile_definitions(7e.motion-Installer PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX SEVEN_VERSION="${APP_VERSION}")

if(MSVC)
    target_compile_options(7e.motion-Installer PRIVATE /W3 /utf-8 /EHsc /GS /guard:cf /O2 /Zc:inline)
    target_link_options(7e.motion-Installer PRIVATE /MANIFEST:NO $<$<CONFIG:Release>:/LTCG /OPT:REF /OPT:ICF /DYNAMICBASE /NXCOMPAT /HIGHENTROPYVA /GUARD:CF>)
    if(CMAKE_MT)
        add_custom_command(TARGET 7e.motion-Installer POST_BUILD
            COMMAND "${CMAKE_MT}" -nologo -manifest "${CMAKE_SOURCE_DIR}/resources/app.manifest" -outputresource:$<TARGET_FILE_NAME:7e.motion-Installer>$<SEMICOLON>1
            WORKING_DIRECTORY $<TARGET_FILE_DIR:7e.motion-Installer> VERBATIM)
    endif()
endif()

target_link_libraries(7e.motion-Installer PRIVATE winhttp shell32 ole32 shlwapi advapi32 user32)