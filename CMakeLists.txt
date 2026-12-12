cmake_minimum_required(VERSION 3.16)
project(atto_native_hotload VERSION 0.1.0 LANGUAGES C)

include(GNUInstallDirs)
option(BUILD_SHARED_LIBS "Build the native FFI shared library" OFF)
add_library(atto_hotload src/core/atto_hotload.c src/core/atto_image.c src/dispatch/atto_routing.c src/generation/atto_generation.c src/arena/atto_arena.c src/migration/atto_migration.c)
target_include_directories(atto_hotload PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
    "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>")
set_target_properties(atto_hotload PROPERTIES
    C_STANDARD 17 C_STANDARD_REQUIRED YES C_EXTENSIONS NO
    POSITION_INDEPENDENT_CODE ON
    WINDOWS_EXPORT_ALL_SYMBOLS ON)

install(TARGETS atto_hotload EXPORT AttoHotloadTargets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
    FILES_MATCHING PATTERN "*.h")
install(EXPORT AttoHotloadTargets FILE AttoHotloadConfig.cmake
    NAMESPACE Atto:: DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/AttoHotload)

include(CTest)
if(BUILD_TESTING)
    foreach(test_name IN ITEMS checked_registry checked_cell)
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
    add_executable(atto_generation_bounded_test tests/generation_bounded_test.c)
    set_target_properties(atto_generation_bounded_test PROPERTIES
        C_STANDARD 17 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)
    target_link_libraries(atto_generation_bounded_test PRIVATE atto_hotload)
    add_test(NAME atto_generation_bounded_test COMMAND atto_generation_bounded_test)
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
    if(BUILD_SHARED_LIBS)
        find_package(Python3 REQUIRED COMPONENTS Interpreter)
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
