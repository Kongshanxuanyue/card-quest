#include "network/NetSession.h"

namespace net {

// 骨架阶段的空实现，后面由 C 补主机/客户端逻辑。
struct NetSession::Impl {
};

NetSession& NetSession::Get() {
  static NetSession instance;
  return instance;
}

NetSession::NetSession() : impl_(new Impl()) {}

NetSession::~NetSession() = default;

bool NetSession::StartHost(int port) {
  (void)port;
  return false;
}

bool NetSession::Join(const std::string& ip, int port) {
  (void)ip;
  (void)port;
  return false;
}

bool NetSession::PeerOnline() const {
  return false;
}

void NetSession::Close() {
}

bool NetSession::IsHost() const {
  return false;
}

bool NetSession::Started() const {
  return false;
}

void NetSession::Send(const std::string& line) {
  (void)line;
}

void NetSession::SendState(const std::string& line) {
  (void)line;
}

bool NetSession::Poll(std::string* line) {
  (void)line;
  return false;
}

}  // namespace net
