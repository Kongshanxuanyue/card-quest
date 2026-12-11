#pragma once

#include <array>
#include <string>

#include "cocos2d.h"
#include "content/Types.h"

// 联机大厅：手动输入 IP、创建/加入房间、选择角色、准备、开始。
// 当前分支还没有 MapScene / MenuScenes，开始后先进入占位页；合并后替换为真实场景。
class LobbyScene : public cocos2d::Scene {
 public:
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
