cmake_minimum_required(VERSION 3.16)
project(atto_native_hotload VERSION 0.1.0 LANGUAGES C)

include(GNUInstallDirs)
option(BUILD_SHARED_LIBS "Build the native FFI shared library" OFF)
add_library(atto_hotload src/core/atto_hotload.c src/core/atto_image.c src/core/atto_image_admission.c src/dispatch/atto_routing.c src/generation/atto_generation.c src/generation/atto_frame.c src/generation/atto_frame_pool.c src/arena/atto_arena.c src/migration/atto_migration.c)
target_include_directories(atto_hotload PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
    "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>")
set_target_properties(atto_hotload PROPERTIES
    C_STANDARD 17 C_STANDARD_REQUIRED YES C_EXTENSIONS NO
    POSITION_INDEPENDENT_CODE ON
    WINDOWS_EXPORT_ALL_SYMBOLS ON)

# MSVC requires explicit opt-in to C11 atomics, even under /std:c17.
# Keep the gate atomic on Windows; do not replace it with volatile or a no-op.
if(CMAKE_C_COMPILER_ID STREQUAL "MSVC")
    target_compile_options(atto_hotload PRIVATE /experimental:c11atomics)
endif()

find_package(Threads REQUIRED)
target_link_libraries(atto_hotload PUBLIC Threads::Threads)
install(TARGETS atto_hotload EXPORT AttoHotloadTargets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
    FILES_MATCHING PATTERN "*.h" PATTERN "*.hpp")
install(EXPORT AttoHotloadTargets FILE AttoHotloadTargets.cmake
    NAMESPACE Atto:: DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/AttoHotload)

file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/AttoHotloadConfig.cmake"
    "include(CMakeFindDependencyMacro)\nfind_dependency(Threads)\ninclude(\"\${CMAKE_CURRENT_LIST_DIR}/AttoHotloadTargets.cmake\")\n")
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/AttoHotloadConfig.cmake"
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/AttoHotload)
include(CTest)
if(BUILD_TESTING)
    foreach(test_name IN ITEMS checked_registry checked_cell image_admission actor_image_abi)
        add_executable(atto_${test_name}_test tests/${test_name}_test.c)
        set_target_properties(atto_${test_name}_test PROPERTIES C_STANDARD 17 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)
        target_link_libraries(atto_${test_name}_test PRIVATE atto_hotload)
        add_test(NAME atto_${test_name}_test COMMAND atto_${test_name}_test)
    endforeach()
    add_executable(atto_image_descriptor_test tests/image_descriptor_test.c)
    set_target_properties(atto_image_descriptor_test PROPERTIES C_STANDARD 17 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)
    target_link_libraries(atto_image_descriptor_test PRIVATE atto_hotload)
    add_test(NAME atto_image_descriptor_test COMMAND atto_image_descriptor_test)
    add_executable(atto_hotload_abi_smoke tests/abi_smoke.c)
    set_target_properties(atto_hotload_abi_smoke PROPERTIES
        C_STANDARD 17 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)
    target_link_libraries(atto_hotload_abi_smoke PRIVATE atto_hotload)
    add_test(NAME atto_hotload_abi_smoke COMMAND atto_hotload_abi_smoke)
    add_executable(atto_generation_test tests/generation_test.c)
    set_target_properties(atto_generation_test PROPERTIES
        C_STANDARD 17 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)
    target_link_libraries(atto_generation_test PRIVATE atto_hotload)
    add_test(NAME atto_generation_test COMMAND atto_generation_test)
    add_executable(atto_arena_test tests/arena_test.c)
    set_target_properties(atto_arena_test PROPERTIES
        C_STANDARD 17 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)
    target_link_libraries(atto_arena_test PRIVATE atto_hotload)
    add_test(NAME atto_arena_test COMMAND atto_arena_test)
    add_executable(atto_arena_model_test tests/arena_model_test.c)
    set_target_properties(atto_arena_model_test PROPERTIES
        C_STANDARD 17 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)
    target_link_libraries(atto_arena_model_test PRIVATE atto_hotload)
    add_test(NAME atto_arena_model_test COMMAND atto_arena_model_test)
    add_executable(atto_generation_model_test tests/generation_model_test.c)
    set_target_properties(atto_generation_model_test PROPERTIES
        C_STANDARD 17 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)
    target_link_libraries(atto_generation_model_test PRIVATE atto_hotload)
    add_test(NAME atto_generation_model_test COMMAND atto_generation_model_test)
    add_executable(atto_migration_test tests/migration_test.c)
    set_target_properties(atto_migration_test PROPERTIES
        C_STANDARD 17 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)
    target_link_libraries(atto_migration_test PRIVATE atto_hotload)
    add_test(NAME atto_migration_test COMMAND atto_migration_test)
    add_executable(atto_migration_history_test tests/migration_history_test.c)
    set_target_properties(atto_migration_history_test PROPERTIES C_STANDARD 17 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)
    target_link_libraries(atto_migration_history_test PRIVATE atto_hotload)
    add_test(NAME atto_migration_history_test COMMAND atto_migration_history_test)
    add_executable(atto_generation_bounded_test tests/generation_bounded_test.c)
    set_target_properties(atto_generation_bounded_test PROPERTIES
        C_STANDARD 17 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)
    target_link_libraries(atto_generation_bounded_test PRIVATE atto_hotload)
    add_test(NAME atto_generation_bounded_test COMMAND atto_generation_bounded_test)
    add_executable(atto_derived_owned_test tests/derived_owned_test.c)
    set_target_properties(atto_derived_owned_test PROPERTIES
        C_STANDARD 17 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)
    target_link_libraries(atto_derived_owned_test PRIVATE atto_hotload)
    add_test(NAME atto_derived_owned_test COMMAND atto_derived_owned_test)
    add_executable(atto_generation_capacity_test tests/generation_capacity_test.c)
    set_target_properties(atto_generation_capacity_test PROPERTIES
        C_STANDARD 17 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)
    target_link_libraries(atto_generation_capacity_test PRIVATE atto_hotload)
    add_test(NAME atto_generation_capacity_test COMMAND atto_generation_capacity_test)
    if(UNIX AND NOT EMSCRIPTEN)
        find_package(Threads REQUIRED)
        add_executable(atto_generation_threaded_test tests/generation_threaded_test.c)
        set_target_properties(atto_generation_threaded_test PROPERTIES
            C_STANDARD 17 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)
        target_link_libraries(atto_generation_threaded_test PRIVATE atto_hotload Threads::Threads)
        add_test(NAME atto_generation_threaded_test COMMAND atto_generation_threaded_test)
        set_tests_properties(atto_generation_threaded_test PROPERTIES TIMEOUT 30)
    endif()
    add_executable(atto_generation_interleaving_test tests/generation_interleaving_test.c)
    set_target_properties(atto_generation_interleaving_test PROPERTIES
        C_STANDARD 17 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)
    target_link_libraries(atto_generation_interleaving_test PRIVATE atto_hotload)
    add_test(NAME atto_generation_interleaving_test COMMAND atto_generation_interleaving_test)
    add_executable(atto_pinned_cell_test tests/pinned_cell_test.c)
    set_target_properties(atto_pinned_cell_test PROPERTIES C_STANDARD 17 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)
    target_link_libraries(atto_pinned_cell_test PRIVATE atto_hotload)
    add_test(NAME atto_pinned_cell_test COMMAND atto_pinned_cell_test)
    if(UNIX AND NOT EMSCRIPTEN)
        find_package(Threads REQUIRED)
        add_executable(atto_concurrent_registry_test tests/concurrent_registry_test.c)
        set_target_properties(atto_concurrent_registry_test PROPERTIES C_STANDARD 17 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)
        target_link_libraries(atto_concurrent_registry_test PRIVATE atto_hotload Threads::Threads)
        add_test(NAME atto_concurrent_registry_test COMMAND atto_concurrent_registry_test)
        set_tests_properties(atto_concurrent_registry_test PROPERTIES TIMEOUT 60)
        add_executable(atto_registry_retirement_race_test tests/registry_retirement_race_test.c)
        set_target_properties(atto_registry_retirement_race_test PROPERTIES C_STANDARD 17 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)
        target_link_libraries(atto_registry_retirement_race_test PRIVATE atto_hotload Threads::Threads)
        add_test(NAME atto_registry_retirement_race_test COMMAND atto_registry_retirement_race_test)
        set_tests_properties(atto_registry_retirement_race_test PROPERTIES TIMEOUT 60)
        add_library(atto_image_fixture_v1 MODULE tests/image_fixture.c)
        add_library(atto_image_fixture_v2 MODULE tests/image_fixture.c)
        target_compile_definitions(atto_image_fixture_v1 PRIVATE ATTO_FIXTURE_DELTA=1)
        target_compile_definitions(atto_image_fixture_v2 PRIVATE ATTO_FIXTURE_DELTA=10)
        add_executable(atto_image_test tests/image_test.c)
        set_target_properties(atto_image_test atto_image_fixture_v1 atto_image_fixture_v2
            PROPERTIES C_STANDARD 17 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)
        target_link_libraries(atto_image_test PRIVATE atto_hotload ${CMAKE_DL_LIBS})
        add_test(NAME atto_image_test COMMAND atto_image_test
            "$<TARGET_FILE:atto_image_fixture_v1>" "$<TARGET_FILE:atto_image_fixture_v2>")
        add_executable(atto_dispatch_test tests/dispatch_test.c)
        set_target_properties(atto_dispatch_test PROPERTIES C_STANDARD 17 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)
        target_link_libraries(atto_dispatch_test PRIVATE atto_hotload ${CMAKE_DL_LIBS})
        add_test(NAME atto_dispatch_test COMMAND atto_dispatch_test
            "$<TARGET_FILE:atto_image_fixture_v1>" "$<TARGET_FILE:atto_image_fixture_v2>")
    endif()
    add_executable(atto_frame_test tests/frame_test.c)
    set_target_properties(atto_frame_test PROPERTIES
        C_STANDARD 17 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)
    target_link_libraries(atto_frame_test PRIVATE atto_hotload)
    add_test(NAME atto_frame_test COMMAND atto_frame_test)
    add_executable(atto_frame_pool_test tests/frame_pool_test.c)
    set_target_properties(atto_frame_pool_test PROPERTIES
        C_STANDARD 17 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)
    target_link_libraries(atto_frame_pool_test PRIVATE atto_hotload)
    add_test(NAME atto_frame_pool_test COMMAND atto_frame_pool_test)
    add_executable(atto_frame_owned_test tests/frame_owned_test.c)
    set_target_properties(atto_frame_owned_test PROPERTIES
        C_STANDARD 17 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)
    target_link_libraries(atto_frame_owned_test PRIVATE atto_hotload)
    add_test(NAME atto_frame_owned_test COMMAND atto_frame_owned_test)
    if(UNIX AND NOT EMSCRIPTEN)
        add_executable(atto_pool_step_test tests/pool_step_test.c)
        set_target_properties(atto_pool_step_test PROPERTIES
            C_STANDARD 17 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)
        target_link_libraries(atto_pool_step_test PRIVATE atto_hotload)
        add_test(NAME atto_pool_step_test COMMAND atto_pool_step_test)
        set_tests_properties(atto_pool_step_test PROPERTIES TIMEOUT 60)
        add_executable(atto_pool_cancel_test tests/pool_cancel_test.c)
        set_target_properties(atto_pool_cancel_test PROPERTIES
            C_STANDARD 17 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)
        target_link_libraries(atto_pool_cancel_test PRIVATE atto_hotload)
        add_test(NAME atto_pool_cancel_test COMMAND atto_pool_cancel_test)
        set_tests_properties(atto_pool_cancel_test PROPERTIES TIMEOUT 60)
        add_executable(atto_pool_disposal_test tests/pool_disposal_test.c)
        set_target_properties(atto_pool_disposal_test PROPERTIES
            C_STANDARD 17 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)
        target_link_libraries(atto_pool_disposal_test PRIVATE atto_hotload)
        add_test(NAME atto_pool_disposal_test COMMAND atto_pool_disposal_test)
        set_tests_properties(atto_pool_disposal_test PROPERTIES TIMEOUT 60)
        add_library(atto_frame_image_v1 MODULE tests/fixtures/frame_image_fixture.c)
        add_library(atto_frame_image_v2 MODULE tests/fixtures/frame_image_fixture.c)
        set_target_properties(atto_frame_image_v1 atto_frame_image_v2 PROPERTIES
            C_STANDARD 17 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)
        target_compile_definitions(atto_frame_image_v1 PRIVATE ATTO_TEST_DELTA=1)
        target_compile_definitions(atto_frame_image_v2 PRIVATE ATTO_TEST_DELTA=10)
        add_executable(atto_frame_image_test tests/frame_image_test.c)
        set_target_properties(atto_frame_image_test PROPERTIES
            C_STANDARD 17 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)
        target_link_libraries(atto_frame_image_test PRIVATE atto_hotload ${CMAKE_DL_LIBS})
        add_dependencies(atto_frame_image_test atto_frame_image_v1 atto_frame_image_v2)
        add_test(NAME atto_frame_image_test COMMAND atto_frame_image_test
            $<TARGET_FILE:atto_frame_image_v1> $<TARGET_FILE:atto_frame_image_v2>)
        add_executable(atto_owned_image_test tests/owned_image_test.c)
        set_target_properties(atto_owned_image_test PROPERTIES
            C_STANDARD 17 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)
        target_link_libraries(atto_owned_image_test PRIVATE atto_hotload ${CMAKE_DL_LIBS})
        add_dependencies(atto_owned_image_test atto_frame_image_v1 atto_frame_image_v2)
        add_test(NAME atto_owned_image_test COMMAND atto_owned_image_test
            $<TARGET_FILE:atto_frame_image_v1> $<TARGET_FILE:atto_frame_image_v2>)
        add_library(atto_pool_exec_v1 MODULE tests/pool_exec_fixture.c)
        add_library(atto_pool_exec_v2 MODULE tests/pool_exec_fixture.c)
        set_target_properties(atto_pool_exec_v1 atto_pool_exec_v2 PROPERTIES
            C_STANDARD 17 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)
        target_compile_definitions(atto_pool_exec_v1 PRIVATE ATTO_TEST_DELTA=1)
        target_compile_definitions(atto_pool_exec_v2 PRIVATE ATTO_TEST_DELTA=10)
        add_executable(atto_pool_exec_test tests/pool_exec_test.c)
        set_target_properties(atto_pool_exec_test PROPERTIES
            C_STANDARD 17 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)
        target_link_libraries(atto_pool_exec_test PRIVATE atto_hotload ${CMAKE_DL_LIBS})
        add_dependencies(atto_pool_exec_test atto_pool_exec_v1 atto_pool_exec_v2)
        add_test(NAME atto_pool_exec_test COMMAND atto_pool_exec_test
            $<TARGET_FILE:atto_pool_exec_v1> $<TARGET_FILE:atto_pool_exec_v2>)
        set_tests_properties(atto_pool_exec_test PROPERTIES TIMEOUT 60)
        add_executable(atto_pool_step_image_test tests/pool_step_image_test.c)
        set_target_properties(atto_pool_step_image_test PROPERTIES
            C_STANDARD 17 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)
        target_link_libraries(atto_pool_step_image_test PRIVATE atto_hotload ${CMAKE_DL_LIBS})
        add_dependencies(atto_pool_step_image_test atto_pool_exec_v1 atto_pool_exec_v2)
        add_test(NAME atto_pool_step_image_test COMMAND atto_pool_step_image_test
            $<TARGET_FILE:atto_pool_exec_v1> $<TARGET_FILE:atto_pool_exec_v2>)
        set_tests_properties(atto_pool_step_image_test PROPERTIES TIMEOUT 60)

        # Native C++ exception boundary, exercised with real loaded images.
        enable_language(CXX)
        add_library(atto_pool_cxx_v1 MODULE tests/pool_cxx_fixture.cpp)
        add_library(atto_pool_cxx_v2 MODULE tests/pool_cxx_fixture.cpp)
        set_target_properties(atto_pool_cxx_v1 atto_pool_cxx_v2 PROPERTIES
            CXX_STANDARD 17 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)
        target_include_directories(atto_pool_cxx_v1 PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
        target_include_directories(atto_pool_cxx_v2 PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
        target_link_libraries(atto_pool_cxx_v1 PRIVATE Threads::Threads)
        target_link_libraries(atto_pool_cxx_v2 PRIVATE Threads::Threads)
        target_compile_definitions(atto_pool_cxx_v1 PRIVATE ATTO_TEST_DELTA=1)
        target_compile_definitions(atto_pool_cxx_v2 PRIVATE ATTO_TEST_DELTA=10)
        add_executable(atto_pool_cxx_test tests/pool_cxx_test.cpp)
        set_target_properties(atto_pool_cxx_test PROPERTIES
            CXX_STANDARD 17 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)
        target_link_libraries(atto_pool_cxx_test PRIVATE atto_hotload ${CMAKE_DL_LIBS})
        add_dependencies(atto_pool_cxx_test atto_pool_cxx_v1 atto_pool_cxx_v2)
        add_test(NAME atto_pool_cxx_test COMMAND atto_pool_cxx_test
            $<TARGET_FILE:atto_pool_cxx_v1> $<TARGET_FILE:atto_pool_cxx_v2>)
        set_tests_properties(atto_pool_cxx_test PROPERTIES TIMEOUT 60)
    endif()
    add_executable(atto_checked_migration_managed_test tests/checked_migration_managed_test.c)
    set_target_properties(atto_checked_migration_managed_test PROPERTIES C_STANDARD 17 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)
    target_link_libraries(atto_checked_migration_managed_test PRIVATE atto_hotload)
    add_test(NAME atto_checked_migration_managed_test COMMAND atto_checked_migration_managed_test)
    set_tests_properties(atto_checked_migration_managed_test PROPERTIES TIMEOUT 30)
    add_executable(atto_checked_pool_test tests/checked_pool_test.c)
    set_target_properties(atto_checked_pool_test PROPERTIES C_STANDARD 17 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)
    target_link_libraries(atto_checked_pool_test PRIVATE atto_hotload)
    add_test(NAME atto_checked_pool_test COMMAND atto_checked_pool_test)
    set_tests_properties(atto_checked_pool_test PROPERTIES TIMEOUT 30)
    add_executable(atto_unified_registry_test tests/unified_registry_test.c)
    set_target_properties(atto_unified_registry_test PROPERTIES C_STANDARD 17 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)
    target_link_libraries(atto_unified_registry_test PRIVATE atto_hotload)
    add_test(NAME atto_unified_registry_test COMMAND atto_unified_registry_test)
    set_tests_properties(atto_unified_registry_test PROPERTIES TIMEOUT 30)
    if(UNIX AND NOT EMSCRIPTEN)
        foreach(image_name IN ITEMS checked_image_a checked_image_b checked_image_bad)
            add_library(atto_${image_name} MODULE tests/fixtures/checked_image_fixture.c)
            target_include_directories(atto_${image_name} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
            set_target_properties(atto_${image_name} PROPERTIES C_STANDARD 17 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)
        endforeach()
        target_compile_definitions(atto_checked_image_a PRIVATE ATTO_TEST_DELTA=1 ATTO_TEST_SCHEMA=10)
        target_compile_definitions(atto_checked_image_b PRIVATE ATTO_TEST_DELTA=10 ATTO_TEST_SCHEMA=10)
        target_compile_definitions(atto_checked_image_bad PRIVATE ATTO_TEST_DELTA=100 ATTO_TEST_SCHEMA=11)
        add_executable(atto_checked_pool_image_test tests/checked_pool_image_test.c)
        set_target_properties(atto_checked_pool_image_test PROPERTIES C_STANDARD 17 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)
        target_link_libraries(atto_checked_pool_image_test PRIVATE atto_hotload Threads::Threads ${CMAKE_DL_LIBS})
        add_dependencies(atto_checked_pool_image_test atto_checked_image_a atto_checked_image_b atto_checked_image_bad)
        add_test(NAME atto_checked_pool_image_test COMMAND atto_checked_pool_image_test
            $<TARGET_FILE:atto_checked_image_a> $<TARGET_FILE:atto_checked_image_b> $<TARGET_FILE:atto_checked_image_bad>)
        set_tests_properties(atto_checked_pool_image_test PROPERTIES TIMEOUT 60)
        add_executable(atto_unified_threaded_test tests/unified_threaded_test.c)
        set_target_properties(atto_unified_threaded_test PROPERTIES C_STANDARD 17 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)
        target_link_libraries(atto_unified_threaded_test PRIVATE atto_hotload Threads::Threads)
        add_test(NAME atto_unified_threaded_test COMMAND atto_unified_threaded_test)
        set_tests_properties(atto_unified_threaded_test PROPERTIES TIMEOUT 30)
    endif()
    if(BUILD_SHARED_LIBS)
        find_package(Python3 REQUIRED COMPONENTS Interpreter)
        if(CMAKE_SIZEOF_VOID_P EQUAL 8)
            add_test(NAME atto_checked_pool_ffi COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/checked_pool_ffi.py" "$<TARGET_FILE:atto_hotload>")
            add_test(NAME atto_checked_pool_ffi_optimized COMMAND "${Python3_EXECUTABLE}" -O "${CMAKE_CURRENT_SOURCE_DIR}/tests/checked_pool_ffi.py" "$<TARGET_FILE:atto_hotload>")
            set_tests_properties(atto_checked_pool_ffi atto_checked_pool_ffi_optimized PROPERTIES TIMEOUT 60)
        endif()
        add_test(NAME atto_routing_ffi_test
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/routing_ffi_test.py" "$<TARGET_FILE:atto_hotload>" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/bucket-vectors-v1.txt")
        add_test(NAME atto_shared_ffi_smoke
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/shared_ffi_smoke.py" "$<TARGET_FILE:atto_hotload>")
        add_test(NAME atto_arena_ffi_model
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/arena_ffi_model.py" "$<TARGET_FILE:atto_hotload>")
        add_test(NAME atto_arena_ffi_model_optimized
            COMMAND "${Python3_EXECUTABLE}" -O "${CMAKE_CURRENT_SOURCE_DIR}/tests/arena_ffi_model.py" "$<TARGET_FILE:atto_hotload>")
    endif()
endif()
