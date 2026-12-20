#/****************************************************************************
# Copyright (c) 2013-2014 cocos2d-x.org
# Copyright (c) 2015-2017 Chukong Technologies Inc.
#
# http://www.cocos2d-x.org
#
# Permission is hereby granted, free of charge, to any person obtaining a copy
# of this software and associated documentation files (the "Software"), to deal
# in the Software without restriction, including without limitation the rights
# to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
# copies of the Software, and to permit persons to whom the Software is
# furnished to do so, subject to the following conditions:

# The above copyright notice and this permission notice shall be included in
# all copies or substantial portions of the Software.

# THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
# IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
# FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
# AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
# LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
# OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
# THE SOFTWARE.
# ****************************************************************************/

cmake_minimum_required(VERSION 3.6)

set(APP_NAME CardQuest)

project(${APP_NAME})

if(XCODE)
    if(NOT DEFINED CMAKE_XCODE_ATTRIBUTE_IPHONEOS_DEPLOYMENT_TARGET)
        SET (CMAKE_XCODE_ATTRIBUTE_IPHONEOS_DEPLOYMENT_TARGET 8.0)
    endif()
endif()

if(NOT DEFINED BUILD_ENGINE_DONE) # to test ${APP_NAME} into root project
    # cocos2d-x 引擎不放在仓库内：优先使用 -DCOCOS2DX_ROOT_PATH=<路径> 或环境变量 COCOS2DX_ROOT，
    # 都没有时退回项目内 cocos2d 目录（与 cocos new 生成的结构一致）
    if(NOT COCOS2DX_ROOT_PATH)
        if(DEFINED ENV{COCOS2DX_ROOT})
            set(COCOS2DX_ROOT_PATH "$ENV{COCOS2DX_ROOT}" CACHE PATH "cocos2d-x 引擎根目录")
        else()
            set(COCOS2DX_ROOT_PATH ${CMAKE_CURRENT_SOURCE_DIR}/cocos2d)
        endif()
    endif()
    set(CMAKE_MODULE_PATH ${COCOS2DX_ROOT_PATH}/cmake/Modules/)

    include(CocosBuildSet)
    add_subdirectory(${COCOS2DX_ROOT_PATH}/cocos ${ENGINE_BINARY_PATH}/cocos/core)
endif()

# Android 侧显式使用 C++14：数据表依赖“带默认成员初始化的聚合初始化”。
# 仅对 Android 生效，Windows 仍沿用原有编译标准。
if(ANDROID)
    set(CMAKE_CXX_STANDARD 14)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
endif()

# record sources, headers, resources...
set(GAME_SOURCE)
set(GAME_HEADER)

set(GAME_RES_FOLDER
    "${CMAKE_CURRENT_SOURCE_DIR}/Resources"
    )
if(APPLE OR WINDOWS)
    cocos_mark_multi_resources(common_res_files RES_TO "Resources" FOLDERS ${GAME_RES_FOLDER})
endif()

# add cross-platforms source files and header files 
# 源码按功能分为四个目录：
#   framework 基础实现 / network 联机 / content 角色遗物道具卡牌 / world 地图怪物
# [C集成-05] C（刘建韬）：集成构建。
# UI、Content、Gallery 源文件和 Resources 资源来自 D（谢柯）的
# feat/base-content-ui 分支；A/B/C 模块按各自分支合入。
list(APPEND GAME_SOURCE
     main.cpp
     # [C集成-05] A（宋品宣）：战斗与卡牌
     Classes/content/Battle.cpp
     Classes/content/BattleDeck.cpp
     Classes/content/BattleScene.cpp
     Classes/content/BattleFlow.cpp
     # [C集成-05] B（杨舸帆）：冒险与地图
     Classes/world/Run.cpp
     Classes/world/MapScene.cpp
     Classes/world/MapSceneNet.cpp
     Classes/world/EnemyCatalog.cpp
     Classes/world/MenuScenes.cpp
     # [C集成-05] C（刘建韬）：联机与平台
     Classes/network/LobbyScene.cpp
     Classes/network/Discovery.cpp
     Classes/network/NetClient.cpp
     Classes/network/NetCommon.cpp
     Classes/network/NetHost.cpp
     Classes/network/NetSession.cpp
     Classes/network/NetStatusOverlay.cpp
     Classes/network/Protocol.cpp
     Classes/network/BattleNet.cpp
     Classes/network/MapNet.cpp
     Classes/network/RewardNet.cpp
     # [C集成-05] D（谢柯）：内容与界面
     Classes/content/Content.cpp
     Classes/framework/MainMenu.cpp
     Classes/framework/RewardScene.cpp
     Classes/framework/SceneUtil.cpp
     Classes/framework/Gallery.cpp
     )
list(APPEND GAME_HEADER
     # [C集成-05] A（宋品宣）：战斗与卡牌
     Classes/content/Battle.h
     Classes/content/BattleDeck.h
     Classes/content/BattleInternal.h
     Classes/content/BattleScene.h
     Classes/content/BattleFlow.h
     Classes/content/BattleWire.h
     # [C集成-05] B（杨舸帆）：冒险与地图
     Classes/world/Run.h
     Classes/world/RunInternal.h
     Classes/world/MapScene.h
     Classes/world/MapSceneInternal.h
     Classes/world/MenuScenes.h
     Classes/world/EventOffer.h
     Classes/world/EventScene.h
     Classes/world/MapSymbols.h
     Classes/world/NodeProtocol.h
     Classes/world/RoomScene.h
     Classes/world/Shop.h
     Classes/world/ShopScene.h
     Classes/world/TowerGenerator.h
     # [C集成-05] C（刘建韬）：联机与平台
     Classes/network/LobbyScene.h
     Classes/network/Discovery.h
     Classes/network/NetClient.h
     Classes/network/NetCommon.h
     Classes/network/NetHost.h
     Classes/network/NetSession.h
     Classes/network/NetStatusOverlay.h
     Classes/network/Protocol.h
     Classes/network/BattleNet.h
     Classes/network/MapNet.h
     Classes/network/RewardNet.h
     # [C集成-05] D（谢柯）：内容与界面
     Classes/content/Content.h
     Classes/content/ContentInternal.h
     Classes/content/Types.h
     Classes/framework/MainMenu.h
     Classes/framework/RewardScene.h
     Classes/framework/SceneUtil.h
     Classes/framework/SceneUtilInternal.h
     Classes/framework/Gallery.h
     Classes/framework/GamePalette.h
     )

if(ANDROID)
    # change APP_NAME to the share library name for Android, it's value depend on AndroidManifest.xml
    set(APP_NAME MyGame)
    list(APPEND GAME_SOURCE
         proj.android/app/jni/hellocpp/main.cpp
         )
elseif(LINUX)
    list(APPEND GAME_SOURCE
         proj.linux/main.cpp
         )
elseif(WINDOWS)
    list(APPEND GAME_HEADER
         proj.win32/resource.h
         )
    # [C集成-05] C（刘建韬）：入口改为顶层 main.cpp，不再使用 proj.win32/main.cpp。
    list(APPEND GAME_SOURCE
         proj.win32/game.rc
         ${common_res_files}
         )
elseif(APPLE)
    if(IOS)
        list(APPEND GAME_HEADER
             proj.ios_mac/ios/AppController.h
             proj.ios_mac/ios/RootViewController.h
             )
        set(APP_UI_RES
            proj.ios_mac/ios/LaunchScreen.storyboard
            proj.ios_mac/ios/LaunchScreenBackground.png
            proj.ios_mac/ios/Images.xcassets
            )
        list(APPEND GAME_SOURCE
             proj.ios_mac/ios/main.m
             proj.ios_mac/ios/AppController.mm
             proj.ios_mac/ios/RootViewController.mm
             proj.ios_mac/ios/Prefix.pch
             ${APP_UI_RES}
             )
    elseif(MACOSX)
        set(APP_UI_RES
            proj.ios_mac/mac/Icon.icns
            proj.ios_mac/mac/Info.plist
            )
        list(APPEND GAME_SOURCE
             proj.ios_mac/mac/main.cpp
             proj.ios_mac/mac/Prefix.pch
             ${APP_UI_RES}
             )
    endif()
    list(APPEND GAME_SOURCE ${common_res_files})
endif()

# mark app complie info and libs info
set(all_code_files
    ${GAME_HEADER}
    ${GAME_SOURCE}
    )
if(NOT ANDROID)
    add_executable(${APP_NAME} ${all_code_files})
else()
    add_library(${APP_NAME} SHARED ${all_code_files})
    add_subdirectory(${COCOS2DX_ROOT_PATH}/cocos/platform/android ${ENGINE_BINARY_PATH}/cocos/platform)
    target_link_libraries(${APP_NAME} -Wl,--whole-archive cpp_android_spec -Wl,--no-whole-archive)
endif()

target_link_libraries(${APP_NAME} cocos2d)
target_include_directories(${APP_NAME}
        PRIVATE Classes
        PRIVATE ${COCOS2DX_ROOT_PATH}/cocos/audio/include/
)

# 源码为 UTF-8（含中文字符串），并要求链接 Winsock
if(MSVC)
    target_compile_options(${APP_NAME} PRIVATE /utf-8)
endif()
if(WINDOWS)
    target_compile_definitions(${APP_NAME} PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_link_libraries(${APP_NAME} ws2_32)
endif()

# mark app resources
setup_cocos_app_config(${APP_NAME})
if(APPLE)
    set_target_properties(${APP_NAME} PROPERTIES RESOURCE "${APP_UI_RES}")

    if(MACOSX)
        set_xcode_property(${APP_NAME} INFOPLIST_FILE "${CMAKE_CURRENT_SOURCE_DIR}/proj.ios_mac/mac/Info.plist")
    elseif(IOS)
        set_xcode_property(${APP_NAME} INFOPLIST_FILE "${CMAKE_CURRENT_SOURCE_DIR}/proj.ios_mac/ios/Info.plist")
        set_xcode_property(${APP_NAME} ASSETCATALOG_COMPILER_APPICON_NAME "AppIcon")
    endif()

    # For code-signing, set the DEVELOPMENT_TEAM:
    #set_xcode_property(${APP_NAME} DEVELOPMENT_TEAM "GRLXXXX2K9")
elseif(WINDOWS)
    cocos_copy_target_dll(${APP_NAME})
endif()

if(LINUX OR WINDOWS)
    cocos_get_resource_path(APP_RES_DIR ${APP_NAME})
    cocos_copy_target_res(${APP_NAME} LINK_TO ${APP_RES_DIR} FOLDERS ${GAME_RES_FOLDER})
endif()
