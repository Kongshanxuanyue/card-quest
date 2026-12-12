# 主工程先创建 cocos2d 构建目标，再添加此目录。
set(cardquest_root "${CMAKE_CURRENT_LIST_DIR}/../..")
# 已合并的模块直接从工作区编译；分支尚未合并时，只把最近 fetch 的源码解到构建目录。
function(practice_team_module output directory branch entry)
    set(module_dir "${cardquest_root}/Classes/${directory}")
    if(EXISTS "${module_dir}/${entry}")
        set(${output} "${module_dir}" PARENT_SCOPE)
        return()
    endif()
    find_package(Git REQUIRED)
    execute_process(COMMAND "${GIT_EXECUTABLE}" rev-parse --verify "refs/remotes/origin/${branch}^{commit}"
        WORKING_DIRECTORY "${cardquest_root}" OUTPUT_VARIABLE revision OUTPUT_STRIP_TRAILING_WHITESPACE
        COMMAND_ERROR_IS_FATAL ANY)
    set(snapshot "${CMAKE_CURRENT_BINARY_DIR}/team/${revision}")
    set(module_dir "${snapshot}/Classes/${directory}")
    if(NOT EXISTS "${snapshot}/${directory}.ready")
        file(MAKE_DIRECTORY "${snapshot}")
        set(archive "${snapshot}/${directory}.tar")
        execute_process(COMMAND "${GIT_EXECUTABLE}" archive "--output=${archive}" "${revision}" "Classes/${directory}"
            WORKING_DIRECTORY "${cardquest_root}" COMMAND_ERROR_IS_FATAL ANY)
        file(ARCHIVE_EXTRACT INPUT "${archive}" DESTINATION "${snapshot}")
        file(TOUCH "${snapshot}/${directory}.ready")
    endif()
    message(STATUS "BellStrikePractice: ${branch} @ ${revision}")
    set(${output} "${module_dir}" PARENT_SCOPE)
endfunction()

practice_team_module(battle_dir content feat/base-battle Battle.cpp)
practice_team_module(run_dir world feat/base-run-map Run.cpp)
practice_team_module(net_dir network feat/base-net-lobby NetSession.cpp)

# B 的正式敌人目录可用时直接使用；此前只给单人试玩提供开局生成地图所需的铜钟编号。
if(EXISTS "${run_dir}/EnemyCatalog.cpp")
    set(enemy_catalog "${run_dir}/EnemyCatalog.cpp")
else()
    set(enemy_catalog PracticeEnemyPool.cpp)
endif()
add_executable(BellStrikePractice
    main.cpp
    CardBook.cpp
    CardTrial.cpp
    HandView.cpp
    "${run_dir}/Run.cpp"
    "${enemy_catalog}"
    "${cardquest_root}/Classes/framework/MainMenu.cpp"
    "${cardquest_root}/Classes/framework/RewardScene.cpp"
    "${cardquest_root}/Classes/content/Content.cpp"
    "${cardquest_root}/Classes/framework/SceneUtil.cpp")
# 大厅与战斗消息来自同一版 C 分支。只编译已有的完整入口，旧分支仍可运行单人试玩。
if(EXISTS "${net_dir}/LobbyScene.cpp" AND EXISTS "${net_dir}/BattleNet.cpp")
    target_sources(BellStrikePractice PRIVATE
        CoopScene.cpp CoopTrial.cpp
        "${net_dir}/LobbyScene.cpp" "${net_dir}/BattleNet.cpp"
        "${net_dir}/NetSession.cpp" "${net_dir}/NetCommon.cpp"
        "${net_dir}/NetClient.cpp" "${net_dir}/NetHost.cpp")
    target_compile_definitions(BellStrikePractice PRIVATE CARDQUEST_HAS_LOBBY)
    if(WIN32)
        target_link_libraries(BellStrikePractice PRIVATE ws2_32)
    endif()
endif()
target_include_directories(BellStrikePractice PRIVATE "${run_dir}" "${run_dir}/.." "${net_dir}/.." "${cardquest_root}/Classes")
target_link_libraries(BellStrikePractice PRIVATE cocos2d)
use_cocos2dx_compile_define(BellStrikePractice)
if(MSVC)
    target_compile_options(BellStrikePractice PRIVATE /utf-8)
endif()
set_target_properties(BellStrikePractice PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/practice")
# 每次构建都复制资源，确保只修改卡牌数据或图片时也能更新试玩目录。
add_custom_target(BellStrikeAssets
    COMMAND "${CMAKE_COMMAND}" -E copy_directory
        "${cardquest_root}/Resources/cards" "${CMAKE_BINARY_DIR}/practice/$<CONFIG>/Resources/cards"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory
        "${cardquest_root}/Resources/practice" "${CMAKE_BINARY_DIR}/practice/$<CONFIG>/Resources/practice"
    VERBATIM)
add_dependencies(BellStrikePractice BellStrikeAssets)

# 显式构建这个目标即可验证卡表和试玩结算；测试与试玩共用同一份资源和运行库。
add_executable(HerbalistRewardsCheck EXCLUDE_FROM_ALL tests/HerbalistRewards.cpp
    CardTrial.cpp CoopTrial.cpp "${cardquest_root}/Classes/content/Content.cpp"
    "${battle_dir}/Battle.cpp" "${battle_dir}/BattleDeck.cpp" "${run_dir}/Run.cpp" "${enemy_catalog}")
target_include_directories(HerbalistRewardsCheck PRIVATE "${run_dir}" "${run_dir}/.." "${cardquest_root}/Classes")
target_link_libraries(HerbalistRewardsCheck PRIVATE cocos2d)
use_cocos2dx_compile_define(HerbalistRewardsCheck)
if(MSVC)
    target_compile_options(HerbalistRewardsCheck PRIVATE /utf-8)
    target_link_options(HerbalistRewardsCheck PRIVATE /NODEFAULTLIB:LIBCMT /NODEFAULTLIB:LIBCMTD)
endif()
set_target_properties(HerbalistRewardsCheck PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/practice")
# 单独构建测试时也先准备完整的试玩目录，包括由上层工程随试玩程序部署的 Windows 运行库。
add_dependencies(HerbalistRewardsCheck BellStrikePractice)
