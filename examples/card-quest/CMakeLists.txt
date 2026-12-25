# 由上层 Cocos2d-x 工程添加本目录。
get_filename_component(root "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
set(classes "${root}/Classes")
set(CARDQUEST_MODULE_REF "" CACHE STRING "联调时统一指定 A/B/C 的提交或分支，例如 origin/integration/base")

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
    # 单独构建检查程序时，主游戏的运行库复制任务不会执行。
    if(runtime_libraries)
        add_custom_command(TARGET ContentCheck POST_BUILD
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different ${runtime_libraries}
                    "$<TARGET_FILE_DIR:ContentCheck>" VERBATIM)
    endif()
endif()

set(output "${CMAKE_BINARY_DIR}/game")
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
    COMMAND "${CMAKE_COMMAND}" -E copy_directory "${root}/Resources/cards" "${output}/$<CONFIG>/Resources/cards"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory "${root}/Resources/ui" "${output}/$<CONFIG>/Resources/ui"
    VERBATIM)
add_dependencies(CardQuest CardQuestAssets)
# 内容检查只需要战斗、冒险规则和资源，可以单独运行。
add_dependencies(ContentCheck CardQuestAssets)
