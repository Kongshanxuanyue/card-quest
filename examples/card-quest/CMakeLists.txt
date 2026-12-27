# 可单独配置 D 的 Win64 入口，也可由已有 cocos2d 目标的上层工程引入。
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    cmake_minimum_required(VERSION 3.20)
    project(CardQuestDesktop LANGUAGES C CXX)
    if(NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
        message(FATAL_ERROR "CardQuest Desktop requires MSVC x64")
    endif()
    set(COCOS2DX_ROOT_PATH "" CACHE PATH "Cocos2d-x 4.0 Win64 SDK")
    if(NOT EXISTS "${COCOS2DX_ROOT_PATH}/cocos/CMakeLists.txt")
        message(FATAL_ERROR "Set -DCOCOS2DX_ROOT_PATH to the Cocos2d-x Win64 SDK directory")
    endif()
    # Win64 依赖在配置时选择库目录，Debug 和 Release 必须分开配置。
    if(NOT CMAKE_BUILD_TYPE)
        set(CMAKE_BUILD_TYPE Release)
    endif()
    if(CMAKE_CONFIGURATION_TYPES)
        set(CMAKE_CONFIGURATION_TYPES "${CMAKE_BUILD_TYPE}")
    endif()
    set(X64 ON)
    add_compile_options($<$<COMPILE_LANGUAGE:CXX>:/Zc:__cplusplus>)
    add_compile_definitions(_CRT_SECURE_NO_WARNINGS _ENABLE_EXTENDED_ALIGNED_STORAGE)
    list(PREPEND CMAKE_MODULE_PATH "${COCOS2DX_ROOT_PATH}/cmake/Modules")
    include(CocosBuildSet)
    add_subdirectory("${COCOS2DX_ROOT_PATH}/cocos" "${ENGINE_BINARY_PATH}/cocos/core")
    # SDK 的 /Yu 和 /Yc 只在 VS 工程里自动排序，Ninja 需要明确头文件依赖。
    if(CMAKE_GENERATOR MATCHES "Ninja")
        set_property(TARGET cocos2d PROPERTY COMPILE_FLAGS "")
        set_source_files_properties("${COCOS2DX_ROOT_PATH}/cocos/precheader.cpp"
            TARGET_DIRECTORY cocos2d PROPERTIES COMPILE_FLAGS "")
        target_precompile_headers(cocos2d PRIVATE "${COCOS2DX_ROOT_PATH}/cocos/precheader.h")
    endif()
    file(GLOB runtime_libraries
        "${COCOS2DX_ROOT_PATH}/external/*/prebuilt/win64/*.dll"
        "${COCOS2DX_ROOT_PATH}/external/win64-specific/*/prebuilt/*.dll")
endif()

get_filename_component(root "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
set(classes "${root}/Classes")
set(CARDQUEST_MODULE_REF "" CACHE STRING "联调时统一指定 A/B/C 的提交或分支，例如 origin/feat/base-net-lobby")

# 按模块取同一提交的源码和头文件。独立分支使用构建目录中的快照，不改动工作区。
function(resolve_module out folder branch entry)
    if(NOT CARDQUEST_MODULE_REF AND EXISTS "${classes}/${folder}/${entry}")
        set(${out} "${classes}/${folder}" PARENT_SCOPE)
        return()
    endif()
    find_package(Git REQUIRED)
    set(ref "origin/feat/base-${branch}")
    if(CARDQUEST_MODULE_REF)
        set(ref "${CARDQUEST_MODULE_REF}")
    endif()
    execute_process(COMMAND "${GIT_EXECUTABLE}" rev-parse --verify "${ref}^{commit}"
        WORKING_DIRECTORY "${root}" OUTPUT_VARIABLE rev OUTPUT_STRIP_TRAILING_WHITESPACE
        COMMAND_ERROR_IS_FATAL ANY)
    set(dir "${CMAKE_CURRENT_BINARY_DIR}/modules/${rev}")
    set(files "Classes/${folder}")
    if(folder STREQUAL "content")
        set(files "Classes/content/Battle*")
    endif()
    if(NOT EXISTS "${dir}/${folder}.ready")
        file(MAKE_DIRECTORY "${dir}")
        execute_process(COMMAND "${GIT_EXECUTABLE}" archive "--output=${dir}/${folder}.tar" "${rev}" "${files}"
            WORKING_DIRECTORY "${root}" COMMAND_ERROR_IS_FATAL ANY)
        file(ARCHIVE_EXTRACT INPUT "${dir}/${folder}.tar" DESTINATION "${dir}")
        file(TOUCH "${dir}/${folder}.ready")
    endif()
    message(STATUS "CardQuest ${branch} ${rev}")
    set(${out} "${dir}/Classes/${folder}" PARENT_SCOPE)
endfunction()

resolve_module(battle content battle BattleFlow.cpp)
resolve_module(world world run-map EnemyCatalog.cpp)
resolve_module(net network net-lobby LobbyScene.cpp)

set(ui "${classes}/framework")
set(rules "${classes}/content/Content.cpp" "${battle}/Battle.cpp" "${battle}/BattleDeck.cpp"
    "${world}/Run.cpp" "${world}/EnemyCatalog.cpp")

add_executable(CardQuest main.cpp ${rules}
    "${battle}/BattleFlow.cpp" "${battle}/BattleScene.cpp" "${world}/MapScene.cpp"
    "${world}/MapSceneNet.cpp" "${world}/MenuScenes.cpp"
    "${net}/LobbyScene.cpp" "${net}/Discovery.cpp" "${net}/NetStatusOverlay.cpp" "${net}/Protocol.cpp"
    "${net}/MapNet.cpp" "${net}/BattleNet.cpp" "${net}/RewardNet.cpp"
    "${net}/NetSession.cpp" "${net}/NetCommon.cpp" "${net}/NetClient.cpp" "${net}/NetHost.cpp"
    "${ui}/MainMenu.cpp" "${ui}/RewardScene.cpp" "${ui}/SceneUtil.cpp" "${ui}/Gallery.cpp")
add_executable(ContentCheck EXCLUDE_FROM_ALL tests/ContentCheck.cpp ${rules})
if(WIN32)
    target_link_libraries(CardQuest PRIVATE ws2_32)
endif()

set(output "${CMAKE_BINARY_DIR}/game/$<CONFIG>")
foreach(target CardQuest ContentCheck)
    target_include_directories(${target} PRIVATE "${battle}" "${battle}/.." "${world}/.." "${net}/.."
        "${classes}" "${classes}/content")
    target_link_libraries(${target} PRIVATE cocos2d)
    use_cocos2dx_compile_define(${target})
    set_target_properties(${target} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${output}")
    if(MSVC)
        target_compile_options(${target} PRIVATE /utf-8)
        target_link_options(${target} PRIVATE /NODEFAULTLIB:LIBCMT /NODEFAULTLIB:LIBCMTD)
    endif()
endforeach()

# 数据表和贴图可单独更新，因此每次构建都同步资源。
add_custom_target(CardQuestAssets
    COMMAND "${CMAKE_COMMAND}" -E copy_directory "${root}/Resources/cards" "${output}/Resources/cards"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory "${root}/Resources/ui" "${output}/Resources/ui"
    VERBATIM)
if(WIN32 AND runtime_libraries)
    add_custom_command(TARGET CardQuestAssets POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different ${runtime_libraries} "${output}" VERBATIM)
endif()
add_dependencies(CardQuest CardQuestAssets)
add_dependencies(ContentCheck CardQuestAssets)
