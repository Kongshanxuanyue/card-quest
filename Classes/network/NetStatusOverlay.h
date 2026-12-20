#pragma once

// ============================================================================
// 主责：C（联机与平台）
// 说明：可复用的重连状态提示层。加到任意场景即可自动跟随连接状态显示：
//       正在重连 / 已重新连接 / 对手已掉线。
// ============================================================================

#include "cocos2d.h"
#include "network/NetSession.h"

class NetStatusOverlay : public cocos2d::Node {
 public:
  CREATE_FUNC(NetStatusOverlay);

  bool init() override;
  void update(float delta) override;

 private:
  void Show(const std::string& text);

  cocos2d::LayerColor* panel_ = nullptr;
  cocos2d::Label* label_ = nullptr;
  // 右上角的延迟指示，连接正常时一直显示。
  cocos2d::Label* latency_label_ = nullptr;
  net::NetSession::LinkState last_state_ = net::NetSession::LinkState::kStopped;
  // 重连成功后短暂显示“已重新连接”，倒计时结束再隐藏。
  float connected_timer_ = 0.0f;
};
