cmake_minimum_required(VERSION 3.25)

file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" KSO_VERSION LIMIT_COUNT 1)
if(NOT KSO_VERSION MATCHES "^[0-9]+\\.[0-9]+\\.[0-9]+$")
    message(FATAL_ERROR "VERSION must contain a semantic version such as 1.0.0.")
endif()

project(KeepScreenOn VERSION "${KSO_VERSION}" LANGUAGES C)

if(NOT WIN32)
    message(FATAL_ERROR "KeepScreenOn builds native Windows PE executables only.")
endif()
if(NOT CMAKE_C_COMPILER_ID STREQUAL "Clang")
    message(FATAL_ERROR "Use clang-cl as the C compiler. Other compilers are not verified for the CRT-free images.")
endif()

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_C_FLAGS_DEBUG "/clang:-Oz /GS- /Zl /W4 /WX")
set(CMAKE_C_FLAGS_RELEASE "/clang:-Oz /GS- /Zl /W4 /WX")
set(CMAKE_C_FLAGS_RELWITHDEBINFO "/clang:-Oz /GS- /Zl /W4 /WX")
set(CMAKE_C_FLAGS_MINSIZEREL "/clang:-Oz /GS- /Zl /W4 /WX")

option(KSO_SKIP_LITE_WORKING_SET_TRIM "Omit Lite's one-time working-set trim" OFF)
option(KSO_BUILD_RESTORE_TEST "Build the isolated restore-failure test executable" OFF)
option(KSO_BUILD_LITE "Build the Lite edition" ON)
option(KSO_BUILD_FULL "Build the Full edition" ON)
set(KSO_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/release" CACHE PATH "Directory for release executables")
set(KSO_RESTORE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/restore-test" CACHE PATH "Directory for the restore-test executable")
if(NOT KSO_BUILD_LITE AND NOT KSO_BUILD_FULL)
    message(FATAL_ERROR "At least one edition must be enabled.")
endif()
if(KSO_BUILD_RESTORE_TEST AND NOT KSO_BUILD_FULL)
    message(FATAL_ERROR "The restore-retry test requires KSO_BUILD_FULL=ON.")
endif()

set(KSO_WINDOWS_KITS_ROOT "" CACHE PATH "Windows Kits 10 installation directory")
if(NOT KSO_WINDOWS_KITS_ROOT)
    set(_kso_sdk_candidates
        "$ENV{ProgramFiles}/Windows Kits/10"
        "C:/Program Files (x86)/Windows Kits/10"
        "C:/Program Files/Windows Kits/10")
    foreach(_candidate IN LISTS _kso_sdk_candidates)
        if(EXISTS "${_candidate}/Include")
            set(KSO_WINDOWS_KITS_ROOT "${_candidate}")
            break()
        endif()
    endforeach()
endif()
if(NOT KSO_WINDOWS_KITS_ROOT OR NOT EXISTS "${KSO_WINDOWS_KITS_ROOT}/Include")
    message(FATAL_ERROR "Windows SDK not found. Set KSO_WINDOWS_KITS_ROOT to the Windows Kits/10 directory.")
endif()

file(GLOB _kso_sdk_include_entries LIST_DIRECTORIES TRUE "${KSO_WINDOWS_KITS_ROOT}/Include/*")
set(_kso_sdk_versions "")
foreach(_entry IN LISTS _kso_sdk_include_entries)
    get_filename_component(_version "${_entry}" NAME)
    if(_version MATCHES "^[0-9]+\\.[0-9]+\\.[0-9]+\\.[0-9]+$")
        list(APPEND _kso_sdk_versions "${_version}")
    endif()
endforeach()
if(NOT _kso_sdk_versions)
    message(FATAL_ERROR "No versioned Windows SDK headers found under ${KSO_WINDOWS_KITS_ROOT}/Include.")
endif()
list(SORT _kso_sdk_versions COMPARE NATURAL ORDER DESCENDING)
list(GET _kso_sdk_versions 0 KSO_WINDOWS_SDK_VERSION)
set(KSO_WINDOWS_SDK_INCLUDE "${KSO_WINDOWS_KITS_ROOT}/Include/${KSO_WINDOWS_SDK_VERSION}")
set(KSO_WINDOWS_SDK_LIB "${KSO_WINDOWS_KITS_ROOT}/Lib/${KSO_WINDOWS_SDK_VERSION}/um")

foreach(_required_dir IN ITEMS um shared ucrt)
    if(NOT EXISTS "${KSO_WINDOWS_SDK_INCLUDE}/${_required_dir}")
        message(FATAL_ERROR "Windows SDK include directory is missing: ${KSO_WINDOWS_SDK_INCLUDE}/${_required_dir}")
    endif()
endforeach()

set(KSO_MODULES
    src/core/runtime_state.c
    src/core/gui_sync.c
    src/core/power_api.c
    src/full/request.c
    src/full/tray.c
    src/full/cli.c
    src/full/power_hook.c
    src/full/controls.c
    src/lite/lite.c
    src/ui/state.c
    src/ui/window.c
    src/app/entry.c)
set_source_files_properties(${KSO_MODULES} PROPERTIES HEADER_FILE_ONLY TRUE)

function(kso_add_executable edition architecture)
    set(_target "KeepScreenOn-${edition}-${architecture}")
    if(architecture STREQUAL "x86")
        set(_triple "i686-pc-windows-msvc")
        set(_machine "x86")
        set(_os_version "4.0")
    else()
        set(_triple "x86_64-pc-windows-msvc")
        set(_machine "x64")
        set(_os_version "5.2")
    endif()

    if(edition STREQUAL "Lite")
        set(_lite 1)
        set(_full 0)
        set(_stack 8192)
        if(KSO_SKIP_LITE_WORKING_SET_TRIM)
            set(_trim 0)
        else()
            set(_trim 1)
        endif()
    else()
        set(_lite 0)
        set(_full 1)
        set(_trim 0)
        set(_stack 65536)
    endif()

    add_executable(${_target} WIN32 KeepScreenOn.c ${KSO_MODULES})
    if(edition STREQUAL "Full")
        find_program(KSO_LLVM_RC NAMES llvm-rc REQUIRED)
        set(_resource "${CMAKE_CURRENT_BINARY_DIR}/${_target}.res")
        add_custom_command(OUTPUT "${_resource}"
            COMMAND "${KSO_LLVM_RC}" /nologo "/fo${_resource}" "${CMAKE_CURRENT_SOURCE_DIR}/KeepScreenOn.rc"
            DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/KeepScreenOn.rc"
                "${CMAKE_CURRENT_SOURCE_DIR}/assets/KeepScreenOn.ico"
            WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
            VERBATIM)
        set_source_files_properties("${_resource}" PROPERTIES GENERATED TRUE EXTERNAL_OBJECT TRUE)
        target_sources(${_target} PRIVATE "${_resource}")
    endif()

    target_compile_options(${_target} PRIVATE
        /TC
        "--target=${_triple}")
    if(architecture STREQUAL "x86")
        target_compile_options(${_target} PRIVATE /clang:-march=i386)
    endif()
    target_compile_definitions(${_target} PRIVATE
        _WIN32_WINNT=0x0400
        _WINVER=0x0400
        _WIN32_IE=0x0400
        KEEPSCREENON_LITE=${_lite}
        KEEPSCREENON_FULL=${_full}
        KEEPSCREENON_TRIM_WORKING_SET=${_trim})
    target_include_directories(${_target} SYSTEM PRIVATE
        "${KSO_WINDOWS_SDK_INCLUDE}/um"
        "${KSO_WINDOWS_SDK_INCLUDE}/shared"
        "${KSO_WINDOWS_SDK_INCLUDE}/ucrt"
        "${CMAKE_CURRENT_SOURCE_DIR}")

    target_link_options(${_target} PRIVATE
        "/machine:${_machine}"
        "/subsystem:windows,${_os_version}"
        "/osversion:${_os_version}"
        /entry:WinMainCRTStartup
        "/stack:${_stack}"
        /nodefaultlib
        /manifest:no
        /Brepro
        /tsaware:no)
    if(architecture STREQUAL "x86")
        target_link_options(${_target} PRIVATE /dynamicbase:no /nxcompat:no /safeseh:no)
    endif()

    set(_arch_lib_dir "${KSO_WINDOWS_SDK_LIB}/${_machine}")
    foreach(_system_lib IN ITEMS kernel32 user32)
        if(NOT EXISTS "${_arch_lib_dir}/${_system_lib}.lib")
            message(FATAL_ERROR "Windows SDK import library is missing: ${_arch_lib_dir}/${_system_lib}.lib")
        endif()
        target_link_libraries(${_target} PRIVATE "${_arch_lib_dir}/${_system_lib}.lib")
    endforeach()

    set_target_properties(${_target} PROPERTIES
        OUTPUT_NAME "KeepScreenOn-${edition}-${architecture}"
        RUNTIME_OUTPUT_DIRECTORY "${KSO_OUTPUT_DIRECTORY}"
        PDB_NAME "KeepScreenOn-${edition}-${architecture}")
endfunction()

set(KSO_BUILT_EDITIONS "")
if(KSO_BUILD_LITE)
    list(APPEND KSO_BUILT_EDITIONS Lite)
endif()
if(KSO_BUILD_FULL)
    list(APPEND KSO_BUILT_EDITIONS Full)
endif()
set(KSO_BUILT_ARCHITECTURES x86 x64)

foreach(_edition IN LISTS KSO_BUILT_EDITIONS)
    foreach(_architecture IN LISTS KSO_BUILT_ARCHITECTURES)
        kso_add_executable(${_edition} ${_architecture})
    endforeach()
endforeach()

if(KSO_BUILD_RESTORE_TEST)
    add_executable(KeepScreenOn-Full-x64-RestoreTest WIN32 KeepScreenOn.c ${KSO_MODULES})
    target_compile_options(KeepScreenOn-Full-x64-RestoreTest PRIVATE
        /TC --target=x86_64-pc-windows-msvc)
    target_compile_definitions(KeepScreenOn-Full-x64-RestoreTest PRIVATE
        _WIN32_WINNT=0x0400 _WINVER=0x0400 _WIN32_IE=0x0400
        KEEPSCREENON_LITE=0 KEEPSCREENON_FULL=1
        KEEPSCREENON_TRIM_WORKING_SET=0 KEEPSCREENON_TEST_RESTORE_FAILURES=1
        KEEPSCREENON_TEST_NO_TRAY=1 KEEPSCREENON_TEST_TRAY_MENU_STATE=1)
    target_include_directories(KeepScreenOn-Full-x64-RestoreTest SYSTEM PRIVATE
        "${KSO_WINDOWS_SDK_INCLUDE}/um"
        "${KSO_WINDOWS_SDK_INCLUDE}/shared"
        "${KSO_WINDOWS_SDK_INCLUDE}/ucrt"
        "${CMAKE_CURRENT_SOURCE_DIR}")
    target_link_options(KeepScreenOn-Full-x64-RestoreTest PRIVATE
        /machine:x64 /subsystem:windows,5.2 /osversion:5.2 /entry:WinMainCRTStartup
        /stack:65536 /nodefaultlib /Brepro /tsaware:no)
    target_link_options(KeepScreenOn-Full-x64-RestoreTest PRIVATE /manifest:no)
    target_link_libraries(KeepScreenOn-Full-x64-RestoreTest PRIVATE
        "${KSO_WINDOWS_SDK_LIB}/x64/kernel32.lib"
        "${KSO_WINDOWS_SDK_LIB}/x64/user32.lib")
    find_program(KSO_LLVM_RC NAMES llvm-rc REQUIRED)
    set(_restore_resource "${CMAKE_CURRENT_BINARY_DIR}/KeepScreenOn-Full-x64-RestoreTest.res")
    add_custom_command(OUTPUT "${_restore_resource}"
        COMMAND "${KSO_LLVM_RC}" /nologo "/fo${_restore_resource}" "${CMAKE_CURRENT_SOURCE_DIR}/KeepScreenOn.rc"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/KeepScreenOn.rc"
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/KeepScreenOn.ico"
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
        VERBATIM)
    set_source_files_properties("${_restore_resource}" PROPERTIES GENERATED TRUE EXTERNAL_OBJECT TRUE)
    target_sources(KeepScreenOn-Full-x64-RestoreTest PRIVATE "${_restore_resource}")
    set_target_properties(KeepScreenOn-Full-x64-RestoreTest PROPERTIES
        OUTPUT_NAME "KeepScreenOn-Full-x64"
        RUNTIME_OUTPUT_DIRECTORY "${KSO_RESTORE_OUTPUT_DIRECTORY}")
endif()

include(CTest)
if(BUILD_TESTING)
    find_program(KSO_POWERSHELL NAMES pwsh powershell REQUIRED)
    list(JOIN KSO_BUILT_EDITIONS "','" _kso_editions_powershell)
    list(JOIN KSO_BUILT_ARCHITECTURES "','" _kso_architectures_powershell)
    set(_kso_verify_command
        "& '${CMAKE_CURRENT_SOURCE_DIR}/tests/Verify-Binaries.ps1' -BuildDirectory '${KSO_OUTPUT_DIRECTORY}' -Editions @('${_kso_editions_powershell}') -Architectures @('${_kso_architectures_powershell}')")
    add_test(NAME pe-validation
        COMMAND "${KSO_POWERSHELL}" -NoProfile -Command "${_kso_verify_command}")
    add_test(NAME clang-static-analysis
        COMMAND "${KSO_POWERSHELL}" -NoProfile -File "${CMAKE_CURRENT_SOURCE_DIR}/tests/Analyze.ps1"
            -OutputDirectory "${CMAKE_BINARY_DIR}/analysis")
    if(KSO_BUILD_LITE AND KSO_BUILD_FULL)
        add_test(NAME windows-smoke
            COMMAND "${KSO_POWERSHELL}" -NoProfile -File "${CMAKE_CURRENT_SOURCE_DIR}/tests/Smoke.ps1"
                -BuildDirectory "${KSO_OUTPUT_DIRECTORY}")
    endif()
    if(KSO_BUILD_RESTORE_TEST)
        add_test(NAME restore-retry
            COMMAND "${KSO_POWERSHELL}" -NoProfile -File "${CMAKE_CURRENT_SOURCE_DIR}/tests/RestoreRetry.ps1"
                -BuildDirectory "${KSO_RESTORE_OUTPUT_DIRECTORY}")
        add_test(NAME tray-unavailable
            COMMAND "${KSO_POWERSHELL}" -NoProfile -File "${CMAKE_CURRENT_SOURCE_DIR}/tests/TrayUnavailable.ps1"
                -Executable "${KSO_RESTORE_OUTPUT_DIRECTORY}/KeepScreenOn-Full-x64.exe")
        add_test(NAME tray-menu-remote-state
            COMMAND "${KSO_POWERSHELL}" -NoProfile -File "${CMAKE_CURRENT_SOURCE_DIR}/tests/TrayMenu.ps1"
                -Executable "${KSO_RESTORE_OUTPUT_DIRECTORY}/KeepScreenOn-Full-x64.exe")
    endif()
endif()

message(STATUS "KeepScreenOn ${KSO_VERSION}")
message(STATUS "Windows SDK ${KSO_WINDOWS_SDK_VERSION}: ${KSO_WINDOWS_KITS_ROOT}")
message(STATUS "Release binaries: ${KSO_OUTPUT_DIRECTORY}")
