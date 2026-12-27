add_executable(demo
    ${CMAKE_CURRENT_SOURCE_DIR}/main.cpp
)

target_include_directories(demo PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(demo PRIVATE
    falling::engine
)

# Regenerates include/generated/asset_ids.h. Run manually after changing assets.
# Asset paths are saved in the .meta files exactly as given here, so the working
# directory and asset path must match the ones the demo uses.
if(FALLING_BUILD_TOOLS)
    add_custom_target(demo_asset_ids
        COMMAND asset_header_generator
            ./examples/demo/assets
            ./examples/demo/include/generated
        WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
        VERBATIM
    )
endif()
