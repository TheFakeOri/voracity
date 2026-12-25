add_executable(vor_sim_tests sim_tests.cpp)
target_link_libraries(vor_sim_tests PRIVATE vor_sim)
target_compile_definitions(vor_sim_tests PRIVATE
  VOR_ASSETS="${CMAKE_CURRENT_SOURCE_DIR}/../assets" VOR_TEST_DATA="${CMAKE_CURRENT_SOURCE_DIR}/data" VOR_TEST_TMP="${CMAKE_CURRENT_BINARY_DIR}")
foreach(group load collide move ability cast round determinism bots)
  add_test(NAME sim_${group} COMMAND vor_sim_tests ${group})
endforeach()
