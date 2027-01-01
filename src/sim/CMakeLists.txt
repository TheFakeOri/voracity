add_library(vor_sim STATIC world.cpp things.cpp glide.cpp lasting.cpp noise.cpp bot.cpp creature.cpp wild.cpp prize.cpp maw.cpp cards.cpp items.cpp relics.cpp pieces.cpp blade.cpp sheath.cpp boulders.cpp ruin.cpp crates.cpp coil.cpp bell.cpp hangar.cpp swarm.cpp clock.cpp court.cpp song.cpp warp.cpp collide.cpp load.cpp notation.cpp notation.h state.cpp sim.h ops.h collide.h trig.h json_reader.h)
target_include_directories(vor_sim PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/.. ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(vor_sim PUBLIC vor_deps)
