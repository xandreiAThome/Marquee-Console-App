cmake_minimum_required(VERSION 3.21)
project(csopesy LANGUAGES CXX)

add_executable(marquee
  src/main.cpp
  src/marquee_app.cpp
)

find_package(Curses REQUIRED)

target_compile_features(marquee PRIVATE cxx_std_20)
target_include_directories(marquee PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_include_directories(marquee PRIVATE ${CURSES_INCLUDE_DIRS})
target_link_libraries(marquee PRIVATE ${CURSES_LIBRARIES})

# Stage static assets next to the build output so runtime file access works
# from the binary directory.
add_custom_command(TARGET marquee POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory
          ${CMAKE_SOURCE_DIR}/asset ${CMAKE_BINARY_DIR}/asset
)

target_compile_options(marquee PRIVATE
  $<$<CXX_COMPILER_ID:MSVC>:/W4 /utf-8>
  $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -pedantic>
)
