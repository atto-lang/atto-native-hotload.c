cmake_minimum_required(VERSION 3.16)
project(atto_native_hotload VERSION 0.1.0 LANGUAGES C)

add_library(atto_hotload STATIC src/core/atto_hotload.c src/generation/atto_generation.c src/generation/atto_frame.c src/generation/atto_frame_pool.c src/arena/atto_arena.c src/migration/atto_migration.c)
target_include_directories(atto_hotload PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
set_target_properties(atto_hotload PROPERTIES
    C_STANDARD 17 C_STANDARD_REQUIRED YES C_EXTENSIONS NO
    POSITION_INDEPENDENT_CODE ON)

find_package(Threads REQUIRED)
target_link_libraries(atto_hotload PUBLIC Threads::Threads)

include(CTest)
if(BUILD_TESTING)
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
    if(UNIX)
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
    if(UNIX)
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
endif()
