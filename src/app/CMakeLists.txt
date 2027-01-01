add_executable(voracity
  main.cpp options.cpp platform.cpp input.cpp gamepad.cpp pad_reader.cpp pad_aim.cpp script.cpp view_camera.cpp flat_view.cpp maw_view.cpp content.cpp
  animator.cpp kit.cpp actor.cpp manner.cpp bearing.cpp ailments.cpp life.cpp props.cpp rift.cpp serpent.cpp middle_view.cpp replay.cpp lesson.cpp lesson_view.cpp progress.cpp effects.cpp wreckage.cpp tool_effects.cpp warp_effects.cpp eyes.cpp game.cpp hud.cpp song_view.cpp song_effects.cpp choir.cpp band.cpp menu.cpp online_menu.cpp sounds.cpp moments.cpp speed.cpp settings.cpp bindings.cpp
  ui.cpp roster.cpp stage.cpp ability_info.cpp pages.cpp front.cpp shop.cpp build_pages.cpp build_sheet.cpp builds.cpp text_field.cpp draft.cpp fusions.cpp hangar_view.cpp wing.cpp swarm_view.cpp midges.cpp clock_view.cpp past_view.cpp court_view.cpp lies.cpp pendulum.cpp bell_view.cpp imbue.cpp match_stats.cpp relic_view.cpp)
target_link_libraries(voracity PRIVATE vor_net vor_sim vor_render vor_audio vor_deps glfw)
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

# Valve's library isn't part of the project. If somebody put it into the main folder, it goes next to the game.
if(WIN32 AND EXISTS ${CMAKE_SOURCE_DIR}/steam_api64.dll)
  add_custom_command(TARGET voracity POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_SOURCE_DIR}/steam_api64.dll $<TARGET_FILE_DIR:voracity>)
endif()

# A target of its own rather than a post-build step, so changed assets are copied even when nothing is relinked.
if(EXISTS ${CMAKE_SOURCE_DIR}/assets)
  add_custom_target(voracity_assets ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/assets $<TARGET_FILE_DIR:voracity>/assets
    COMMENT "Copying assets next to the executable")
  add_dependencies(voracity voracity_assets)
endif()

# Developer tool, built only when asked for by name.
add_executable(map_view EXCLUDE_FROM_ALL ${CMAKE_SOURCE_DIR}/tools/map_view.cpp maw_view.cpp)
target_include_directories(map_view PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(map_view PRIVATE vor_render vor_sim)
