# The launcher: PacificRecompiled.exe (Windows) / pacificrim-setup (Linux,
# setup only; start.sh starts the game). Sets the game up from the
# player's own files, then starts it. Standalone - no ReXGlue dependency:
#   cmake -S tools/launcher -B tools/launcher/build -G Ninja && cmake --build tools/launcher/build
cmake_minimum_required(VERSION 3.25)
project(pacific_launcher LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(PR_LAUNCHER_SOURCES stfs.cpp install.cpp)
if(WIN32)
    add_executable(pacific_launcher WIN32 ${PR_LAUNCHER_SOURCES} launcher_win.cpp)
    set_target_properties(pacific_launcher PROPERTIES OUTPUT_NAME "PacificRecompiled")
    target_compile_definitions(pacific_launcher PRIVATE UNICODE _UNICODE NOMINMAX)
    target_link_libraries(pacific_launcher PRIVATE comctl32 ole32 shell32 user32 gdi32 uuid)
    find_program(PR_RC_COMPILER NAMES llvm-rc rc)
    if(PR_RC_COMPILER)
        set(CMAKE_RC_COMPILER "${PR_RC_COMPILER}")
        enable_language(RC)
        target_sources(pacific_launcher PRIVATE launcher.rc)
    endif()
else()
    add_executable(pacific_launcher ${PR_LAUNCHER_SOURCES} launcher_posix.cpp)
    set_target_properties(pacific_launcher PROPERTIES OUTPUT_NAME "pacificrim-setup")
endif()
