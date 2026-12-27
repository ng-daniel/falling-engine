add_executable(demo
    ${CMAKE_CURRENT_SOURCE_DIR}/main.cpp
)

target_include_directories(demo PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(demo PRIVATE
    falling::engine
)