# Pacific Rim - static recompilation (ReXGlue) with a native Vulkan renderer.
#
# Inputs the build needs from YOUR copy of the game (see docs/building.md):
#   work/game/   the extracted Pacific Rim package (default.xex, pac/, ...)
# The recompiled code (generated/default/) and the shader cache
# (generated/shader_cache.cpp) are produced from it at build time and are
# never checked in.

cmake_minimum_required(VERSION 3.25)
project(pacificrim LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# No build-machine paths in the binaries (__FILE__ in log lines, debug
# info): the source tree and whatever sits beside it (the SDK mirror on
# Linux) are spelled relative.
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    get_filename_component(PR_PARENT_DIR "${CMAKE_CURRENT_SOURCE_DIR}" DIRECTORY)
    add_compile_options("-ffile-prefix-map=${CMAKE_CURRENT_SOURCE_DIR}=."
                        "-ffile-prefix-map=${PR_PARENT_DIR}=..")
endif()

# ReXGlue SDK boilerplate (written by `rexglue init`): finds the SDK, runs
# codegen on pacificrim_manifest.toml, defines rexglue_setup_target().
# It only lists the recompiled sources that exist when configuring, so on a
# fresh tree codegen is run here first (needs work/game/default.xex; a few
# seconds).
set(PR_HOST_REXGLUE "" CACHE FILEPATH "Host rexglue executable for cross builds")
if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/generated/default/sources.cmake"
   AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/work/game/default.xex")
    find_package(rexglue QUIET CONFIG)
    set(PR_REXGLUE_EXE "${PR_HOST_REXGLUE}")
    if(NOT PR_REXGLUE_EXE AND TARGET rex::rexglue)
        foreach(prop IMPORTED_LOCATION IMPORTED_LOCATION_RELEASE IMPORTED_LOCATION_RELWITHDEBINFO
                     IMPORTED_LOCATION_NOCONFIG IMPORTED_LOCATION_DEBUG)
            get_target_property(candidate rex::rexglue ${prop})
            if(candidate AND EXISTS "${candidate}")
                set(PR_REXGLUE_EXE "${candidate}")
                break()
            endif()
        endforeach()
    endif()
    if(NOT PR_REXGLUE_EXE AND rexglue_DIR)
        find_program(PR_REXGLUE_EXE NAMES rexglue PATHS "${rexglue_DIR}/../../../bin" NO_DEFAULT_PATH)
    endif()
    if(PR_REXGLUE_EXE)
        message(STATUS "First configure: generating the recompiled code with ${PR_REXGLUE_EXE}")
        execute_process(COMMAND "${PR_REXGLUE_EXE}" codegen pacificrim_manifest.toml
                        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
                        RESULT_VARIABLE pr_codegen_result)
        if(NOT pr_codegen_result EQUAL 0)
            message(FATAL_ERROR "rexglue codegen failed (${pr_codegen_result})")
        endif()
    endif()
endif()
include(generated/rexglue.cmake)
# Cross builds (Android): code generation runs on the build machine, so the
# codegen step uses the host SDK's rexglue (PR_HOST_REXGLUE) instead of the
# target package's.
if(PR_HOST_REXGLUE AND TARGET rex::rexglue)
    foreach(cfg "" _RELEASE _RELWITHDEBINFO _DEBUG _NOCONFIG)
        set_target_properties(rex::rexglue PROPERTIES IMPORTED_LOCATION${cfg} "${PR_HOST_REXGLUE}")
    endforeach()
endif()

# The native renderer (built-in GPU service, Vulkan, settings overlay) is the
# game's renderer. OFF builds against the SDK's own xenos GPU plugin instead
# (development comparisons only; Android has only the native renderer).
option(PR_NATIVE "Built-in GPU service, native renderer, overlay" ON)
if(ANDROID)
    set(PR_NATIVE ON CACHE BOOL "" FORCE)
endif()

# Sources
set(PACIFICRIM_SOURCES
    src/main.cpp
    src/crash_log.cpp
    src/pr_input.cpp
    src/pr_hooks.cpp
    src/pr_hash.cpp
)

if(PR_NATIVE)
    list(APPEND PACIFICRIM_SOURCES
        src/pr_gpu.cpp
        src/pr_gpu_driver.cpp
        src/pr_native_render.cpp
        src/pr_native_present.cpp
        src/pr_host_window.cpp
        src/pr_overlay.cpp
        src/pr_keyboard.cpp
        src/pr_touch.cpp
        src/pr_gamma_dump.cpp
        src/pr_shader_dump.cpp
        src/pr_texture_dump.cpp
        src/pr_perf.cpp
        src/pr_stubs.cpp
        tools/replayer/capture_format.cpp
        tools/replayer/texture_decode.cpp
        tools/replayer/shader_library.cpp
        tools/replayer/vk_backend.cpp
        generated/shader_cache.cpp)
    # the renderer's input hooks (keyboard, overlay, scripted pads) replace pr_input.cpp
    list(REMOVE_ITEM PACIFICRIM_SOURCES src/pr_input.cpp)

    # -----------------------------------------------------------------------
    # Game input
    # -----------------------------------------------------------------------
    set(PR_GAME_DIR "${CMAKE_CURRENT_SOURCE_DIR}/work/game" CACHE PATH
        "Extracted Pacific Rim package: default.xex, pac/")
    if(NOT EXISTS "${PR_GAME_DIR}/default.xex")
        message(FATAL_ERROR
            "Game files not found: ${PR_GAME_DIR}/default.xex\n"
            "Put your own copy of the game in work/ first - see docs/building.md "
            "(tools/pac/stfs_extract.py --work work <game package>).")
    endif()

    # -----------------------------------------------------------------------
    # Shader cache: the game's shaders translated to SPIR-V by the Pacific Rim
    # fork of XenosRecomp (tools/shaders/build_shader_cache.py).
    # -----------------------------------------------------------------------
    set(PR_XENOSRECOMP "" CACHE FILEPATH
        "XenosRecomp executable built from thirdparty/XenosRecomp (see docs/building.md)")
    set(PR_SHADER_CPUS "0" CACHE STRING
        "Linux: cores XenosRecomp may use (0 = all; 3 for machines with little memory)")
    set(PR_SHADER_CACHE "${CMAKE_CURRENT_SOURCE_DIR}/generated/shader_cache.cpp")
    if(NOT PR_XENOSRECOMP)
        find_program(PR_XENOSRECOMP_FOUND NAMES XenosRecomp
            PATHS "${CMAKE_CURRENT_SOURCE_DIR}/thirdparty/XenosRecomp/build/XenosRecomp"
                  "${CMAKE_CURRENT_SOURCE_DIR}/thirdparty/XenosRecomp/build/XenosRecomp/Release"
            NO_DEFAULT_PATH)
        if(PR_XENOSRECOMP_FOUND)
            set(PR_XENOSRECOMP "${PR_XENOSRECOMP_FOUND}")
        endif()
    endif()
    find_package(Python3 COMPONENTS Interpreter QUIET)
    if(EXISTS "${PR_SHADER_CACHE}")
        message(STATUS "Shader cache: using ${PR_SHADER_CACHE} (delete it to regenerate)")
    elseif(PR_XENOSRECOMP AND Python3_Interpreter_FOUND)
        add_custom_command(
            OUTPUT "${PR_SHADER_CACHE}"
            COMMAND "${Python3_EXECUTABLE}" tools/shaders/build_shader_cache.py
                    --game "${PR_GAME_DIR}" --xenosrecomp "${PR_XENOSRECOMP}"
                    --out "${PR_SHADER_CACHE}" --cpus "${PR_SHADER_CPUS}"
            DEPENDS tools/shaders/build_shader_cache.py tools/pac/extract_shaders.py
                    tools/pac/yukes_bpe.py "${PR_XENOSRECOMP}"
            WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
            COMMENT "Translating the game's shaders (generated/shader_cache.cpp)"
            VERBATIM)
        message(STATUS "Shader cache: generated with ${PR_XENOSRECOMP}")
    else()
        message(FATAL_ERROR
            "No shader cache and no XenosRecomp: build the Pacific Rim fork of "
            "XenosRecomp (tools/shaders/setup_xenosrecomp.py) or pass "
            "-DPR_XENOSRECOMP=<path to XenosRecomp executable>; Python 3 must be "
            "installed. See docs/building.md.")
    endif()

    # -----------------------------------------------------------------------
    # Third-party libraries, downloaded by the build (none are kept in this
    # repository): the Vulkan headers and loader, and the two libraries that
    # read the shader cache - zstd (decompression) and smol-v (SPIR-V
    # decoding), at the commits XenosRecomp pins. To build offline, point
    # FETCHCONTENT_SOURCE_DIR_<NAME> at local checkouts of the same commits.
    # -----------------------------------------------------------------------
    include(FetchContent)
    set(VULKAN_HEADERS_ENABLE_MODULE OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(VulkanHeaders
        GIT_REPOSITORY https://github.com/KhronosGroup/Vulkan-Headers
        GIT_TAG v1.3.296)
    FetchContent_Declare(volk
        GIT_REPOSITORY https://github.com/zeux/volk
        GIT_TAG 1.3.295)
    # Sources only: SOURCE_SUBDIR names a folder without a CMakeLists.txt, so
    # nothing of their own build is added.
    FetchContent_Declare(zstd
        GIT_REPOSITORY https://github.com/facebook/zstd
        GIT_TAG f7a8bb1263448e5028aceeba606a08fe3809550f  # v1.5.7
        SOURCE_SUBDIR sources-only)
    FetchContent_Declare(smolv
        GIT_REPOSITORY https://github.com/aras-p/smol-v
        GIT_TAG 9dd54c379ac29fa148cb1b829bb939ba7381d8f4
        SOURCE_SUBDIR sources-only)
    FetchContent_MakeAvailable(VulkanHeaders volk zstd smolv)
    target_include_directories(volk PUBLIC "${vulkanheaders_SOURCE_DIR}/include")
    if(WIN32)
        target_compile_definitions(volk PUBLIC VK_USE_PLATFORM_WIN32_KHR)
    elseif(ANDROID)
        target_compile_definitions(volk PUBLIC VK_USE_PLATFORM_ANDROID_KHR)
    endif()
    file(GLOB PR_ZSTD_DEC_SOURCES
        "${zstd_SOURCE_DIR}/lib/common/*.c"
        "${zstd_SOURCE_DIR}/lib/decompress/*.c")
    add_library(pr_zstd_dec STATIC ${PR_ZSTD_DEC_SOURCES})
    target_include_directories(pr_zstd_dec PUBLIC "${zstd_SOURCE_DIR}/lib")
    target_compile_definitions(pr_zstd_dec PRIVATE ZSTD_DISABLE_ASM)
    add_library(pr_smolv STATIC "${smolv_SOURCE_DIR}/source/smolv.cpp")
    target_include_directories(pr_smolv PUBLIC "${smolv_SOURCE_DIR}/source")
endif()

# Android, optional custom GPU driver (launcher: "Graphics driver"). Three
# libraries that only load when a player has chosen a driver file: the game
# dlopens libadrenotools.so then, which loads the two hooks. Not linked to
# the game, so with the system driver none of this code runs.
if(ANDROID)
    FetchContent_Declare(adrenotools
        GIT_REPOSITORY https://github.com/bylaws/libadrenotools
        GIT_TAG 8fae8ce254dfc1344527e05301e43f37dea2df80
        GIT_SUBMODULES lib/linkernsbypass
        SOURCE_SUBDIR sources-only)
    FetchContent_MakeAvailable(adrenotools)
    set(PR_LNSB "${adrenotools_SOURCE_DIR}/lib/linkernsbypass")
    add_library(pr_linkernsbypass STATIC
        "${PR_LNSB}/android_linker_ns.cpp" "${PR_LNSB}/elf_soname_patcher.cpp")
    target_include_directories(pr_linkernsbypass PUBLIC "${PR_LNSB}")
    set_target_properties(pr_linkernsbypass PROPERTIES POSITION_INDEPENDENT_CODE ON)
    target_link_libraries(pr_linkernsbypass PUBLIC android dl)
    add_library(pr_adrenotools SHARED "${adrenotools_SOURCE_DIR}/src/driver.cpp")
    set_target_properties(pr_adrenotools PROPERTIES OUTPUT_NAME adrenotools)
    target_include_directories(pr_adrenotools PRIVATE
        "${adrenotools_SOURCE_DIR}/include" "${adrenotools_SOURCE_DIR}/src")
    target_link_libraries(pr_adrenotools PRIVATE pr_linkernsbypass log)
    add_library(pr_adrenotools_hook_impl SHARED "${adrenotools_SOURCE_DIR}/src/hook/hook_impl.cpp")
    set_target_properties(pr_adrenotools_hook_impl PROPERTIES OUTPUT_NAME hook_impl
                          CXX_VISIBILITY_PRESET hidden)
    target_include_directories(pr_adrenotools_hook_impl PRIVATE "${adrenotools_SOURCE_DIR}/include")
    target_link_libraries(pr_adrenotools_hook_impl PRIVATE pr_linkernsbypass log)
    add_library(pr_adrenotools_main_hook SHARED "${adrenotools_SOURCE_DIR}/src/hook/main_hook.c")
    set_target_properties(pr_adrenotools_main_hook PROPERTIES OUTPUT_NAME main_hook
                          C_VISIBILITY_PRESET hidden)
    target_link_options(pr_adrenotools_main_hook PRIVATE "LINKER:-z,global")
    target_link_libraries(pr_adrenotools_main_hook PRIVATE pr_adrenotools_hook_impl)
    foreach(lib pr_adrenotools pr_adrenotools_hook_impl pr_adrenotools_main_hook)
        target_link_options(${lib} PRIVATE "LINKER:-z,max-page-size=16384")
    endforeach()
endif()

if(WIN32)
    add_executable(pacificrim WIN32 ${PACIFICRIM_SOURCES})
elseif(ANDROID)
    # SDL's Java activity loads libmain.so and calls SDL_main in it (android/).
    add_library(pacificrim SHARED ${PACIFICRIM_SOURCES})
    set_target_properties(pacificrim PROPERTIES OUTPUT_NAME main)
else()
    add_executable(pacificrim ${PACIFICRIM_SOURCES})
endif()

rexglue_setup_target(pacificrim)
if(ANDROID)
    target_link_libraries(pacificrim PRIVATE android log)
    add_dependencies(pacificrim pr_adrenotools pr_adrenotools_main_hook)
endif()
if(PR_NATIVE)
    target_compile_definitions(pacificrim PRIVATE PR_NATIVE=1)
    target_include_directories(pacificrim PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/tools/replayer" "${CMAKE_CURRENT_SOURCE_DIR}/src")
    target_link_libraries(pacificrim PRIVATE volk pr_zstd_dec pr_smolv)
endif()

# The executable's own icon (Explorer, taskbar): a resource script compiled
# with llvm-rc (or rc.exe) when one is around; the window icon is embedded
# in code either way (src/pr_icon.h, both from tools/release/make_icon.py).
if(WIN32)
    find_program(PR_RC_COMPILER NAMES llvm-rc rc)
    if(PR_RC_COMPILER)
        set(CMAKE_RC_COMPILER "${PR_RC_COMPILER}")
        enable_language(RC)
        target_sources(pacificrim PRIVATE src/pacificrim.rc)
    endif()
endif()

if(WIN32)
    # A linker map resolves the module+offset stacks of the crash log
    # (crash_stack.txt) to recompiled functions (sub_XXXXXXXX).
    target_link_options(pacificrim PRIVATE "LINKER:/MAP:${CMAKE_BINARY_DIR}/pacificrim.map")
endif()
