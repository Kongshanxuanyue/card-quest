// [C集成-05] C（刘建韬）：新集成入口。
// 启动流程、StyleScene、资源路径和场景样式复制自 D（谢柯）的
// examples/card-quest/main.cpp；入口改为 B 的 MenuScenes。

#ifdef _WIN32
#include <windows.h>
#include <tchar.h>
#endif

#include <cstdlib>

#include "cocos2d.h"
#include "content/Content.h"
#include "framework/Gallery.h"
#include "framework/GamePalette.h"
#include "framework/RewardScene.h"
#include "framework/SceneUtil.h"
#include "framework/SceneUtilInternal.h"
#include "network/LobbyScene.h"
#include "world/MenuScenes.h"
#include "world/Run.h"
#ifdef _WIN32
#include "platform/win32/CCUtils-win32.h"
#endif

namespace {
using namespace cocos2d;
using namespace palette;

// [C集成-05] D（谢柯）贡献：大厅装饰。
void StyleLobby(Scene* scene) {
  LayerColor* background = nullptr;
  for (auto child : scene->getChildren()) {
    background = dynamic_cast<LayerColor*>(child);
    if (background) break;
  }
  if (!background || background->getChildByName("lobby-panel")) return;
  uiutil::PageGround(background);
  uiutil::Surface(background, {552, 412}, {480, 305}, kPanel, 28, true)->setName("lobby-panel");
  for (const auto& role : core::Characters()) {
    const bool warrior = role.id == core::CharacterId::kWarrior;
    const float x = warrior ? 105.f : 855.f;
    uiutil::RoundedArt(background, warrior ? "ui/warden.jpg" : "ui/herbalist.jpg",
                       {154, 204}, {x, 353}, 22);
    uiutil::MakeTitle(background, role.name, 24, {x, 222}, kText);
    uiutil::MakeLabel(background, warrior ? "护盾 · 连击" : "叠毒 · 引爆", 16, {x, 184}, kCyan);
  }
  uiutil::MakeLabel(scene, "同机可直接加入。局域网请先用退格键清空地址，再输入房主的 IPv4 地址。",
                    16, {480, 62}, kMuted);
}

// [C集成-05] D（谢柯）贡献：地图和大厅的场景样式。
void StyleScene(Scene* scene) {
  if (scene->getChildByName("hero-hud")) {
    uiutil::ClearRewardChoice();
    return;
  }
  if (dynamic_cast<LobbyScene*>(scene)) {
    uiutil::ClearRewardChoice();
    StyleLobby(scene);
    return;
  }
  for (auto root : scene->getChildren()) {
    if (root->getChildByName("map-art")) return;
    bool is_map = false;
    for (auto child : root->getChildren()) {
      auto label = dynamic_cast<Label*>(child);
      if (label && label->getString() == "冒险地图") is_map = true;
    }
    if (!is_map) continue;
    uiutil::DecorateMap(root);
    const auto players = core::Run::Get().MakeSetups();
    if (players.size() != 1) return;
    const auto& player = players.front();
    uiutil::MakePanelButton(root, "退出", {370, 598}, 86, kSecondary, [] {
      core::Run::Get().Reset();
      Director::getInstance()->popScene();
    });
    uiutil::MakePanelButton(root, "本局牌组", {488, 598}, 128, kSecondary, [deck = player.deck] {
      Director::getInstance()->pushScene(uiutil::CreateDeckScene(deck));
    });
    uiutil::MakeLeftLabel(root, "牌组  " + std::to_string(player.deck.size()) +
                          "    遗物  " + std::to_string(player.relics.size()), 17, 572, 598, kCyan);
    return;
  }
}

class CardQuestApp final : public Application {
 public:
  bool applicationDidFinishLaunching() override {
    auto director = Director::getInstance();
#ifdef _WIN32
    if (const auto* assets = _wgetenv(L"CARDQUEST_RESOURCES"))
      FileUtils::getInstance()->addSearchPath(StringWideCharToUtf8(assets), true);
#else
    if (const auto* assets = std::getenv("CARDQUEST_RESOURCES"))
      FileUtils::getInstance()->addSearchPath(assets, true);
#endif
    auto view = GLViewImpl::createWithRect("CardQuest", {0, 0, 960, 640});
    if (!view) return false;
    director->setOpenGLView(view);
    view->setDesignResolutionSize(960, 640, ResolutionPolicy::SHOW_ALL);

    // [C集成-05] C（刘建韬）：主流程改用 B 的 MenuScenes。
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
}  // 匿名命名空间

#ifdef _WIN32
// [C集成-05] C（刘建韬）：Windows 使用 WinMain，匹配 cocos 的 /SUBSYSTEM:WINDOWS。
int APIENTRY _tWinMain(HINSTANCE, HINSTANCE, LPTSTR, int) {
  CardQuestApp app;
  return app.run();
}
#else
int main() {
  CardQuestApp app;
  return app.run();
}
#endif
