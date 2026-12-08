# 主工程先创建 cocos2d 构建目标，再添加此目录。
set(cardquest_root "${CMAKE_CURRENT_LIST_DIR}/../..")
# 使用 B 模块的 Run.cpp。分支合并前，从本地 Git 仓库的指定提交读取该文件。
set(run_source "${cardquest_root}/Classes/world/Run.cpp")
if(NOT EXISTS "${run_source}")
    find_package(Git REQUIRED)
    set(run_source "${CMAKE_CURRENT_BINARY_DIR}/Run.cpp")
    execute_process(COMMAND "${GIT_EXECUTABLE}" show
        "869a3f692e887614c3ecc1d6d6ce264f664ed3e8:Classes/world/Run.cpp"
        WORKING_DIRECTORY "${cardquest_root}" OUTPUT_FILE "${run_source}" RESULT_VARIABLE run_status)
    if(NOT run_status EQUAL 0)
        message(FATAL_ERROR "Fetch origin feat/base-run-map to build the single-player opening.")
    endif()
endif()
# 把试玩入口、卡牌演练、菜单和数据查询一起编入同一程序，选人开局调用的 Run 实现由上方选定。
add_executable(BellStrikePractice
    main.cpp
    CardBook.cpp
    CardTrial.cpp
    "${run_source}"
    "${cardquest_root}/Classes/framework/MainMenu.cpp"
    "${cardquest_root}/Classes/framework/RewardScene.cpp"
    "${cardquest_root}/Classes/content/Content.cpp"
    "${cardquest_root}/Classes/framework/SceneUtil.cpp")
target_include_directories(BellStrikePractice PRIVATE "${cardquest_root}/Classes" "${cardquest_root}/Classes/world")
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
