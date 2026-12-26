add_executable(spritesheet_tests SpriteSheetTests.cpp)

target_link_libraries(spritesheet_tests PRIVATE engine)
target_compile_definitions(spritesheet_tests PRIVATE
    CASS_TEST_ASSETS_DIR="${CMAKE_SOURCE_DIR}/app/assets"
)
add_dependencies(spritesheet_tests copy_shaders)

add_test(NAME spritesheet_tests COMMAND spritesheet_tests)

add_executable(physics_world_tests PhysicsWorldTests.cpp)
target_link_libraries(physics_world_tests PRIVATE engine)
add_test(NAME physics_world_tests COMMAND physics_world_tests)

add_executable(level_tests Level2DTests.cpp)
target_link_libraries(level_tests PRIVATE engine)
add_test(NAME level_tests COMMAND level_tests)

add_executable(physics_allocation_tests PhysicsAllocationTests.cpp)
target_link_libraries(physics_allocation_tests PRIVATE engine)
add_test(NAME physics_allocation_tests COMMAND physics_allocation_tests)

add_executable(engine_integration_tests EngineIntegrationTests.cpp)
target_link_libraries(engine_integration_tests PRIVATE engine)
target_compile_definitions(engine_integration_tests PRIVATE
    CASS_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
)
add_test(NAME engine_integration_tests COMMAND engine_integration_tests)

add_executable(physics_benchmark PhysicsBenchmark.cpp)
target_link_libraries(physics_benchmark PRIVATE engine)
