# "Play Voracity.exe", the small program that downloads the game's files and starts it. See DESIGN.md, "The download".
if(WIN32)
  enable_language(RC)
  add_executable(launcher WIN32 main.cpp download.cpp files.cpp launcher.rc)
  set_target_properties(launcher PROPERTIES OUTPUT_NAME "Play Voracity")
  set_source_files_properties(launcher.rc PROPERTIES OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/launcher.manifest;${CMAKE_CURRENT_SOURCE_DIR}/logo.ttf")
  target_compile_definitions(launcher PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00)
  target_link_libraries(launcher PRIVATE winhttp gdi32 dwmapi)
  if(MINGW)
    target_link_options(launcher PRIVATE -municode -s -static -static-libgcc -static-libstdc++)
  elseif(MSVC)
    target_link_options(launcher PRIVATE /MANIFEST:NO)      # it is in launcher.rc
  endif()
endif()
