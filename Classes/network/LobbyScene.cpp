#include "LobbyScene.h"

#include <cstdlib>
#include <utility>

#include "content/Content.h"
#include "framework/SceneUtil.h"
#include "network/NetSession.h"
#include "world/Run.h"

USING_NS_CC;

namespace {

LobbyScene::SceneFactory g_main_menu;
LobbyScene::SceneFactory g_map_host;
LobbyScene::SceneFactory g_map_client;

}  // namespace

Scene* LobbyScene::createScene() { return LobbyScene::create(); }

void LobbyScene::SetNavigation(SceneFactory main_menu, SceneFactory map_host,
                               SceneFactory map_client) {
  g_main_menu = std::move(main_menu);
  g_map_host = std::move(map_host);
  g_map_client = std::move(map_client);
}

bool LobbyScene::init() {
  if (!Scene::init()) return false;

  Size visible = Director::getInstance()->getVisibleSize();
  Vec2 center(visible.width / 2, visible.height / 2);

  addChild(LayerColor::create(Color4B(24, 30, 42, 255), visible.width, visible.height), -1);

  uiutil::MakeLabel(this, "联机对战（局域网）", 32, Vec2(center.x, center.y + 250));
  uiutil::MakeLabel(this, "房主创建房间；另一台电脑输入房主 IP 后加入", 13,
                    Vec2(center.x, center.y + 215), Color3B(150, 160, 180));

  status_label_ = uiutil::MakeLabel(this, "请选择创建房间或加入房间", 19,
                                    Vec2(center.x, center.y + 170), Color3B(220, 220, 160));

  ip_label_ = uiutil::MakeLabel(this, "", 17, Vec2(center.x, center.y + 120),
                                Color3B(170, 210, 240));
  RefreshIpLabel();

  create_button_ = uiutil::MakeButton(this, "创建房间", Vec2(center.x - 160, center.y + 50),
                                      [this]() { OnCreateRoom(); }, 23);
  join_button_ = uiutil::MakeButton(this, "加入", Vec2(center.x + 160, center.y + 50),
                                    [this]() { JoinRoom(ip_); }, 20);

  const auto& characters = core::Characters();
  for (size_t i = 0; i < characters.size() && i < char_buttons_.size(); ++i) {
    const core::CharacterDef& character = characters[i];
    char_buttons_[i] = uiutil::MakeButton(
        this, "选 " + character.name, Vec2(center.x + (static_cast<float>(i) - 0.5f) * 150.0f,
                                          center.y - 30),
        [this, character]() { ChooseCharacter(character.id); }, 17);
    char_buttons_[i]->setVisible(false);
  }

  ready_button_ = uiutil::MakeButton(this, "准备", Vec2(center.x, center.y - 100),
                                     [this]() { OnReady(); }, 23);
  ready_button_->setVisible(false);

  start_button_ = uiutil::MakeButton(this, "开始章节", Vec2(center.x, center.y - 100),
                                     [this]() { OnStartBattle(); }, 23);
  start_button_->setVisible(false);

  uiutil::MakeButton(this, "返回主菜单", Vec2(center.x, center.y - 180), [this]() {
    net::NetSession::Get().Close();
    Navigate(g_main_menu, "主菜单尚未接入");
  }, 19);

  EventListenerKeyboard* listener = EventListenerKeyboard::create();
  listener->onKeyPressed = [this](EventKeyboard::KeyCode code, Event*) { OnKeyPressed(code); };
  _eventDispatcher->addEventListenerWithSceneGraphPriority(listener, this);

  scheduleUpdate();
  return true;
}

void LobbyScene::RefreshIpLabel() {
  if (ip_label_ == nullptr) return;
  ip_label_->setString("主机 IP：" + ip_ + "（直接按数字/点号修改）");
}

void LobbyScene::SetEntryVisible(bool visible) {
  create_button_->setVisible(visible);
  join_button_->setVisible(visible);
}

void LobbyScene::SetCharacterSelectVisible(bool visible) {
  for (auto* button : char_buttons_) button->setVisible(visible);
}

void LobbyScene::OnKeyPressed(EventKeyboard::KeyCode code) {
  if (hosting_ || joined_) return;

  const int value = static_cast<int>(code);
  const int zero = static_cast<int>(EventKeyboard::KeyCode::KEY_0);
  const int nine = static_cast<int>(EventKeyboard::KeyCode::KEY_9);
  if (value >= zero && value <= nine) {
    AppendIpChar(static_cast<char>('0' + (value - zero)));
  } else if (code == EventKeyboard::KeyCode::KEY_PERIOD) {
    AppendIpChar('.');
  } else if (code == EventKeyboard::KeyCode::KEY_BACKSPACE) {
    BackspaceIp();
  }
}

void LobbyScene::AppendIpChar(char ch) {
  if (hosting_ || joined_) return;
  if (ip_.size() < 15) ip_.push_back(ch);
  RefreshIpLabel();
}

void LobbyScene::BackspaceIp() {
  if (hosting_ || joined_) return;
  if (!ip_.empty()) ip_.pop_back();
  RefreshIpLabel();
}

void LobbyScene::ChooseCharacter(core::CharacterId id) {
  if (hosting_) {
    host_character_ = id;
    status_label_->setString("你选择了" + core::CharacterName(id) + "，等待对手准备");
    return;
  }
  client_character_ = id;
  net::NetSession::Get().Send("CHAR " + std::to_string(static_cast<int>(id)));
  status_label_->setString("已选择" + core::CharacterName(id) + "，点击准备");
}

void LobbyScene::OnCreateRoom() {
  if (!net::NetSession::Get().StartHost(net::kPort)) {
    status_label_->setString("创建房间失败，端口可能被占用");
    return;
  }
  hosting_ = true;
  SetEntryVisible(false);
  start_button_->setVisible(true);
  SetCharacterSelectVisible(true);
  status_label_->setString("房间已创建，请选择角色并等待对手加入……");
}

void LobbyScene::JoinRoom(const std::string& ip) {
  if (hosting_ || joined_ || ip.empty()) return;
  if (!net::NetSession::Get().Join(ip, net::kPort)) {
    status_label_->setString("连接失败，请检查 IP 或稍后重试");
    return;
  }
  joined_ = true;
  SetEntryVisible(false);
  SetCharacterSelectVisible(true);
  ready_button_->setVisible(true);
  status_label_->setString("已连接，请选择角色后点击准备");
}

void LobbyScene::OnReady() {
  net::NetSession::Get().Send("READY");
  ready_button_->setVisible(false);
  status_label_->setString("已准备，等待房主开始……");
}

void LobbyScene::OnStartBattle() {
  if (!hosting_ || !peer_ready_) {
    status_label_->setString("对手还没有准备");
    return;
  }
  net::NetSession::Get().Send("START");
  core::Run& run = core::Run::Get();
  run.NewCoopGame(host_character_);
  run.SetCharacter(1, client_character_);
  Navigate(g_map_host, "房主已开始，等待地图场景接入");
}

void LobbyScene::update(float delta) {
  (void)delta;
  net::NetSession& session = net::NetSession::Get();
  if (!session.Started()) return;

  if (hosting_ && !peer_ready_ && session.PeerOnline()) {
    status_label_->setString("对手已加入，等待对手准备……");
  }

  std::string line;
  while (session.Poll(&line)) {
    if (hosting_) {
      if (line == "READY") {
        peer_ready_ = true;
        status_label_->setString("对手已准备，点击开始章节");
      } else if (line.rfind("CHAR ", 0) == 0) {
        client_character_ = static_cast<core::CharacterId>(std::atoi(line.c_str() + 5));
        status_label_->setString("对手选择了 " + core::CharacterName(client_character_) +
                                 "，等待准备");
      }
    } else if (line == "START") {
      Navigate(g_map_client, "主机已开始，等待地图场景接入");
      return;
    }
  }
}

void LobbyScene::Navigate(const SceneFactory& factory, const std::string& fallback) {
  if (factory) {
    if (auto scene = factory()) {
      Director::getInstance()->replaceScene(scene);
      return;
    }
  }
  ShowPlaceholder(fallback);
}

void LobbyScene::ShowPlaceholder(const std::string& message) {
  auto scene = Scene::create();
  Size visible = Director::getInstance()->getVisibleSize();
  Vec2 center(visible.width / 2, visible.height / 2);
  scene->addChild(LayerColor::create(Color4B(24, 30, 42, 255), visible.width, visible.height), -1);
  uiutil::MakeLabel(scene, "CardQuest", 32, Vec2(center.x, center.y + 70));
  uiutil::MakeLabel(scene, message, 18, Vec2(center.x, center.y), Color3B(190, 200, 220));
  uiutil::MakeButton(scene, "返回大厅", Vec2(center.x, center.y - 80), []() {
    Director::getInstance()->replaceScene(LobbyScene::createScene());
  }, 22);
  Director::getInstance()->replaceScene(scene);
}
