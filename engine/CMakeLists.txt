add_library(falling_engine
    external/glad/src/glad.c

    src/assets/importers/image_importer.cpp
    src/assets/importers/texture_importer.cpp
    src/assets/importers/shader_importer.cpp
    src/assets/importers/model_importer.cpp
    src/assets/asset_manager.cpp
    src/assets/asset_warehouse_service.cpp
    src/assets/asset_metadata_service.cpp
    src/assets/asset_importer_service.cpp

    src/core/application.cpp
    src/core/window_manager.cpp

    src/debug/logger.cpp
    src/debug/profiler.cpp

    src/entities/components/transform.cpp
    src/entities/component_registry.cpp
    src/entities/entity_warehouse.cpp
    src/entities/entity_manager.cpp
    src/entities/tfops.cpp

    src/input/input_manager.cpp

    src/physics/physics_manager.cpp
    src/physics/physics_system.cpp
    src/physics/components/rigidbody.cpp
    src/physics/bvh.cpp
    src/physics/pair_cache.cpp
    src/physics/contact_solver.cpp
    src/physics/narrowphase.cpp

    src/renderer/components/camera.cpp
    src/renderer/components/mesh_renderer.cpp
    src/renderer/renderer.cpp
    src/renderer/material_compiler.cpp
    src/renderer/opengl/opengl_device.cpp

    src/serialization/asset_metadata_serializer.cpp
    src/serialization/jsonarchive.cpp
    src/serialization/serialization_helpers.cpp

    src/tools/entity_extras.cpp

    src/utils/uuid.cpp
    src/utils/random.cpp
    src/utils/time.cpp
    src/utils/transform_utils.cpp
)

add_library(falling::engine ALIAS falling_engine)

target_compile_features(falling_engine PUBLIC cxx_std_20)

target_include_directories(falling_engine
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${CMAKE_CURRENT_SOURCE_DIR}/external
        ${CMAKE_CURRENT_SOURCE_DIR}/external/glad/include
)

target_link_libraries(falling_engine
    PUBLIC
        glm::glm
    PRIVATE
        glfw
        ${CMAKE_DL_LIBS}
)
