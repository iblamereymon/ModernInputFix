cmake_minimum_required(VERSION 3.21)
project(ModernInputFix VERSION 0.8.0 LANGUAGES C CXX)

option(MIF_BUILD_ASI "Build the Windows x86 ASI plugin" ${WIN32})
option(MIF_BUILD_HOST_TESTS "Register portable tests (requires a host C++ compiler)" OFF)
if(MIF_BUILD_ASI)
    if(NOT WIN32 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
        message(FATAL_ERROR "ModernInputFix requires Windows x86 (32-bit). Use -A Win32 or cmake/toolchains/mingw-i686.cmake.")
    endif()
    enable_language(RC)
    add_library(minhook STATIC
        vendor/minhook/src/buffer.c vendor/minhook/src/hook.c
        vendor/minhook/src/trampoline.c vendor/minhook/src/hde/hde32.c)
    target_include_directories(minhook PUBLIC vendor/minhook/include)
    add_library(ModernInputFix SHARED
        src/HighPollingRateFix.cpp src/config.cpp src/hooks.cpp src/logger.cpp
        src/logger_windows.cpp src/raw_startup.cpp src/runtime.cpp src/clock.cpp
        src/sensitivity_fix.cpp src/dpi_awareness.cpp src/cursor_fix.cpp src/device_manager.cpp src/raw_buffer.cpp
        src/legacy_messages.cpp src/mouse_device.cpp src/raw_input.cpp src/thread_freeze.cpp
        src/HighPollingRateFix.rc)
    # Ninja/windres does not infer header dependencies from the .rc preprocessor.
    set_property(SOURCE src/HighPollingRateFix.rc APPEND PROPERTY OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/version.h")
    target_compile_features(ModernInputFix PRIVATE cxx_std_17)
    set_target_properties(ModernInputFix PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS OFF PREFIX "" SUFFIX ".asi")
    foreach(target minhook ModernInputFix)
        target_compile_definitions(${target} PRIVATE _WIN32_WINNT=0x0601 NOMINMAX WIN32_LEAN_AND_MEAN WIN32 _WINDOWS _USRDLL UNICODE _UNICODE DIRECTINPUT_VERSION=0x0800 _CRT_SECURE_NO_WARNINGS)
        if(MSVC)
            set_property(TARGET ${target} PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
        endif()
    endforeach()
    if(MSVC)
        target_compile_options(ModernInputFix PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:/W4;/WX;/EHa>")
        target_compile_options(minhook PRIVATE /W3)
    else()
        target_compile_options(ModernInputFix PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:-Wall;-Wextra;-Wpedantic;-Werror>")
        target_compile_options(minhook PRIVATE -Wall -Werror)
        target_link_options(ModernInputFix PRIVATE -static -static-libgcc -static-libstdc++
            -Wl,--exclude-all-symbols -Wl,--dynamicbase -Wl,--nxcompat
            "-Wl,-Map,${CMAKE_CURRENT_BINARY_DIR}/ModernInputFix.map")
    endif()
    target_link_libraries(ModernInputFix PRIVATE minhook user32 dxguid)
    install(TARGETS ModernInputFix RUNTIME DESTINATION . LIBRARY DESTINATION .)
    install(FILES ModernInputFix.ini ModernInputFix.testing.ini LICENSE CREDITS.md THIRD_PARTY_NOTICES.md DESTINATION .)
    install(DIRECTORY licenses/ DESTINATION licenses)
endif()
if(MIF_BUILD_HOST_TESTS)
    if(CMAKE_CROSSCOMPILING)
        message(FATAL_ERROR "Host test doubles must not be used in the Windows cross-build. Configure a separate host build directory.")
    endif()
    enable_testing()
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    foreach(suite run_p1_tests run_tests run_integrity_tests run_feature_tests verify_p1_regressions verify_integrity_mutations verify_continuation_regressions run_critical_tests run_performance_tests run_advanced_tests run_070_tests run_080_tests verify_baseline)
        add_test(NAME ${suite} COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/${suite}.py)
    endforeach()
    add_test(NAME x87_execution COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/run_x87_tests.py)
    set_tests_properties(x87_execution PROPERTIES SKIP_RETURN_CODE 77)
endif()
