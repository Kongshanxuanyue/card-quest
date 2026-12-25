#include <cstdlib>

#include "cocos2d.h"
#include "framework/MainMenu.h"
#include "framework/RewardScene.h"
#include "network/LobbyScene.h"
#include "network/NetCommon.h"
#include "network/NetSession.h"
#include "network/NetStatusOverlay.h"
#include "world/MenuScenes.h"
#ifdef _WIN32
#include <tchar.h>
#include "platform/win32/CCUtils-win32.h"
#endif

namespace {
using namespace cocos2d;

void StyleScene(Scene* scene) {
  const bool lobby = dynamic_cast<LobbyScene*>(scene) != nullptr;
  if (lobby) DecorateLobby(scene);
  if (lobby || scene->getChildByName("hero-hud")) uiutil::ClearRewardChoice();

  // 大厅自带提示层。进入冒险后交给 Director 显示，重绘手牌时不会被清除。
  auto director = Director::getInstance();
  if (lobby || !net::NetSession::Get().Started() || scene->getName() == "result") {
    director->setNotificationNode(nullptr);
    return;
  }
  auto status = director->getNotificationNode();
  if (!status) {
    status = NetStatusOverlay::create();
    director->setNotificationNode(status);
  }
  // 断线提示放在队伍信息下方或战斗标题上方，延迟始终留在右上角。
  const bool map = scene->getChildByName("map-root") != nullptr;
  for (auto child : status->getChildren()) {
    if (auto panel = dynamic_cast<LayerColor*>(child)) {
      panel->setIgnoreAnchorPointForPosition(false);
      panel->setAnchorPoint(Vec2::ANCHOR_MIDDLE);
      panel->setScale(.82f);
      panel->setPosition(480, map ? 553 : 619);
    } else if (auto latency = dynamic_cast<Label*>(child)) {
      latency->setPositionY(635);
    }
  }
}

class CardQuestApp final : public Application {
 public:
  bool applicationDidFinishLaunching() override {
    auto director = Director::getInstance();
    // 调试时可指定源码资源目录，独立发行包从程序旁的 Resources 加载。
#ifdef _WIN32
    if (const auto* assets = _wgetenv(L"CARDQUEST_RESOURCES"))
      FileUtils::getInstance()->addSearchPath(StringWideCharToUtf8(assets), true);
#else
    if (const auto* assets = std::getenv("CARDQUEST_RESOURCES"))
      FileUtils::getInstance()->addSearchPath(assets, true);
#endif
    auto view = GLViewImpl::createWithRect("CardQuest", {0, 0, 960, 640}, 1.0f, /*resizable=*/true);
    if (!view) return false;
    director->setOpenGLView(view);
    view->setDesignResolutionSize(960, 640, ResolutionPolicy::SHOW_ALL);
    // 大厅首次显示就要查询本机地址，须先初始化 Windows 网络库。
    if (!net::NetInit()) CCLOG("网络初始化失败，仍可进行单人冒险");
    auto menu = MenuScenes::createScene();
    if (!menu) return false;
    director->getEventDispatcher()->addCustomEventListener(Director::EVENT_AFTER_SET_NEXT_SCENE,
        [director](EventCustom*) { StyleScene(director->getRunningScene()); });
    director->runWithScene(menu);
    return true;
  }
  void applicationDidEnterBackground() override { Director::getInstance()->stopAnimation(); }
  void applicationWillEnterForeground() override { Director::getInstance()->startAnimation(); }
};

int RunApp() {
  CardQuestApp app;
  return app.run();
}
}  // 匿名命名空间

#ifdef _WIN32
int APIENTRY _tWinMain(HINSTANCE, HINSTANCE, LPTSTR, int) {
  return RunApp();
}
#endif

int main() {
  return RunApp();
}
