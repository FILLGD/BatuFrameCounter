
#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>

#include "analysis.hpp"

using namespace geode::prelude;

namespace {
    int frameCount = 0;
    int clicks = 0;
    int releases = 0;
    int lastClickFrame = -1;
    int clickGap = -1;

    int fpsFrames = 0;
    float fpsTimer = 0.f;
    float fps = 0.f;

    bool menuOpen = true;

    CCLayerColor* panel = nullptr;
    CCLabelBMFont* stats = nullptr;
    CCLabelBMFont* analysisLabel = nullptr;
    CCMenu* toggleMenu = nullptr;

    PlayLayer* activeLayer = nullptr;

    std::vector<BatuAnalysis::InputWindow> windows;
}

class $modify(BatuPlayLayer, PlayLayer) {

    void togglePanel(CCObject*) {
        menuOpen = !menuOpen;

        if (panel)
            panel->setVisible(menuOpen);
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);

        if (activeLayer != this) {
            activeLayer = this;

            frameCount = 0;
            clicks = 0;
            releases = 0;
            clickGap = -1;
            lastClickFrame = -1;

            fps = 0.f;
            fpsFrames = 0;
            fpsTimer = 0.f;

            windows.clear();

            auto size = CCDirector::sharedDirector()->getWinSize();

            panel = CCLayerColor::create(
                {14, 17, 26, 235},
                220.f,
                190.f
            );

            panel->setAnchorPoint({0.f, 1.f});
            panel->setPosition({15.f, size.height - 205.f});
            addChild(panel, 9998);

            auto title = CCLabelBMFont::create(
                "BATU COUNTER",
                "bigFont.fnt"
            );

            title->setAnchorPoint({0.f, 0.5f});
            title->setPosition({12.f, 174.f});
            title->setScale(0.42f);
            title->setColor({90, 200, 255});
            panel->addChild(title);

            stats = CCLabelBMFont::create(
                "",
                "bigFont.fnt"
            );

            stats->setAnchorPoint({0.f, 1.f});
            stats->setPosition({12.f, 155.f});
            stats->setScale(0.36f);
            panel->addChild(stats);

            analysisLabel = CCLabelBMFont::create(
                "",
                "bigFont.fnt"
            );

            analysisLabel->setAnchorPoint({0.f, 1.f});
            analysisLabel->setPosition({12.f, 58.f});
            analysisLabel->setScale(0.34f);
            analysisLabel->setColor({100, 220, 150});
            panel->addChild(analysisLabel);

            auto toggleText = CCLabelBMFont::create(
                "BC",
                "bigFont.fnt"
            );

            auto toggle = CCMenuItemLabel::create(
                toggleText,
                this,
                menu_selector(BatuPlayLayer::togglePanel)
            );

            toggleMenu = CCMenu::create();
            toggleMenu->addChild(toggle);
            toggleMenu->setPosition({
                size.width - 35.f,
                size.height - 35.f
            });

            addChild(toggleMenu, 10000);
        }

        ++frameCount;
        ++fpsFrames;
        fpsTimer += dt;

        if (fpsTimer >= 0.25f) {
            fps = fpsFrames / fpsTimer;
            fpsFrames = 0;
            fpsTimer = 0.f;
        }

        if (stats) {
            stats->setString(fmt::format(
                "FPS: {:.1f}\n"
                "TPS TARGET: 2555\n"
                "FRAME: {}\n"
                "CLICKS: {}\n"
                "RELEASES: {}\n"
                "CLICK GAP: {}",
                fps,
                frameCount,
                clicks,
                releases,
                clickGap < 0
                    ? "-"
                    : std::to_string(clickGap)
            ).c_str());
        }

        if (analysisLabel) {
            auto result = BatuAnalysis::calculate(
                windows,
                1.0,
                2555.0
            );

            if (result.valid) {
                analysisLabel->setString(fmt::format(
                    "PRECISION: {:.4f}\n"
                    "SUCCESS: {:.6f}%\n"
                    "ATTEMPTS: {:.2f}",
                    result.precision,
                    result.successChance * 100.0,
                    result.expectedAttempts
                ).c_str());
            }
            else {
                analysisLabel->setString(
                    "ANALYSIS: WAITING FOR DATA"
                );
            }
        }
    }
};

class $modify(BatuInputLayer, GJBaseGameLayer) {

    void handleButton(bool down, int button, bool isPlayer1) {
        GJBaseGameLayer::handleButton(
            down,
            button,
            isPlayer1
        );

        auto layer = PlayLayer::get();

        if (!layer ||
            static_cast<GJBaseGameLayer*>(layer) != this)
            return;

        if (down) {
            ++clicks;

            if (lastClickFrame >= 0) {
                clickGap = frameCount - lastClickFrame;

                windows.push_back({
                    frameCount / 2555.0,
                    static_cast<double>(clickGap)
                });
            }

            lastClickFrame = frameCount;
        }
        else {
            ++releases;
        }
    }
};
