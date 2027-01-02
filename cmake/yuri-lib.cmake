add_subdirectory("${YURI_SOURCE_DIR}" libs/yuri-ui EXCLUDE_FROM_ALL)
target_link_libraries(${PROJECT_NAME} PRIVATE yuri_lib)