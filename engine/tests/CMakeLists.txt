# each test is one file: <name>.cpp
set(TESTS
    asset_metadata_tests
    camera_tests
    component_array_tests
    entity_hierarchy_tests
    material_compiler_tests
    profiler_tests
    script_system_tests
    transform_tests
)

# these test engine internals, so they also need the private headers
set(INTERNAL_TESTS
    bvh_tests
    collider_tests
    contact_solver_tests
    narrowphase_tests
    pair_cache_tests
    physics_tests
    rigidbody_tests
)

foreach(test ${TESTS} ${INTERNAL_TESTS})
    add_executable(${test} ${test}.cpp)
    target_link_libraries(${test} PRIVATE falling::engine)
    target_compile_options(${test} PRIVATE -UNDEBUG) # keep assert() in release builds
    add_test(NAME ${test} COMMAND ${test})
endforeach()

foreach(test ${INTERNAL_TESTS})
    target_include_directories(${test} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../src)
endforeach()
