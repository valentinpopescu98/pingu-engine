add_executable(pingu-tests regression.cpp)
target_link_libraries(pingu-tests PRIVATE pingu-core)
add_dependencies(pingu-tests pingu-engine)
if(WIN32)
    add_custom_command(TARGET pingu-tests POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${_runtime_dlls} "$<TARGET_FILE_DIR:pingu-tests>"
        COMMAND_EXPAND_LISTS VERBATIM)
else()
    add_custom_command(TARGET pingu-tests POST_BUILD
        COMMAND "${PATCHELF_EXECUTABLE}" --set-rpath "$<TARGET_FILE_DIR:pingu-engine>/lib" "$<TARGET_FILE:pingu-tests>"
        VERBATIM)
endif()

function(regression name label)
    set(work "${CMAKE_CURRENT_BINARY_DIR}/work/${name}")
    file(MAKE_DIRECTORY "${work}")
    add_test(NAME ${name} COMMAND pingu-tests ${name} "${PROJECT_SOURCE_DIR}")
    set_tests_properties(${name} PROPERTIES WORKING_DIRECTORY "${work}" LABELS "${label}" TIMEOUT 30)
endfunction()

foreach(test IN ITEMS collisions camera geometry particles files xml lua image world scene_assets scene_edits scene_store project_files
                      frustum_planes camera_turn unequal_radii particle_motion lua_recovery lua_bindings lua_validation lua_gameplay lua_reload bounds_planes bounds_camera
                      input_edges input_routing input_replay)
    regression(${test} cpu)
endforeach()
# Exercise the staged script using the same relative path as World.
set_tests_properties(lua PROPERTIES WORKING_DIRECTORY "$<TARGET_FILE_DIR:pingu-engine>")
option(PINGU_GL_TESTS "Run tests requiring an OpenGL 3.3 display" OFF)
if(PINGU_GL_TESTS)
    foreach(test IN ITEMS buffers shaders lighting model texture particle_gpu gui fixed_hud lua_hud photo_mode
                          hierarchy hierarchy_hud hierarchy_pixels project_hud placement project_rendering siblings parent_transform transforms collision_render materials ambient_scene demo_scene mesh_materials
                          context_restart idle_input frame_clock import_recovery
                          texture_rows light_pixels particle_interpolation culled_draw input_callbacks)
        regression(${test} gl)
    endforeach()
endif()
