#include "LobbyScene.h"

#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fstream>
#include <sstream>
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

// [C集成-07] C（刘建韬）：大厅改用原生 EditBox 输入（解决无法键入的问题）并重排布局。

namespace {

// 场景工厂由集成层在进入大厅前注入，大厅只保存 std::function，不直接 include 地图/主菜单场景。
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

  // 本机信息与房间名在进入大厅时就确定，主机创建房间时直接复用。
  local_ip_ = net::GetLocalIPv4();
  std::string tail = local_ip_;
  const size_t dot = tail.find_last_of('.');
  if (dot != std::string::npos) tail = tail.substr(dot + 1);
  room_name_ = "房主" + tail + "的房间";

  // 协议文档自动生成：消息表有变化时重新写盘，避免文档过期。
  net::WriteProtocolMarkdown(FileUtils::getInstance()->getWritablePath() + "protocol.md");

  // [C集成-07] C（刘建韬）：重排大厅布局，标题/说明/状态分区，左侧房间列表、右侧输入表单。
  uiutil::MakeLabel(this, "联机对战（局域网）", 22, Vec2(center.x, center.y + 166));
  uiutil::MakeLabel(this, "主机创建房间自动广播；客户端从列表选择或手输 IP", 12,
                    Vec2(center.x, center.y + 138), Color3B(150, 160, 180));

  // 状态放到最下方，顶部只保留标题和说明。
  status_label_ = uiutil::MakeLabel(this, "请选择创建房间或加入房间", 14,
                                    Vec2(center.x, center.y - 148), Color3B(220, 220, 160));

  // ---- 左侧：局域网房间列表 ----
  room_list_title_ =
      uiutil::MakeLabel(this, "局域网房间（搜索中…）", 14, Vec2(220, center.y + 94),
                        Color3B(150, 160, 180));
  room_list_title_->setAnchorPoint(Vec2::ANCHOR_MIDDLE_LEFT);

  room_menu_ = Menu::create();
  room_menu_->setPosition(Vec2::ZERO);
  addChild(room_menu_, 1);
  for (size_t i = 0; i < room_buttons_.size(); ++i) {
    auto label = Label::createWithSystemFont("", "Microsoft YaHei", 13);
    label->setDimensions(200, 22);
    label->setAlignment(TextHAlignment::LEFT, TextVAlignment::CENTER);
    label->setOverflow(Label::Overflow::SHRINK);  // 长房间名自动缩小，避免溢出
    label->setTextColor(Color4B(120, 210, 240, 255));
    auto item = MenuItemLabel::create(label, [this, i](Ref*) { SelectRoom(static_cast<int>(i)); });
    item->setPosition(Vec2(320, center.y + 66 - static_cast<float>(i) * 24.0f));
    item->setVisible(false);
    room_menu_->addChild(item);
    room_buttons_[i] = item;
  }
  room_hint_label_ = uiutil::MakeLabel(this, "未发现房间时，可在右侧输入 IP", 12,
                                       Vec2(220, center.y - 30), Color3B(110, 130, 150));
  room_hint_label_->setAnchorPoint(Vec2::ANCHOR_MIDDLE_LEFT);

  // ---- 右侧表单：房间名 / 主机 IP（原生输入框，中文输入法也能用）----
  // [C集成-07] C（刘建韬）：EditBox 走系统输入，替代原来自行解析按键的输入方案。
  auto make_edit = [this](const cocos2d::Size& size, const std::string& placeholder,
                          const std::string& text, int max_length) {
    auto background = ui::Scale9Sprite::create(cocos2d::Rect(26, 26, 12, 12), "ui/round.png");
    background->setColor(cocos2d::Color3B(38, 52, 70));
    background->setOpacity(235);
    background->setContentSize(size);
    auto* box = ui::EditBox::create(size, background);
    // EditBox 可能重置背景属性，创建后再染一次色，避免出现刺眼的白色胶囊。
    background->setColor(cocos2d::Color3B(38, 52, 70));
    background->setOpacity(235);
    box->setFont("Microsoft YaHei", 14);
    box->setFontColor(cocos2d::Color3B(190, 220, 245));
    box->setPlaceholderFont("Microsoft YaHei", 13);
    box->setPlaceholderFontColor(cocos2d::Color3B(120, 145, 170));
    box->setPlaceHolder(placeholder.c_str());
    box->setText(text.c_str());
    box->setMaxLength(max_length);
    box->setInputMode(ui::EditBox::InputMode::SINGLE_LINE);
    box->setTextHorizontalAlignment(cocos2d::TextHAlignment::LEFT);
    box->setDelegate(this);
    return box;
  };

  name_caption_ = uiutil::MakeLabel(this, "房间名", 12, Vec2(530, center.y + 94),
                                    Color3B(150, 170, 190));
  name_caption_->setAnchorPoint(Vec2::ANCHOR_MIDDLE_LEFT);
  name_edit_ = make_edit(cocos2d::Size(200, 32), "输入房间名", room_name_, 16);
  name_edit_->setPosition(Vec2(630, center.y + 66));
  addChild(name_edit_, 10);

  ip_caption_ = uiutil::MakeLabel(this, "主机 IP", 12, Vec2(530, center.y + 32),
                                  Color3B(150, 170, 190));
  ip_caption_->setAnchorPoint(Vec2::ANCHOR_MIDDLE_LEFT);
  ip_edit_ = make_edit(cocos2d::Size(200, 32), "输入主机 IP", ip_, 15);
  ip_edit_->setPosition(Vec2(630, center.y + 4));
  addChild(ip_edit_, 10);

  // 加入后显示已连接的主机 IP。
  ip_label_ = uiutil::MakeLabel(this, "", 13, Vec2(center.x, center.y + 66),
                                Color3B(170, 210, 240));
  ip_label_->setVisible(false);

  // ---- 主机信息（创建房间后可见）----
  room_info_label_ = uiutil::MakeLabel(this, "", 15, Vec2(center.x, center.y + 94),
                                       Color3B(220, 220, 160));
  room_info_label_->setVisible(false);
  host_ip_label_ = uiutil::MakeLabel(this, "", 13, Vec2(center.x, center.y + 66),
                                     Color3B(170, 210, 240));
  host_ip_label_->setVisible(false);
  copy_ip_button_ = uiutil::MakeButton(this, "复制 IP", Vec2(center.x, center.y + 20),
                                       [this]() { CopyHostIp(); }, 14);
  copy_ip_button_->setVisible(false);

  create_button_ = uiutil::MakeButton(this, "创建房间", Vec2(405, center.y - 80),
                                      [this]() { OnCreateRoom(); }, 17);
  join_button_ = uiutil::MakeButton(this, "加入", Vec2(555, center.y - 80),
                                    [this]() { JoinRoom(ip_); }, 15);

  const auto& characters = core::Characters();
  for (size_t i = 0; i < characters.size() && i < char_buttons_.size(); ++i) {
    const core::CharacterDef& character = characters[i];
    char_buttons_[i] = uiutil::MakeButton(
        this, "选 " + character.name, Vec2(400.0f + static_cast<float>(i) * 160.0f,
                                          center.y - 40),
        [this, character]() { ChooseCharacter(character.id); }, 15);
    char_buttons_[i]->setVisible(false);
  }

  ready_button_ = uiutil::MakeButton(this, "准备", Vec2(center.x, center.y - 100),
                                     [this]() { OnReady(); }, 17);
  ready_button_->setVisible(false);

  start_button_ = uiutil::MakeButton(this, "开始章节", Vec2(center.x, center.y - 100),
                                     [this]() { OnStartBattle(); }, 17);
  start_button_->setVisible(false);

  // 客户端与主机失联较久后出现，一键回到大厅重新选房间。
  return_lobby_button_ = uiutil::MakeButton(this, "返回大厅", Vec2(center.x + 170, center.y - 100),
                                            [this]() { LeaveRoom(); }, 15);
  return_lobby_button_->setVisible(false);

  uiutil::MakeButton(this, "返回主菜单", Vec2(center.x, center.y - 190), [this]() {
    net::NetSession::Get().Close();
    Navigate(g_main_menu, "主菜单尚未接入");
  }, 15);

  // [C集成-09] C（刘建韬）：一键导出 IP、端口、连接状态与最近日志。
  uiutil::MakeButton(this, "导出诊断", Vec2(center.x + 320, center.y - 190),
                     [this]() { ExportDiagnostics(); }, 15);
  net::NetSession::Get().LogEvent("Lobby init ip=" + local_ip_ +
                                  " udp=9529 writable=" +
                                  FileUtils::getInstance()->getWritablePath());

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
  ip_label_->setString("主机 IP：" + ip_ + "  端口：" + std::to_string(join_port_));
}

void LobbyScene::SetEntryVisible(bool visible) {
  create_button_->setVisible(visible);
  join_button_->setVisible(visible);
  if (rename_button_ != nullptr) rename_button_->setVisible(visible);
  if (ip_edit_ != nullptr) ip_edit_->setVisible(visible);
  if (name_edit_ != nullptr) name_edit_->setVisible(visible);
  if (name_caption_ != nullptr) name_caption_->setVisible(visible);
  if (ip_caption_ != nullptr) ip_caption_->setVisible(visible);
}

void LobbyScene::SetCharacterSelectVisible(bool visible) {
  for (auto* button : char_buttons_) button->setVisible(visible);
}

void LobbyScene::SetRoomListVisible(bool visible) {
  if (room_list_title_ != nullptr) room_list_title_->setVisible(visible);
  if (room_hint_label_ != nullptr) room_hint_label_->setVisible(visible);
  if (room_menu_ != nullptr) room_menu_->setVisible(visible);
  if (!visible) {
    for (auto* button : room_buttons_) {
      if (button != nullptr) button->setVisible(false);
    }
  }
}

// 把发现到的房间刷新到左侧固定槽位：过滤本机广播、最多显示 4 条，
// 非 9527 端口在房间行后显示 “:端口”，与广播里的实际监听端口一致。
void LobbyScene::RefreshRoomList() {
  if (room_list_title_ == nullptr) return;

  int count = 0;
  for (const net::RoomInfo& room : room_infos_) {
    if (count >= static_cast<int>(room_buttons_.size())) break;
    if (room.ip == local_ip_) continue;  // 过滤本机自己广播的房间
    auto* button = room_buttons_[count];
    if (button == nullptr) continue;
    room_ips_[count] = room.ip;
    // [C集成-09] C（刘建韬）：记录发现广播里的实际端口，备用端口 9528 时也能正确加入。
    room_ports_[count] = room.port > 0 ? room.port : net::kPort;
    auto* label = static_cast<Label*>(button->getLabel());
    if (label != nullptr) {
      const std::string port_text =
          room_ports_[count] != net::kPort ? ":" + std::to_string(room_ports_[count]) : "";
      label->setString(room.name + "  " + room.ip + port_text + "  " +
                       std::to_string(room.players) + "/" +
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
  if (connecting_ || joined_ || hosting_) return;
  if (index < 0 || index >= static_cast<int>(room_ips_.size())) return;
  const std::string& ip = room_ips_[index];
  if (ip.empty()) return;

  // [C集成-09] C（刘建韬）：列表选择同时同步输入框和广播里的实际端口。
  if (ip_edit_ != nullptr) ip_edit_->setText(ip.c_str());
  ip_ = ip;
  join_port_ = room_ports_[index] > 0 ? room_ports_[index] : net::kPort;
  join_auto_port_ = false;
  RefreshIpLabel();

  std::string name;
  for (const net::RoomInfo& room : room_infos_) {
    if (room.ip == ip) {
      name = room.name;
      break;
    }
  }
  status_label_->setString("已选择 " + (name.empty() ? ip : name + "（" + ip + "）") +
                           "，端口 " + std::to_string(join_port_) + "，点击“加入”");
}

void LobbyScene::UpdateHostLabels() {
  if (room_info_label_ == nullptr || host_ip_label_ == nullptr) return;
  const int players = net::NetSession::Get().PeerOnline() ? 2 : 1;
  room_info_label_->setString("房间：" + room_name_ + "  " + std::to_string(players) + "/2");
  // [C集成-09] C（刘建韬）：主机信息里显示实际监听端口（9527 或备用 9528）。
  host_ip_label_->setString("本机 IP：" + local_ip_ + "  端口：" + std::to_string(host_port_));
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
  // Win32 剪贴板所有权：SetClipboardData 成功后内存归系统管理，不能再 GlobalFree；
  // 只有 GlobalLock 失败时才在这里释放，避免重复释放或泄漏。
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
    room_name_label_->setString("房间名：" + room_name_);
  }
}

void LobbyScene::BeginRenameRoom() {
  if (hosting_ || joined_) return;
  // [C集成-07] C（刘建韬）：按 R 直接聚焦原生房间名输入框。
  if (name_edit_ != nullptr) name_edit_->openKeyboard();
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
  // [C集成-09] C（刘建韬）：返回大厅时复位端口与连接状态。
  connecting_ = false;
  join_auto_port_ = false;
  peer_seen_ = false;
  host_port_ = net::kPort;
  join_port_ = net::kPort;
  pending_port_ = net::kPort;
  input_mode_ = InputMode::kIp;
  broadcaster_.Stop();

  SetEntryVisible(true);
  SetRoomListVisible(true);
  SetCharacterSelectVisible(false);
  ready_button_->setVisible(false);
  start_button_->setVisible(false);
  return_lobby_button_->setVisible(false);

  ip_label_->setVisible(false);
  room_info_label_->setVisible(false);
  host_ip_label_->setVisible(false);
  copy_ip_button_->setVisible(false);
  if (room_name_label_ != nullptr) room_name_label_->setVisible(true);
  if (ip_edit_ != nullptr) ip_edit_->setText(ip_.c_str());
  if (name_edit_ != nullptr) name_edit_->setText(room_name_.c_str());

  RefreshRoomNameLabel();
  RefreshIpLabel();
  RefreshRoomList();
  status_label_->setString("已返回大厅，请重新选择房间");
}

void LobbyScene::OnKeyPressed(EventKeyboard::KeyCode code) {
  if (hosting_ || joined_ || editing_text_) return;
  // [C集成-07] C（刘建韬）：房间名和 IP 都走原生输入框，这里只保留 R 作为改名的快捷入口。
  if (code == EventKeyboard::KeyCode::KEY_R) BeginRenameRoom();
}

// [C集成-07] C（刘建韬）：原生输入框回调，实时同步到 ip_ / room_name_。
void LobbyScene::editBoxTextChanged(ui::EditBox* edit_box, const std::string& text) {
  if (edit_box == ip_edit_) {
    ip_ = text;
    // [C集成-09] C（刘建韬）：手动改 IP 后回到默认端口 9527，由加入逻辑决定是否自动尝试 9528。
    join_port_ = net::kPort;
    join_auto_port_ = false;
    RefreshIpLabel();
  } else if (edit_box == name_edit_) {
    room_name_ = text;
  }
}

void LobbyScene::editBoxReturn(ui::EditBox* edit_box) {
  if (edit_box == ip_edit_) {
    if (ip_.empty()) {
      ip_ = "127.0.0.1";
      ip_edit_->setText(ip_.c_str());
    }
  } else if (edit_box == name_edit_) {
    if (room_name_.empty()) {
      room_name_ = "房主的房间";
      name_edit_->setText(room_name_.c_str());
    }
  }
}

void LobbyScene::editBoxEditingDidBegin(ui::EditBox*) { editing_text_ = true; }

void LobbyScene::editBoxEditingDidEndWithAction(
    ui::EditBox*, ui::EditBoxDelegate::EditBoxEndAction) {
  editing_text_ = false;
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
  // [C集成-07] C（刘建韬）：从原生输入框读取房间名；空名时使用默认名。
  if (name_edit_ != nullptr) room_name_ = name_edit_->getText();
  if (room_name_.empty()) room_name_ = "房主的房间";
  if (name_edit_ != nullptr) name_edit_->setText(room_name_.c_str());

  net::NetSession& session = net::NetSession::Get();
  // [C集成-09] C（刘建韬）：9527 被占用时自动尝试备用端口 9528，实际端口写入发现广播。
  int port = net::kPort;
  if (!session.StartHost(port)) {
    if (!session.LastStartPortInUse()) {
      status_label_->setString("创建房间失败，请检查网络后重试");
      return;
    }
    port = net::kAltPort;
    session.LogEvent("port 9527 occupied, trying fallback 9528");
    if (!session.StartHost(port)) {
      if (session.LastStartPortInUse()) {
        status_label_->setString("端口 9527 和 9528 均被占用：请关闭占用端口的程序后重试");
      } else {
        status_label_->setString("创建房间失败，请检查网络后重试");
      }
      return;
    }
  }
  host_port_ = port;
  hosting_ = true;
  SetEntryVisible(false);
  SetRoomListVisible(false);
  SetCharacterSelectVisible(true);
  start_button_->setVisible(true);
  if (room_name_label_ != nullptr) room_name_label_->setVisible(false);

  // 客户端输入提示切换为主机信息展示。
  ip_label_->setVisible(false);
  room_info_label_->setVisible(true);
  host_ip_label_->setVisible(true);
  copy_ip_button_->setVisible(true);

  // 开始广播房间，客户端无需手输 IP 即可发现；广播里带实际 TCP 端口。
  broadcaster_.Start(room_name_, host_port_);
  broadcast_timer_ = 0.0f;
  UpdateHostLabels();
  broadcaster_.Broadcast();
  session.LogEvent("host ready name=" + room_name_ + " port=" +
                   std::to_string(host_port_));

  if (host_port_ != net::kPort) {
    status_label_->setString("端口 9527 被占用，已切换到备用端口 9528，房间已创建并广播中……");
  } else {
    status_label_->setString("房间已创建并广播中，请选择角色并等待对手加入……");
  }
}

void LobbyScene::JoinRoom(const std::string& ip) {
  if (hosting_ || joined_ || connecting_) return;

  // [C集成-07] C（刘建韬）：以原生输入框里的地址为准；房间列表选择会同步写回 ip_。
  std::string target = ip_edit_ != nullptr ? ip_edit_->getText() : ip;
  if (target.empty()) target = ip;
  if (target.empty()) return;

  // [C集成-09] C（刘建韬）：支持手动输入 ip:port；未指定端口时沿用列表端口或默认 9527。
  int port = join_port_ > 0 ? join_port_ : net::kPort;
  bool explicit_port = false;
  const auto colon = target.rfind(':');
  if (colon != std::string::npos && colon > 0) {
    const std::string port_text = target.substr(colon + 1);
    if (!port_text.empty() &&
        port_text.find_first_not_of("0123456789") == std::string::npos) {
      const int parsed = std::atoi(port_text.c_str());
      if (parsed > 0 && parsed < 65536) {
        port = parsed;
        target = target.substr(0, colon);
        explicit_port = true;
      }
    }
  }

  // [C集成-08] C（刘建韬）：Join 只启动后台连接并立即返回，避免 connect 卡住界面；
  // 连接结果由 update() 轮询 State() 判断。
  if (!net::NetSession::Get().Join(target, port)) {
    status_label_->setString("连接失败，请检查 IP 或稍后重试");
    return;
  }
  ip_ = target;
  join_port_ = port;
  pending_ip_ = target;
  pending_port_ = port;
  // [C集成-09] C（刘建韬）：手动输入 IP 未指定端口时，9527 连不上会自动再试 9528。
  join_auto_port_ = !explicit_port;
  connecting_ = true;
  connect_wait_ = 0.0f;
  SetEntryVisible(false);
  SetRoomListVisible(false);
  net::NetSession::Get().LogEvent("JoinRoom target=" + target + " port=" +
                                  std::to_string(port) +
                                  (join_auto_port_ ? " auto" : ""));
  status_label_->setString("正在连接 " + target + ":" + std::to_string(port) + " …");
}

// [C集成-08] C（刘建韬）：后台连接成功后进入选角，原同步版本的主体搬到这里。
void LobbyScene::FinishJoin(const std::string& target) {
  joined_ = true;
  SetEntryVisible(false);
  SetRoomListVisible(false);
  SetCharacterSelectVisible(true);
  ready_button_->setVisible(true);
  if (room_name_label_ != nullptr) room_name_label_->setVisible(false);

  ip_label_->setVisible(true);
  RefreshIpLabel();

  // 加入后同样显示房间名与人数，方便确认进的是哪个房间。
  std::string name;
  for (const net::RoomInfo& room : room_infos_) {
    if (room.ip == target) {
      name = room.name;
      break;
    }
  }
  room_info_label_->setString("房间：" + (name.empty() ? target : name) + "  2/2");
  room_info_label_->setVisible(true);

  net::NetSession::Get().LogEvent("joined target=" + target + " port=" +
                                  std::to_string(join_port_));
  status_label_->setString("已连接 " + target + ":" + std::to_string(join_port_) +
                           "，请选择角色后点击准备");
}

void LobbyScene::OnReady() {
  net::NetSession::Get().Send("READY");
  net::NetSession::Get().LogEvent("client send READY");
  ready_button_->setVisible(false);
  status_label_->setString("已准备，等待房主开始……");
}

void LobbyScene::OnStartBattle() {
  if (!hosting_ || !peer_ready_) {
    status_label_->setString("对手还没有准备");
    return;
  }
  net::NetSession::Get().Send("START");
  net::NetSession::Get().LogEvent("host send START");
  core::Run& run = core::Run::Get();
  run.NewCoopGame(host_character_);
  run.SetCharacter(1, client_character_);
  Navigate(g_map_host, "房主已开始，等待地图场景接入");
}

void LobbyScene::update(float delta) {
  net::NetSession& session = net::NetSession::Get();

  // update 按状态分四段推进：后台连接 -> 房间浏览/主机广播 -> 大厅消息 -> 主机离开提示。
  // [C集成-08] C（刘建韬）：异步连接期间每帧轮询结果，4 秒仍未连上就提示失败。
  if (connecting_) {
    connect_wait_ += delta;
    const net::NetSession::LinkState state = session.State();
    if (state == net::NetSession::LinkState::kConnected) {
      connecting_ = false;
      FinishJoin(pending_ip_);
      return;
    }
    if (connect_wait_ >= 4.0f || session.ReconnectAttempts() >= 4 ||
        state == net::NetSession::LinkState::kHostGone) {
      // [C集成-09] C（刘建韬）：手动 IP 未指定端口且 9527 连不上时，自动再试一次备用端口 9528。
      if (join_auto_port_ && pending_port_ == net::kPort) {
        pending_port_ = net::kAltPort;
        join_port_ = pending_port_;
        connect_wait_ = 0.0f;
        session.LogEvent("connect 9527 timeout, trying fallback 9528");
        if (session.Join(pending_ip_, pending_port_)) {
          status_label_->setString("端口 9527 无响应，正在尝试备用端口 9528 …");
          return;
        }
      }
      session.LogEvent("connect failed target=" + pending_ip_ + " port=" +
                       std::to_string(pending_port_));
      connecting_ = false;
      session.Close();
      status_label_->setString("连接失败，请检查 IP 或稍后重试");
      SetEntryVisible(true);
      SetRoomListVisible(true);
      SetCharacterSelectVisible(false);
      ready_button_->setVisible(false);
      return;
    }
    status_label_->setString("正在连接 " + pending_ip_ + ":" +
                             std::to_string(pending_port_) + " …");
    return;
  }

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

  if (hosting_) {
    if (!session.PeerOnline()) {
      peer_seen_ = false;
    } else if (!peer_ready_) {
      status_label_->setString("对手已加入，等待对手准备……");
      if (!peer_seen_) {
        peer_seen_ = true;
        session.LogEvent("peer joined");
      }
    }
  }

  std::string line;
  while (session.Poll(&line)) {
    if (hosting_) {
      if (line == "READY") {
        peer_ready_ = true;
        session.LogEvent("host recv READY");
        status_label_->setString("对手已准备，点击开始章节");
      } else if (line.rfind("CHAR ", 0) == 0) {
        client_character_ = static_cast<core::CharacterId>(std::atoi(line.c_str() + 5));
        session.LogEvent("host recv CHAR " + std::to_string(static_cast<int>(client_character_)));
        status_label_->setString("对手选择了 " + core::CharacterName(client_character_) +
                                 "，等待准备");
      }
    } else if (line == "START") {
      session.LogEvent("client recv START");
      Navigate(g_map_client, "主机已开始，等待地图场景接入");
      return;
    }
  }

  // 客户端：断线太久就明确提示“主机已离开”，并给出返回大厅入口。
  if (joined_) {
    const net::NetSession::LinkState state = session.State();
    if (state == net::NetSession::LinkState::kHostGone) {
      if (!host_gone_flag_) session.LogEvent("host gone");
      host_gone_flag_ = true;
      return_lobby_button_->setVisible(true);
      status_label_->setString("主机已离开");
    } else {
      return_lobby_button_->setVisible(false);
      if (state == net::NetSession::LinkState::kConnected && host_gone_flag_) {
        host_gone_flag_ = false;
        session.LogEvent("reconnected to host");
        status_label_->setString("已重新连接主机");
      }
    }
  }
}

// [C集成-09] C（刘建韬）：把本机 IP、端口、连接状态与最近日志写入可写目录的 cardquest_diag.txt。
void LobbyScene::ExportDiagnostics() {
  net::NetSession& session = net::NetSession::Get();
  const net::NetSession::LinkState state = session.State();
  const char* state_text = "停止";
  switch (state) {
    case net::NetSession::LinkState::kStopped: state_text = "停止"; break;
    case net::NetSession::LinkState::kWaiting: state_text = "等待对手加入"; break;
    case net::NetSession::LinkState::kConnecting: state_text = "正在连接/重连"; break;
    case net::NetSession::LinkState::kConnected: state_text = "已连接"; break;
    case net::NetSession::LinkState::kPeerOffline: state_text = "对手掉线"; break;
    case net::NetSession::LinkState::kHostGone: state_text = "主机已离开"; break;
  }

  const std::time_t now = std::time(nullptr);
  std::tm tm{};
#ifdef _WIN32
  localtime_s(&tm, &now);
#else
  localtime_r(&now, &tm);
#endif
  char time_text[32] = {0};
  std::strftime(time_text, sizeof(time_text), "%Y-%m-%d %H:%M:%S", &tm);

  std::ostringstream out;
  out << "CardQuest 联机诊断\n";
  out << "导出时间: " << time_text << "\n";
  out << "本机 IP: " << local_ip_ << "\n";
  out << "角色: " << (hosting_ ? "主机" : (joined_ || connecting_ ? "客户端" : "未开始")) << "\n";
  out << "主机监听端口: " << (hosting_ ? std::to_string(host_port_) : "-") << "\n";
  out << "客户端目标: " << (pending_ip_.empty() ? ip_ : pending_ip_) << ":"
      << (connecting_ ? pending_port_ : join_port_) << "\n";
  out << "UDP 发现端口: 9529\n";
  out << "房间名: " << room_name_ << "\n";
  out << "连接状态: " << state_text
      << " (started=" << (session.Started() ? 1 : 0)
      << ", host_mode=" << (session.IsHost() ? 1 : 0)
      << ", peer_online=" << (session.PeerOnline() ? 1 : 0)
      << ", reconnect=" << session.ReconnectAttempts()
      << ", latency_ms=" << session.LatencyMs() << ")\n";
  out << "房间列表数量: " << room_infos_.size() << "\n";
  out << "最近日志:\n" << session.RecentLog();

  // 写到 Cocos 可写目录，路径同时回显在状态栏并追加到日志，方便联机排查时直接找到文件。
  std::string dir = FileUtils::getInstance()->getWritablePath();
  if (!dir.empty() && dir.back() != '/' && dir.back() != '\\') dir += '/';
  const std::string path = dir + "cardquest_diag.txt";
  std::ofstream file(path, std::ios::binary | std::ios::trunc);
  if (!file) {
    status_label_->setString("诊断导出失败：无法写入 " + path);
    return;
  }
  file << out.str();
  file.close();
  session.LogEvent("diagnostics exported: " + path);
  status_label_->setString("诊断已导出：" + path);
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
