add_library(vor_sim STATIC world.cpp bot.cpp collide.cpp load.cpp sim.h ops.h collide.h json_reader.h)
target_include_directories(vor_sim PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/.. ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(vor_sim PUBLIC vor_deps)
