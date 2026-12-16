add_executable(app main.cpp)

target_link_libraries(app PRIVATE engine cass::physics)
add_dependencies(app copy_shaders)

file(GLOB_RECURSE APP_ASSETS CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/*"
)

set(APP_ASSET_COPY_COMMANDS)
foreach(asset IN LISTS APP_ASSETS)
    file(RELATIVE_PATH asset_relative_path
        "${CMAKE_CURRENT_SOURCE_DIR}/assets"
        "${asset}"
    )
    get_filename_component(asset_relative_directory "${asset_relative_path}" DIRECTORY)

    list(APPEND APP_ASSET_COPY_COMMANDS
        COMMAND ${CMAKE_COMMAND} -E make_directory
            "$<TARGET_FILE_DIR:app>/assets/${asset_relative_directory}"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${asset}"
            "$<TARGET_FILE_DIR:app>/assets/${asset_relative_path}"
    )
endforeach()

add_custom_target(copy_assets ALL
    ${APP_ASSET_COPY_COMMANDS}
    COMMENT "Copying changed app assets"
    VERBATIM
)
add_dependencies(app copy_assets)
