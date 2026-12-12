cmake_minimum_required(VERSION 3.16)
project(atto_native_hotload VERSION 0.1.0 LANGUAGES C)

add_library(atto_hotload STATIC src/core/atto_hotload.c src/core/atto_image_admission.c src/generation/atto_generation.c src/arena/atto_arena.c src/migration/atto_migration.c)
target_include_directories(atto_hotload PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
set_target_properties(atto_hotload PROPERTIES
    C_STANDARD 17 C_STANDARD_REQUIRED YES C_EXTENSIONS NO
    POSITION_INDEPENDENT_CODE ON)

include(CTest)
if(BUILD_TESTING)
    add_executable(atto_image_admission_test tests/image_admission_test.c)
    set_target_properties(atto_image_admission_test PROPERTIES C_STANDARD 17 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)
    target_link_libraries(atto_image_admission_test PRIVATE atto_hotload)
    add_test(NAME atto_image_admission_test COMMAND atto_image_admission_test)
    add_executable(atto_actor_image_abi_test tests/actor_image_abi_test.c)
    set_target_properties(atto_actor_image_abi_test PROPERTIES
        C_STANDARD 17 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)
    target_link_libraries(atto_actor_image_abi_test PRIVATE atto_hotload)
    add_test(NAME atto_actor_image_abi_test COMMAND atto_actor_image_abi_test)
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
endif()
