#include "NetStatusOverlay.h"

#include <string>

USING_NS_CC;

bool NetStatusOverlay::init() {
  if (!Node::init()) return false;

  const Size visible = Director::getInstance()->getVisibleSize();
  const Size panel_size(340, 42);

  panel_ = LayerColor::create(Color4B(12, 20, 30, 220), panel_size.width, panel_size.height);
  // 底部居中，避开大厅标题与房间列表。
  panel_->setPosition(Vec2((visible.width - panel_size.width) / 2, 16));
  panel_->setVisible(false);
  addChild(panel_, -1);

  label_ = Label::createWithSystemFont("", "Microsoft YaHei", 18);
  label_->setPosition(Vec2(panel_size.width / 2, panel_size.height / 2));
  label_->setTextColor(Color4B(255, 232, 150, 255));
  panel_->addChild(label_);

  // 右上角网络质量：绿/黄/红三档，连接正常时显示。
  latency_label_ = Label::createWithSystemFont("", "Microsoft YaHei", 15);
  latency_label_->setAnchorPoint(Vec2(1, 1));
  latency_label_->setPosition(Vec2(visible.width - 14, visible.height - 10));
  latency_label_->setVisible(false);
  addChild(latency_label_, 0);

  scheduleUpdate();
  return true;
}

void NetStatusOverlay::Show(const std::string& text) {
  label_->setString(text);
  panel_->setVisible(true);
}

// 状态提示层只读 NetSession，不参与业务；每帧根据 LinkState 切换文案，
// 并用 connected_timer_ 让“已重新连接”短暂显示后自动隐藏。
void NetStatusOverlay::update(float delta) {
  net::NetSession& session = net::NetSession::Get();
  const net::NetSession::LinkState state = session.State();

  // 再次掉线时立刻切回重连提示，不等“已重新连接”倒计时结束。
  if (state == net::NetSession::LinkState::kConnecting ||
      state == net::NetSession::LinkState::kPeerOffline) {
    connected_timer_ = 0.0f;
  } else if (connected_timer_ > 0.0f) {
    connected_timer_ -= delta;
    if (connected_timer_ <= 0.0f) panel_->setVisible(false);
  }

  const bool was_offline = last_state_ == net::NetSession::LinkState::kConnecting ||
                           last_state_ == net::NetSession::LinkState::kPeerOffline;

  if (state == net::NetSession::LinkState::kConnected && was_offline) {
    // 从掉线/重连状态恢复：短暂提示重连成功。
    Show("已重新连接");
    connected_timer_ = 1.5f;
  } else if (connected_timer_ <= 0.0f) {
    switch (state) {
      case net::NetSession::LinkState::kConnecting: {
        const int attempts = session.ReconnectAttempts();
        Show(attempts > 0 ? "正在重连…（第 " + std::to_string(attempts) + " 次）"
                          : "正在重连…");
        break;
      }
      case net::NetSession::LinkState::kPeerOffline:
        Show("对手已掉线，等待重连…");
        break;
      case net::NetSession::LinkState::kHostGone:
        Show("主机已离开");
        break;
      default:
        panel_->setVisible(false);
        break;
    }
  }

  // 延迟指示：只在连接正常且已测到 RTT 时显示；80ms 以下绿色、160ms 以下黄色、其余红色。
  const int latency = session.LatencyMs();
  if (latency > 0 && state == net::NetSession::LinkState::kConnected) {
    latency_label_->setString("延迟 " + std::to_string(latency) + "ms");
    const Color3B color = latency < 80 ? Color3B(96, 220, 130)
                                       : (latency < 160 ? Color3B(240, 200, 90)
                                                        : Color3B(240, 110, 100));
    latency_label_->setTextColor(Color4B(color.r, color.g, color.b, 255));
    latency_label_->setVisible(true);
  } else {
    latency_label_->setVisible(false);
  }

  last_state_ = state;
}
