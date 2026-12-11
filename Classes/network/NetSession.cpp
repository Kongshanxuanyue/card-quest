#include "network/NetSession.h"

#include "NetClient.h"
#include "NetHost.h"

namespace net {

struct NetSession::Impl {
  NetHost host;
  NetClient client;
  bool host_mode = false;
  bool started = false;
  std::string last_state;
};

NetSession& NetSession::Get() {
  static NetSession instance;
  return instance;
}

NetSession::NetSession() : impl_(new Impl()) {}

NetSession::~NetSession() = default;

bool NetSession::StartHost(int port) {
  Close();
  impl_->host_mode = true;
  impl_->started = impl_->host.Start(port);
  return impl_->started;
}

bool NetSession::Join(const std::string& ip, int port) {
  Close();
  impl_->host_mode = false;
  impl_->started = impl_->client.Connect(ip, port);
  return impl_->started;
}

bool NetSession::PeerOnline() const {
  return impl_->host_mode ? impl_->host.HasClient() : impl_->client.IsConnected();
}

bool NetSession::IsHost() const {
  return impl_->host_mode;
}

bool NetSession::Started() const {
  return impl_->started;
}

void NetSession::Send(const std::string& line) {
  if (!impl_->started) return;
  if (impl_->host_mode) {
    impl_->host.SendLine(line);
  } else {
    impl_->client.SendLine(line);
  }
}

void NetSession::SendState(const std::string& line) {
  impl_->last_state = line;
  Send(line);
}

bool NetSession::Poll(std::string* line) {
  if (!impl_->started) return false;
  if (impl_->host_mode) {
    if (impl_->host.ConsumeNewConnection() && !impl_->last_state.empty()) {
      impl_->host.SendLine(impl_->last_state);  // 断线重连：补发当前状态
    }
    return impl_->host.PollLine(line);
  }
  return impl_->client.PollLine(line);
}

void NetSession::Close() {
  impl_->host.Stop();
  impl_->client.Stop();
  impl_->started = false;
  impl_->last_state.clear();
}

}  // namespace net
