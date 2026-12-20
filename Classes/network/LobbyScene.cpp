#include "LobbyScene.h"

#include <cstdlib>
#include <cstring>
#include <utility>

#include "content/Content.h"
#include "framework/SceneUtil.h"
#include "network/NetSession.h"
#include "network/NetStatusOverlay.h"
#include "network/Protocol.h"
#include "world/Run.h"

#ifdef _WIN32
#include <windows.h>
#endif

USING_NS_CC;

namespace {

LobbyScene::SceneFactory g_main_menu;
LobbyScene::SceneFactory g_map_host;
LobbyScene::SceneFactory g_map_client;

// 房间名只允许字母和数字，避免中文输入法依赖；其他键返回 '\0'。
char RoomNameChar(EventKeyboard::KeyCode code) {
  const int value = static_cast<int>(code);
  const int zero = static_cast<int>(EventKeyboard::KeyCode::KEY_0);
  const int nine = static_cast<int>(EventKeyboard::KeyCode::KEY_9);
  if (value >= zero && value <= nine) return static_cast<char>('0' + (value - zero));
  switch (code) {
    case EventKeyboard::KeyCode::KEY_A: return 'a';
    case EventKeyboard::KeyCode::KEY_B: return 'b';
    case EventKeyboard::KeyCode::KEY_C: return 'c';
    case EventKeyboard::KeyCode::KEY_D: return 'd';
    case EventKeyboard::KeyCode::KEY_E: return 'e';
    case EventKeyboard::KeyCode::KEY_F: return 'f';
    case EventKeyboard::KeyCode::KEY_G: return 'g';
    case EventKeyboard::KeyCode::KEY_H: return 'h';
    case EventKeyboard::KeyCode::KEY_I: return 'i';
    case EventKeyboard::KeyCode::KEY_J: return 'j';
    case EventKeyboard::KeyCode::KEY_K: return 'k';
    case EventKeyboard::KeyCode::KEY_L: return 'l';
    case EventKeyboard::KeyCode::KEY_M: return 'm';
    case EventKeyboard::KeyCode::KEY_N: return 'n';
    case EventKeyboard::KeyCode::KEY_O: return 'o';
    case EventKeyboard::KeyCode::KEY_P: return 'p';
    case EventKeyboard::KeyCode::KEY_Q: return 'q';
    case EventKeyboard::KeyCode::KEY_R: return 'r';
    case EventKeyboard::KeyCode::KEY_S: return 's';
    case EventKeyboard::KeyCode::KEY_T: return 't';
    case EventKeyboard::KeyCode::KEY_U: return 'u';
    case EventKeyboard::KeyCode::KEY_V: return 'v';
    case EventKeyboard::KeyCode::KEY_W: return 'w';
    case EventKeyboard::KeyCode::KEY_X: return 'x';
    case EventKeyboard::KeyCode::KEY_Y: return 'y';
    case EventKeyboard::KeyCode::KEY_Z: return 'z';
    default: return '\0';
  }
}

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

  // 本机信息与房间名在进入大厅时就确定，主机创建房间时直接复用。
  local_ip_ = net::GetLocalIPv4();
  std::string tail = local_ip_;
  const size_t dot = tail.find_last_of('.');
  if (dot != std::string::npos) tail = tail.substr(dot + 1);
  room_name_ = "房主" + tail + "的房间";

  // 协议文档自动生成：消息表有变化时重新写盘，避免文档过期。
  net::WriteProtocolMarkdown(FileUtils::getInstance()->getWritablePath() + "protocol.md");

  uiutil::MakeLabel(this, "联机对战（局域网）", 32, Vec2(center.x, center.y + 250));
  uiutil::MakeLabel(this, "主机创建房间自动广播；另一台电脑从房间列表选择，或手动输入 IP 后加入", 13,
                    Vec2(center.x, center.y + 215), Color3B(150, 160, 180));

  status_label_ = uiutil::MakeLabel(this, "请选择创建房间或加入房间", 19,
                                    Vec2(center.x, center.y + 180), Color3B(220, 220, 160));

  // ---- 局域网房间列表（左侧，加入前可见）----
  room_list_title_ =
      uiutil::MakeLabel(this, "局域网房间（搜索中…）", 16, Vec2(30, center.y + 148),
                        Color3B(150, 160, 180));
  room_list_title_->setAnchorPoint(Vec2::ANCHOR_MIDDLE_LEFT);

  room_menu_ = Menu::create();
  room_menu_->setPosition(Vec2::ZERO);
  addChild(room_menu_, 1);
  for (size_t i = 0; i < room_buttons_.size(); ++i) {
    auto label = Label::createWithSystemFont("", "Microsoft YaHei", 16);
    label->setDimensions(200, 24);
    label->setAlignment(TextHAlignment::LEFT, TextVAlignment::CENTER);
    label->setOverflow(Label::Overflow::SHRINK);  // 长房间名自动缩小，避免溢出
    label->setTextColor(Color4B(120, 210, 240, 255));
    auto item = MenuItemLabel::create(label, [this, i](Ref*) { SelectRoom(static_cast<int>(i)); });
    item->setPosition(Vec2(130, center.y + 118 - static_cast<float>(i) * 34.0f));
    item->setVisible(false);
    room_menu_->addChild(item);
    room_buttons_[i] = item;
  }

  // ---- 客户端手动输入 IP ----
  ip_label_ = uiutil::MakeLabel(this, "", 17, Vec2(center.x, center.y + 105),
                                Color3B(170, 210, 240));
  RefreshIpLabel();

  // ---- 房间名（创建前可见，按 R 可改）----
  room_name_label_ = uiutil::MakeLabel(this, "", 18, Vec2(center.x, center.y + 148),
                                       Color3B(150, 210, 240));
  RefreshRoomNameLabel();

  // ---- 主机信息（创建房间后可见）----
  room_info_label_ = uiutil::MakeLabel(this, "", 18, Vec2(center.x, center.y + 148),
                                       Color3B(220, 220, 160));
  room_info_label_->setVisible(false);
  host_ip_label_ = uiutil::MakeLabel(this, "", 17, Vec2(center.x, center.y + 105),
                                     Color3B(170, 210, 240));
  host_ip_label_->setVisible(false);
  copy_ip_button_ = uiutil::MakeButton(this, "复制 IP", Vec2(center.x, center.y + 60),
                                       [this]() { CopyHostIp(); }, 18);
  copy_ip_button_->setVisible(false);

  create_button_ = uiutil::MakeButton(this, "创建房间", Vec2(center.x - 110, center.y + 50),
                                      [this]() { OnCreateRoom(); }, 23);
  join_button_ = uiutil::MakeButton(this, "加入", Vec2(center.x + 110, center.y + 50),
                                    [this]() { JoinRoom(ip_); }, 20);

  const auto& characters = core::Characters();
  for (size_t i = 0; i < characters.size() && i < char_buttons_.size(); ++i) {
    const core::CharacterDef& character = characters[i];
    char_buttons_[i] = uiutil::MakeButton(
        this, "选 " + character.name, Vec2(center.x + (static_cast<float>(i) - 0.5f) * 150.0f,
                                          center.y - 40),
        [this, character]() { ChooseCharacter(character.id); }, 17);
    char_buttons_[i]->setVisible(false);
  }

  ready_button_ = uiutil::MakeButton(this, "准备", Vec2(center.x, center.y - 90),
                                     [this]() { OnReady(); }, 23);
  ready_button_->setVisible(false);

  start_button_ = uiutil::MakeButton(this, "开始章节", Vec2(center.x, center.y - 90),
                                     [this]() { OnStartBattle(); }, 23);
  start_button_->setVisible(false);

  // 客户端与主机失联较久后出现，一键回到大厅重新选房间。
  return_lobby_button_ = uiutil::MakeButton(this, "返回大厅", Vec2(center.x + 250, center.y - 90),
                                            [this]() { LeaveRoom(); }, 18);
  return_lobby_button_->setVisible(false);

  uiutil::MakeButton(this, "返回主菜单", Vec2(center.x, center.y - 170), [this]() {
    net::NetSession::Get().Close();
    Navigate(g_main_menu, "主菜单尚未接入");
  }, 19);

  EventListenerKeyboard* listener = EventListenerKeyboard::create();
  listener->onKeyPressed = [this](EventKeyboard::KeyCode code, Event*) { OnKeyPressed(code); };
  _eventDispatcher->addEventListenerWithSceneGraphPriority(listener, this);

  // 重连状态提示：正在重连 / 已重新连接 / 对手已掉线。
  addChild(NetStatusOverlay::create(), 100);

  // 加入前持续浏览局域网房间；失败不影响手动输入 IP。
  browser_.Start(9529);
  RefreshRoomList();

  scheduleUpdate();
  return true;
}

void LobbyScene::RefreshIpLabel() {
  if (ip_label_ == nullptr) return;
  ip_label_->setString("主机 IP：" + ip_ + "（点击左侧房间或直接输入）");
}

void LobbyScene::SetEntryVisible(bool visible) {
  create_button_->setVisible(visible);
  join_button_->setVisible(visible);
}

void LobbyScene::SetCharacterSelectVisible(bool visible) {
  for (auto* button : char_buttons_) button->setVisible(visible);
}

void LobbyScene::SetRoomListVisible(bool visible) {
  if (room_list_title_ != nullptr) room_list_title_->setVisible(visible);
  if (room_menu_ != nullptr) room_menu_->setVisible(visible);
  if (!visible) {
    for (auto* button : room_buttons_) {
      if (button != nullptr) button->setVisible(false);
    }
  }
}

void LobbyScene::RefreshRoomList() {
  if (room_list_title_ == nullptr) return;

  int count = 0;
  for (const net::RoomInfo& room : room_infos_) {
    if (count >= static_cast<int>(room_buttons_.size())) break;
    if (room.ip == local_ip_) continue;  // 过滤本机自己广播的房间
    auto* button = room_buttons_[count];
    if (button == nullptr) continue;
    room_ips_[count] = room.ip;
    auto* label = static_cast<Label*>(button->getLabel());
    if (label != nullptr) {
      label->setString(room.name + "  " + room.ip + "  " + std::to_string(room.players) + "/" +
                       std::to_string(room.max_players));
    }
    button->setVisible(true);
    ++count;
  }
  for (size_t i = static_cast<size_t>(count); i < room_buttons_.size(); ++i) {
    if (room_buttons_[i] != nullptr) room_buttons_[i]->setVisible(false);
  }

  room_list_title_->setString(count > 0 ? "局域网房间（点击选择）" : "局域网房间（搜索中…）");
}

void LobbyScene::SelectRoom(int index) {
  if (index < 0 || index >= static_cast<int>(room_ips_.size())) return;
  const std::string& ip = room_ips_[index];
  if (ip.empty()) return;

  ip_ = ip;
  RefreshIpLabel();

  std::string name;
  for (const net::RoomInfo& room : room_infos_) {
    if (room.ip == ip) {
      name = room.name;
      break;
    }
  }
  status_label_->setString("已选择 " + (name.empty() ? ip : name + "（" + ip + "）") +
                           "，点击“加入”");
}

void LobbyScene::UpdateHostLabels() {
  if (room_info_label_ == nullptr || host_ip_label_ == nullptr) return;
  const int players = net::NetSession::Get().PeerOnline() ? 2 : 1;
  room_info_label_->setString("房间：" + room_name_ + "  " + std::to_string(players) + "/2");
  host_ip_label_->setString("本机 IP：" + local_ip_);
}

void LobbyScene::CopyHostIp() {
#ifdef _WIN32
  if (local_ip_.empty()) return;
  if (!OpenClipboard(nullptr)) {
    status_label_->setString("复制失败：无法打开剪贴板");
    return;
  }
  EmptyClipboard();
  const size_t bytes = local_ip_.size() + 1;
  HGLOBAL handle = GlobalAlloc(GMEM_MOVEABLE, bytes);
  if (handle != nullptr) {
    void* data = GlobalLock(handle);
    if (data != nullptr) {
      std::memcpy(data, local_ip_.c_str(), bytes);
      GlobalUnlock(handle);
      SetClipboardData(CF_TEXT, handle);
    } else {
      GlobalFree(handle);
    }
  }
  CloseClipboard();
  status_label_->setString("已复制本机 IP：" + local_ip_);
#else
  status_label_->setString("当前平台不支持一键复制，请手动输入 IP");
#endif
}

void LobbyScene::RefreshRoomNameLabel() {
  if (room_name_label_ == nullptr) return;
  if (input_mode_ == InputMode::kRoomName) {
    room_name_label_->setString("输入房间名：" + room_name_ + "▌");
  } else {
    room_name_label_->setString("房间名：" + room_name_ + "（按 R 改名）");
  }
}

void LobbyScene::BeginRenameRoom() {
  if (hosting_ || joined_) return;
  input_mode_ = InputMode::kRoomName;
  room_name_backup_ = room_name_;
  room_name_.clear();
  RefreshRoomNameLabel();
  status_label_->setString("输入房间名（字母/数字），回车确认，Esc 取消");
}

void LobbyScene::ConfirmRoomName() {
  input_mode_ = InputMode::kIp;
  if (room_name_.empty()) room_name_ = room_name_backup_;
  RefreshRoomNameLabel();
  status_label_->setString("房间名已设为：" + room_name_);
}

void LobbyScene::CancelRenameRoom() {
  input_mode_ = InputMode::kIp;
  room_name_ = room_name_backup_;
  RefreshRoomNameLabel();
  status_label_->setString("已取消修改房间名");
}

void LobbyScene::AppendRoomChar(char ch) {
  if (room_name_.size() >= 16) return;
  room_name_.push_back(ch);
  RefreshRoomNameLabel();
}

void LobbyScene::BackspaceRoomName() {
  if (!room_name_.empty()) room_name_.pop_back();
  RefreshRoomNameLabel();
}

void LobbyScene::LeaveRoom() {
  net::NetSession::Get().Close();
  hosting_ = false;
  joined_ = false;
  peer_ready_ = false;
  host_gone_flag_ = false;
  input_mode_ = InputMode::kIp;
  broadcaster_.Stop();

  SetEntryVisible(true);
  SetRoomListVisible(true);
  SetCharacterSelectVisible(false);
  ready_button_->setVisible(false);
  start_button_->setVisible(false);
  return_lobby_button_->setVisible(false);

  ip_label_->setVisible(true);
  room_info_label_->setVisible(false);
  host_ip_label_->setVisible(false);
  copy_ip_button_->setVisible(false);
  room_name_label_->setVisible(true);

  RefreshRoomNameLabel();
  RefreshIpLabel();
  RefreshRoomList();
  status_label_->setString("已返回大厅，请重新选择房间");
}

void LobbyScene::OnKeyPressed(EventKeyboard::KeyCode code) {
  if (hosting_ || joined_) return;

  // 房间名编辑模式优先，避免按键同时改到 IP。
  if (input_mode_ == InputMode::kRoomName) {
    if (code == EventKeyboard::KeyCode::KEY_ENTER) {
      ConfirmRoomName();
    } else if (code == EventKeyboard::KeyCode::KEY_ESCAPE) {
      CancelRenameRoom();
    } else if (code == EventKeyboard::KeyCode::KEY_BACKSPACE) {
      BackspaceRoomName();
    } else {
      const char ch = RoomNameChar(code);
      if (ch != '\0') AppendRoomChar(ch);
    }
    return;
  }

  // 未编辑时按 R 进入改名。
  if (code == EventKeyboard::KeyCode::KEY_R) {
    BeginRenameRoom();
    return;
  }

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
  // 创建前结束改名，空名时恢复原名。
  if (input_mode_ == InputMode::kRoomName) {
    input_mode_ = InputMode::kIp;
    if (room_name_.empty()) room_name_ = room_name_backup_;
    RefreshRoomNameLabel();
  }

  net::NetSession& session = net::NetSession::Get();
  if (!session.StartHost(net::kPort)) {
    if (session.LastStartPortInUse()) {
      status_label_->setString("端口 9527 已被占用：请关闭占用该端口的程序，或换端口后重试");
    } else {
      status_label_->setString("创建房间失败，请检查网络后重试");
    }
    return;
  }
  hosting_ = true;
  SetEntryVisible(false);
  SetRoomListVisible(false);
  SetCharacterSelectVisible(true);
  start_button_->setVisible(true);
  room_name_label_->setVisible(false);

  // 客户端输入提示切换为主机信息展示。
  ip_label_->setVisible(false);
  room_info_label_->setVisible(true);
  host_ip_label_->setVisible(true);
  copy_ip_button_->setVisible(true);

  // 开始广播房间，客户端无需手输 IP 即可发现。
  broadcaster_.Start(room_name_, net::kPort);
  broadcast_timer_ = 0.0f;
  UpdateHostLabels();
  broadcaster_.Broadcast();

  status_label_->setString("房间已创建并广播中，请选择角色并等待对手加入……");
}

void LobbyScene::JoinRoom(const std::string& ip) {
  if (hosting_ || joined_ || ip.empty()) return;

  // 加入前结束改名，避免按键状态残留。
  if (input_mode_ == InputMode::kRoomName) {
    input_mode_ = InputMode::kIp;
    if (room_name_.empty()) room_name_ = room_name_backup_;
    RefreshRoomNameLabel();
  }

  if (!net::NetSession::Get().Join(ip, net::kPort)) {
    status_label_->setString("连接失败，请检查 IP 或稍后重试");
    return;
  }
  joined_ = true;
  SetEntryVisible(false);
  SetRoomListVisible(false);
  SetCharacterSelectVisible(true);
  ready_button_->setVisible(true);
  room_name_label_->setVisible(false);

  // 加入后同样显示房间名与人数，方便确认进的是哪个房间。
  std::string name;
  for (const net::RoomInfo& room : room_infos_) {
    if (room.ip == ip) {
      name = room.name;
      break;
    }
  }
  room_info_label_->setString("房间：" + (name.empty() ? ip : name) + "  2/2");
  room_info_label_->setVisible(true);

  status_label_->setString("已连接 " + ip + "，请选择角色后点击准备");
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
  net::NetSession& session = net::NetSession::Get();

  // 客户端：每帧刷新局域网房间列表（主机自身不需要）。
  if (!hosting_ && !joined_) {
    browser_.Poll(delta, &room_infos_);
    RefreshRoomList();
  }

  // 主机：每秒广播一次房间信息，并同步当前人数。
  if (hosting_) {
    broadcaster_.SetPlayers(session.PeerOnline() ? 2 : 1);
    broadcast_timer_ += delta;
    if (broadcast_timer_ >= 1.0f) {
      broadcast_timer_ = 0.0f;
      broadcaster_.Broadcast();
    }
    UpdateHostLabels();
  }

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

  // 客户端：断线太久就明确提示“主机已离开”，并给出返回大厅入口。
  if (joined_) {
    const net::NetSession::LinkState state = session.State();
    if (state == net::NetSession::LinkState::kHostGone) {
      host_gone_flag_ = true;
      return_lobby_button_->setVisible(true);
      status_label_->setString("主机已离开");
    } else {
      return_lobby_button_->setVisible(false);
      if (state == net::NetSession::LinkState::kConnected && host_gone_flag_) {
        host_gone_flag_ = false;
        status_label_->setString("已重新连接主机");
      }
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
