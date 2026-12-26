#pragma once

// ============================================================================
// 主责：C（联机与平台）
// 说明：联机大厅：局域网房间列表、房间名/IP 输入、创建/加入房间、选角/准备/开始、
//       连接状态提示与诊断导出。主菜单和地图入口通过 SetNavigation 注入，
//       C 不直接依赖 B/D 的场景类；连接/广播由 update() 每帧推进。
// ============================================================================

#include <array>
#include <functional>
#include <string>
#include <vector>

#include "cocos2d.h"
#include "ui/CocosGUI.h"
#include "content/Types.h"
#include "network/Discovery.h"
#include "network/NetSession.h"

// 联机大厅：局域网房间列表、手动输入 IP、创建/加入房间、选择角色、准备、开始。
// 地图/主菜单入口由集成层通过 SetNavigation 注入，C 不直接依赖 B/D 的场景类。
// [C集成-07] C（刘建韬）：大厅改用原生 EditBox 输入，新增输入框成员与回调。
class LobbyScene : public cocos2d::Scene, public cocos2d::ui::EditBoxDelegate {
 public:
  using SceneFactory = std::function<cocos2d::Scene*()>;

  // 集成层在进入大厅前设置：主菜单、主机地图、客户端地图。
  static void SetNavigation(SceneFactory main_menu, SceneFactory map_host,
                            SceneFactory map_client);

  static cocos2d::Scene* createScene();
  bool init() override;
  void update(float delta) override;

  // [C集成-07] C（刘建韬）：原生输入框回调，Windows 下走系统输入控件，支持中文输入法。
  void editBoxTextChanged(cocos2d::ui::EditBox* edit_box, const std::string& text) override;
  void editBoxReturn(cocos2d::ui::EditBox* edit_box) override;
  void editBoxEditingDidBegin(cocos2d::ui::EditBox* edit_box) override;
  void editBoxEditingDidEndWithAction(
      cocos2d::ui::EditBox* edit_box,
      cocos2d::ui::EditBoxDelegate::EditBoxEndAction action) override;

  CREATE_FUNC(LobbyScene);

 private:
  void OnCreateRoom();
  // [C集成-08] C（刘建韬）：连接是异步的，成功后统一走这里进入选角。
  void FinishJoin(const std::string& target);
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

  // 局域网发现相关
  void RefreshRoomList();
  void SelectRoom(int index);
  void SetRoomListVisible(bool visible);
  void UpdateHostLabels();
  void CopyHostIp();

  // 房间名编辑与离开房间
  void BeginRenameRoom();
  void ConfirmRoomName();
  void CancelRenameRoom();
  void AppendRoomChar(char ch);
  void BackspaceRoomName();
  void RefreshRoomNameLabel();
  void LeaveRoom();

  // [C集成-09] C（刘建韬）：一键导出 IP、端口、连接状态与最近日志。
  void ExportDiagnostics();

  // 大厅主状态：hosting_ 建房中、joined_ 已加入、connecting_ 后台连接中。
  // 三者互斥，界面按钮显隐和消息处理都按这组状态分支。
  bool hosting_ = false;
  bool peer_ready_ = false;
  bool joined_ = false;
  // [C集成-08] C（刘建韬）：正在后台连接主机，界面不阻塞，超时或失败给出提示。
  bool connecting_ = false;
  float connect_wait_ = 0.0f;
  // 异步连接目标；成功后在 FinishJoin 中显示，失败时用于日志与自动回退 9528。
  std::string pending_ip_;
  // [C集成-09] C（刘建韬）：实际监听端口、客户端目标端口与手动连接自动回退标记。
  int host_port_ = net::kPort;
  int join_port_ = net::kPort;
  int pending_port_ = net::kPort;
  bool join_auto_port_ = false;
  bool peer_seen_ = false;
  std::string ip_ = "127.0.0.1";
  core::CharacterId host_character_ = core::CharacterId::kWarrior;
  core::CharacterId client_character_ = core::CharacterId::kPoisoner;

  // 键盘输入当前作用于 IP 还是房间名。
  enum class InputMode { kIp, kRoomName };
  InputMode input_mode_ = InputMode::kIp;
  std::string room_name_backup_;
  bool host_gone_flag_ = false;
  bool editing_text_ = false;

  // [C集成-07] C（刘建韬）：房间名与主机 IP 的输入框及其标题。
  cocos2d::ui::EditBox* ip_edit_ = nullptr;
  cocos2d::ui::EditBox* name_edit_ = nullptr;
  cocos2d::Label* name_caption_ = nullptr;
  cocos2d::Label* ip_caption_ = nullptr;

  // 房间发现：主机广播，客户端浏览；room_buttons_/room_ips_/room_ports_ 固定 4 个槽位，
  // 与 RefreshRoomList 的显示上限一致，避免房间很多时频繁创建销毁控件。
  net::RoomBroadcaster broadcaster_;
  net::RoomBrowser browser_;
  std::vector<net::RoomInfo> room_infos_;
  std::array<cocos2d::MenuItemLabel*, 4> room_buttons_{};
  std::array<std::string, 4> room_ips_{};
  // [C集成-09] C（刘建韬）：房间列表对应的 TCP 端口，来自发现广播。
  std::array<int, 4> room_ports_{};
  cocos2d::Menu* room_menu_ = nullptr;
  cocos2d::Label* room_list_title_ = nullptr;
  cocos2d::Label* room_hint_label_ = nullptr;
  float broadcast_timer_ = 0.0f;

  // 主机信息：房间名、人数、本机 IP、复制按钮。
  std::string room_name_;
  std::string local_ip_;
  cocos2d::Label* room_name_label_ = nullptr;
  cocos2d::MenuItemLabel* rename_button_ = nullptr;
  cocos2d::Label* room_info_label_ = nullptr;
  cocos2d::Label* host_ip_label_ = nullptr;
  cocos2d::MenuItemLabel* copy_ip_button_ = nullptr;
  cocos2d::MenuItemLabel* return_lobby_button_ = nullptr;

  cocos2d::Label* status_label_ = nullptr;
  cocos2d::Label* ip_label_ = nullptr;
  cocos2d::MenuItemLabel* create_button_ = nullptr;
  cocos2d::MenuItemLabel* join_button_ = nullptr;
  cocos2d::MenuItemLabel* ready_button_ = nullptr;
  cocos2d::MenuItemLabel* start_button_ = nullptr;
  std::array<cocos2d::MenuItemLabel*, 2> char_buttons_{};
};
