#pragma once

#include <array>
#include <functional>
#include <string>

#include "cocos2d.h"
#include "content/Types.h"

// 联机大厅：手动输入 IP、创建/加入房间、选择角色、准备、开始。
// 地图/主菜单入口由集成层通过 SetNavigation 注入，C 不直接依赖 B/D 的场景类。
class LobbyScene : public cocos2d::Scene {
 public:
  using SceneFactory = std::function<cocos2d::Scene*()>;

  // 集成层在进入大厅前设置：主菜单、主机地图、客户端地图。
  static void SetNavigation(SceneFactory main_menu, SceneFactory map_host,
                            SceneFactory map_client);

  static cocos2d::Scene* createScene();
  bool init() override;
  void update(float delta) override;

  CREATE_FUNC(LobbyScene);

 private:
  void OnCreateRoom();
  void JoinRoom(const std::string& ip);
  void OnReady();
  void OnStartBattle();
  void OnKeyPressed(cocos2d::EventKeyboard::KeyCode code);
  void AppendIpChar(char ch);
  void BackspaceIp();
  void RefreshIpLabel();
  void ChooseCharacter(core::CharacterId id);
  void SetEntryVisible(bool visible);
  void SetCharacterSelectVisible(bool visible);
  void Navigate(const SceneFactory& factory, const std::string& fallback);
  void ShowPlaceholder(const std::string& message);

  bool hosting_ = false;
  bool peer_ready_ = false;
  bool joined_ = false;
  std::string ip_ = "127.0.0.1";
  core::CharacterId host_character_ = core::CharacterId::kWarrior;
  core::CharacterId client_character_ = core::CharacterId::kPoisoner;

  cocos2d::Label* status_label_ = nullptr;
  cocos2d::Label* ip_label_ = nullptr;
  cocos2d::MenuItemLabel* create_button_ = nullptr;
  cocos2d::MenuItemLabel* join_button_ = nullptr;
  cocos2d::MenuItemLabel* ready_button_ = nullptr;
  cocos2d::MenuItemLabel* start_button_ = nullptr;
  std::array<cocos2d::MenuItemLabel*, 2> char_buttons_{};
};
