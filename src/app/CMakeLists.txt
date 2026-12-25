add_executable(voracity
  main.cpp options.cpp platform.cpp input.cpp script.cpp view_camera.cpp content.cpp
  animator.cpp kit.cpp actor.cpp props.cpp effects.cpp game.cpp hud.cpp menu.cpp)
target_link_libraries(voracity PRIVATE vor_sim vor_render vor_deps glfw)
target_compile_definitions(voracity PRIVATE GLFW_INCLUDE_NONE VOR_SOURCE_ASSETS="${CMAKE_SOURCE_DIR}/assets")

if(WIN32)
  set_target_properties(voracity PROPERTIES WIN32_EXECUTABLE ON)
  target_compile_definitions(voracity PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
  if(MINGW)
    # The manifest selects UTF-8 for narrow paths, so the game also runs from folders with non-Latin names.
    enable_language(RC)
    target_sources(voracity PRIVATE voracity.rc)
    set_source_files_properties(voracity.rc PROPERTIES OBJECT_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/voracity.manifest)
    target_link_options(voracity PRIVATE -static -static-libgcc -static-libstdc++)
  elseif(MSVC)
    target_sources(voracity PRIVATE voracity.manifest)
    target_link_options(voracity PRIVATE /ENTRY:mainCRTStartup)
    set_target_properties(voracity PROPERTIES MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
  endif()
endif()

# A target of its own rather than a post-build step, so changed assets are copied even when nothing is relinked.
if(EXISTS ${CMAKE_SOURCE_DIR}/assets)
  add_custom_target(voracity_assets ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/assets $<TARGET_FILE_DIR:voracity>/assets
    COMMENT "Copying assets next to the executable")
  add_dependencies(voracity voracity_assets)
endif()
