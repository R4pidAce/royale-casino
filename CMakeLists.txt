cmake_minimum_required(VERSION 3.16)
project(Blackjack VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Threads REQUIRED)

add_library(blackjack_engine STATIC
  src/card.cpp
  src/hand.cpp
  src/strategy.cpp
  src/game.cpp
  src/simulator.cpp
  src/roulette.cpp
  src/poker_eval.cpp
  src/poker.cpp)
target_include_directories(blackjack_engine PUBLIC src)

set(BLACKJACK_APP_SOURCES src/main.cpp src/api.cpp src/api_games.cpp src/http_server.cpp)
if(WIN32)
  list(APPEND BLACKJACK_APP_SOURCES src/window_win.cpp assets/app.rc)
endif()

# Blackjack: the game, in its own native window (Windows) / default browser (elsewhere).
add_executable(Blackjack ${BLACKJACK_APP_SOURCES})
# blackjack-cli: same program with a console, for --simulate, --help and server-only use.
add_executable(blackjack-cli ${BLACKJACK_APP_SOURCES})

foreach(app Blackjack blackjack-cli)
  target_link_libraries(${app} PRIVATE blackjack_engine Threads::Threads)
  if(WIN32)
    target_include_directories(${app} PRIVATE third_party/WebView2)
    target_link_libraries(${app} PRIVATE ws2_32 ole32 gdi32 user32 dwmapi uuid)
    if(MINGW)
      target_link_options(${app} PRIVATE -static)
    endif()
    # Copy the web client and WebView2 loader next to the executables so they run from anywhere.
    add_custom_command(TARGET ${app} POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/web $<TARGET_FILE_DIR:${app}>/web
      COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_SOURCE_DIR}/third_party/WebView2/WebView2Loader.dll $<TARGET_FILE_DIR:${app}>)
  else()
    add_custom_command(TARGET ${app} POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/web $<TARGET_FILE_DIR:${app}>/web)
  endif()
endforeach()

if(WIN32)
  target_compile_definitions(Blackjack PRIVATE BJ_WINDOWED)
  if(MSVC)
    set_target_properties(Blackjack PROPERTIES WIN32_EXECUTABLE ON LINK_FLAGS "/ENTRY:mainCRTStartup")
  else()
    target_link_options(Blackjack PRIVATE -mwindows)
  endif()
endif()
enable_testing()
add_executable(test_engine tests/test_engine.cpp)
target_link_libraries(test_engine PRIVATE blackjack_engine)
add_test(NAME engine COMMAND test_engine)

if(MSVC)
  target_compile_options(blackjack_engine PRIVATE /W4)
else()
  target_compile_options(blackjack_engine PRIVATE -Wall -Wextra -Wpedantic)
endif()
