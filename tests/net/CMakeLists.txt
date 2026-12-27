cmake_minimum_required(VERSION 3.15)
project(CardQuestNetTests LANGUAGES CXX)

enable_testing()
set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(MSVC)
  add_compile_options(/utf-8)
endif()

set(classes_dir "${CMAKE_CURRENT_SOURCE_DIR}/../../Classes")
set(network_dir "${classes_dir}/network")
set(content_dir "${classes_dir}/content")
set(world_dir "${classes_dir}/world")

if(WIN32)
  set(net_libs ws2_32)
endif()

# 纯协议/分帧测试，不依赖真实 socket 连接。
add_library(net_common_test STATIC
  "${network_dir}/NetCommon.cpp"
)
target_include_directories(net_common_test PUBLIC "${classes_dir}")
if(WIN32)
  target_link_libraries(net_common_test PUBLIC ${net_libs})
endif()
add_executable(line_buffer_test line_buffer_test.cpp)
target_link_libraries(line_buffer_test PRIVATE net_common_test)
add_test(NAME net.line_buffer COMMAND line_buffer_test)
set_tests_properties(net.line_buffer PROPERTIES TIMEOUT 15)

add_executable(protocol_test protocol_test.cpp "${network_dir}/Protocol.cpp")
target_include_directories(protocol_test PRIVATE "${classes_dir}")
target_link_libraries(protocol_test PRIVATE net_common_test)
add_test(NAME net.protocol COMMAND protocol_test)
set_tests_properties(net.protocol PROPERTIES TIMEOUT 15)

# 会话、传输与房间发现，使用本机回环端口。
add_library(net_transport_test STATIC
  "${network_dir}/NetCommon.cpp"
  "${network_dir}/Protocol.cpp"
  "${network_dir}/NetHost.cpp"
  "${network_dir}/NetClient.cpp"
  "${network_dir}/NetSession.cpp"
)
target_include_directories(net_transport_test PUBLIC "${classes_dir}")
if(WIN32)
  target_link_libraries(net_transport_test PUBLIC ${net_libs})
endif()

foreach(name IN ITEMS session transport)
  add_executable(${name}_test ${name}_test.cpp)
  target_link_libraries(${name}_test PRIVATE net_transport_test)
  add_test(NAME net.${name} COMMAND ${name}_test)
  set_tests_properties(net.${name} PROPERTIES TIMEOUT 30)
endforeach()

add_executable(discovery_test discovery_test.cpp
  "${network_dir}/Discovery.cpp"
  "${network_dir}/NetCommon.cpp"
)
target_include_directories(discovery_test PRIVATE "${classes_dir}")
if(WIN32)
  target_link_libraries(discovery_test PRIVATE ${net_libs})
endif()
add_test(NAME net.discovery COMMAND discovery_test)
set_tests_properties(net.discovery PROPERTIES TIMEOUT 30)

# 联机房间同步与奖励铜钱回归：链接 B 的 Run、敌人池，
# 以及不依赖 cocos2d-x 的轻量内容桩（真实 Content.cpp 需要引擎文件系统）。
add_executable(room_sync_test room_sync_test.cpp
  content_test_catalog.cpp
  "${world_dir}/Run.cpp"
  "${world_dir}/EnemyCatalog.cpp"
  "${network_dir}/Protocol.cpp"
  "${network_dir}/NetCommon.cpp"
)
target_include_directories(room_sync_test PRIVATE "${classes_dir}")
if(WIN32)
  target_link_libraries(room_sync_test PRIVATE ${net_libs})
endif()
add_test(NAME net.room_sync COMMAND room_sync_test)
set_tests_properties(net.room_sync PROPERTIES TIMEOUT 30)

# 房间离店等待回归：在线时等 ROOM_STATE，掉线才 4 秒兜底。
add_executable(room_leave_test room_leave_test.cpp
  content_test_catalog.cpp
  "${world_dir}/Run.cpp"
  "${world_dir}/EnemyCatalog.cpp"
  "${network_dir}/NetCommon.cpp"
)
target_include_directories(room_leave_test PRIVATE "${classes_dir}")
if(WIN32)
  target_link_libraries(room_leave_test PRIVATE ${net_libs})
endif()
add_test(NAME net.room_leave COMMAND room_leave_test)
set_tests_properties(net.room_leave PROPERTIES TIMEOUT 30)
