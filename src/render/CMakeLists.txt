find_package(Threads REQUIRED)
add_library(vor_render STATIC renderer.cpp gpu.cpp pipelines.cpp models.cpp scene.cpp hide.cpp gltf.cpp lod.cpp shatter.cpp texture.cpp environment.cpp text.cpp vendor.cpp renderer.h
  ${CMAKE_SOURCE_DIR}/third_party/meshoptimizer/allocator.cpp ${CMAKE_SOURCE_DIR}/third_party/meshoptimizer/simplifier.cpp ${CMAKE_SOURCE_DIR}/third_party/meshoptimizer/vcacheoptimizer.cpp)
target_include_directories(vor_render SYSTEM PRIVATE ${CMAKE_SOURCE_DIR}/third_party/meshoptimizer)
target_include_directories(vor_render PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(vor_render PUBLIC GLFW_INCLUDE_NONE PRIVATE VK_NO_PROTOTYPES)
target_link_libraries(vor_render PUBLIC vor_deps glfw PRIVATE Threads::Threads ${CMAKE_DL_LIBS})
if(NOT MSVC)
  set_source_files_properties(texture.cpp PROPERTIES COMPILE_OPTIONS "-O3;-ffast-math")   # compressing textures is most of the loading time
  target_compile_options(vor_render PRIVATE -Wno-missing-field-initializers)  # the usual way to zero Vulkan structs
endif()

# Developer tools, built only when asked for by name.
add_executable(render_probe EXCLUDE_FROM_ALL ${CMAKE_SOURCE_DIR}/tools/render_probe.cpp)
target_link_libraries(render_probe PRIVATE vor_render)
add_executable(bake_font EXCLUDE_FROM_ALL ${CMAKE_SOURCE_DIR}/tools/bake_font.cpp)
target_link_libraries(bake_font PRIVATE vor_deps)
