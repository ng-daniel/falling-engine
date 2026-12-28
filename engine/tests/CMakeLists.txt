add_executable(ecs_component_array_tests
    ecs_component_array_tests.cpp
)

target_link_libraries(ecs_component_array_tests PRIVATE falling::engine)

add_test(NAME ecs_component_array_tests COMMAND ecs_component_array_tests)

add_executable(ecs_hierarchy_tests
    ecs_hierarchy_tests.cpp
)

target_link_libraries(ecs_hierarchy_tests PRIVATE falling::engine)

add_test(NAME ecs_hierarchy_tests COMMAND ecs_hierarchy_tests)

add_executable(transform_tests
    transform_tests.cpp
)

target_link_libraries(transform_tests PRIVATE falling::engine)

add_test(NAME transform_tests COMMAND transform_tests)

add_executable(material_compiler_tests
    material_compiler_tests.cpp
)

target_link_libraries(material_compiler_tests PRIVATE falling::engine)

add_test(NAME material_compiler_tests COMMAND material_compiler_tests)

add_executable(script_system_tests
    script_system_tests.cpp
)

target_link_libraries(script_system_tests PRIVATE falling::engine)

add_test(NAME script_system_tests COMMAND script_system_tests)

add_executable(profiler_tests
    profiler_tests.cpp
)

target_link_libraries(profiler_tests PRIVATE falling::engine)

add_test(NAME profiler_tests COMMAND profiler_tests)

add_executable(bvh_tests
    bvh_tests.cpp
)

target_link_libraries(bvh_tests PRIVATE falling::engine)

add_test(NAME bvh_tests COMMAND bvh_tests)

add_executable(physics_tests
    physics_tests.cpp
)

target_link_libraries(physics_tests PRIVATE falling::engine)

add_test(NAME physics_tests COMMAND physics_tests)

add_executable(pair_cache_tests
    pair_cache_tests.cpp
)

target_link_libraries(pair_cache_tests PRIVATE falling::engine)

add_test(NAME pair_cache_tests COMMAND pair_cache_tests)

add_executable(contact_solver_tests
    contact_solver_tests.cpp
)

target_link_libraries(contact_solver_tests PRIVATE falling::engine)

add_test(NAME contact_solver_tests COMMAND contact_solver_tests)

add_executable(collider_tests
    collider_tests.cpp
)

target_link_libraries(collider_tests PRIVATE falling::engine)

add_test(NAME collider_tests COMMAND collider_tests)

add_executable(narrowphase_tests
    narrowphase_tests.cpp
)

target_link_libraries(narrowphase_tests PRIVATE falling::engine)

add_test(NAME narrowphase_tests COMMAND narrowphase_tests)

add_executable(rigidbody_tests
    rigidbody_tests.cpp
)

target_link_libraries(rigidbody_tests PRIVATE falling::engine)

add_test(NAME rigidbody_tests COMMAND rigidbody_tests)

add_executable(asset_metadata_tests
    asset_metadata_tests.cpp
)

target_link_libraries(asset_metadata_tests PRIVATE falling::engine)

add_test(NAME asset_metadata_tests COMMAND asset_metadata_tests)

add_executable(camera_tests
    camera_tests.cpp
)

target_link_libraries(camera_tests PRIVATE falling::engine)

add_test(NAME camera_tests COMMAND camera_tests)

# these test engine internals, so they also need the private headers
foreach(internal_test bvh_tests collider_tests contact_solver_tests narrowphase_tests pair_cache_tests rigidbody_tests)
    target_include_directories(${internal_test} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../src)
endforeach()
