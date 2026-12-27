cmake_minimum_required(VERSION 3.15)
project(CardQuestBattleTests LANGUAGES CXX)

enable_testing()
set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(MSVC)
  add_compile_options(/utf-8)
endif()

set(content_dir "${CMAKE_CURRENT_SOURCE_DIR}/../../Classes/content")
add_library(battle_test_core STATIC
  "${content_dir}/Battle.cpp"
  "${content_dir}/BattleDeck.cpp"
  card_test_catalog.cpp
  enemy_test_catalog.cpp
  relic_test_catalog.cpp
)
target_include_directories(battle_test_core PUBLIC "${content_dir}")

foreach(name IN ITEMS
    setup opening_draw hand start reshuffle relic_start enemy_start
    basic_combat card_draw poison effects snapshot piles
    replay rejected_actions turn_order intent_display combat_log)
  add_executable(${name}_test ${name}_test.cpp)
  target_link_libraries(${name}_test PRIVATE battle_test_core)
  add_test(NAME battle.${name} COMMAND ${name}_test)
  set_tests_properties(battle.${name} PROPERTIES TIMEOUT 10)
endforeach()
