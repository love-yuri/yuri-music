add_subdirectory("${YURI_SOURCE_DIR}" libs/pixel-journey EXCLUDE_FROM_ALL)
target_link_libraries(${PROJECT_NAME} PRIVATE yuri_lib)