
#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>

#include <vector>
#include <string>

using namespace geode::prelude;

namespace Batu {

    constexpr int TARGET_TPS = 2555;

    struct InputEvent {
        int frame;
        int button;
        bool down;
        bool player1;
    };

    struct Recorder {
        std::vector<InputEvent> events;
        bool recording = false;
        int levelID = -1;
        int deathFrame = -1;

        void reset() {
            events.clear();
            deathFrame = -1;
        }
    };

    static Recorder recorder;

    static int getFrame(GJBaseGameLayer* layer) {
        return static_cast<int>(
            layer->m_gameState.m_levelTime * TARGET_TPS
        ) + 1;
    }

    static std::string getSummary() {
        if (recorder.events.empty()) {
            return "No macro recorded yet.\n"
                   "Play a level first, then pause.";
        }

        int presses = 0;
        int releases = 0;

        for (auto const& event : recorder.events) {
            if (event.down)
                ++presses;
            else
                ++releases;
        }

        return fmt::format(
            "BATU COUNTER\n\n"
            "Recorded inputs: {}\n"
            "Presses: {}\n"
            "Releases: {}\n"
            "First frame: {}\n"
            "Last frame: {}\n"
            "TPS target: {}\n\n"
            "Macro data captured.\n"
            "Frame-window analysis is next.",
            recorder.events.size(),
            presses,
            releases,
            recorder.events.front().frame,
            recorder.events.back().frame,
            TARGET_TPS
        );
    }
}

// Capture input events
class $modify(BatuInputHook, GJBaseGameLayer) {

    void handleButton(bool down, int button, bool isPlayer1) {
        auto layer = PlayLayer::get();

        if (layer &&
            static_cast<GJBaseGameLayer*>(layer) == this &&
            Batu::recorder.recording &&
            !layer->m_player1->m_isDead &&
            !layer->m_levelEndAnimationStarted) {

            Batu::recorder.events.push_back({
                Batu::getFrame(this),
                button,
                down,
                isPlayer1
            });
        }

        GJBaseGameLayer::handleButton(
            down,
            button,
            isPlayer1
        );
    }
};

// Level recording lifecycle
class $modify(BatuPlayHook, PlayLayer) {

    void setupHasCompleted() {
        PlayLayer::setupHasCompleted();

        Batu::recorder.reset();

        Batu::recorder.levelID =
            m_level ? m_level->m_levelID.value() : -1;

        Batu::recorder.recording = !m_isPracticeMode;
    }

    void onQuit() {
        Batu::recorder.recording = false;
        PlayLayer::onQuit();
    }

    void levelComplete() {
        Batu::recorder.recording = false;
        PlayLayer::levelComplete();
    }
};

// Pause menu button
class $modify(BatuPauseHook, PauseLayer) {

    void customSetup() {
        PauseLayer::customSetup();

        auto sprite = ButtonSprite::create(
            "BATU COUNTER",
            "goldFont.fnt",
            "GJ_button_01.png",
            0.65f
        );

        auto button = CCMenuItemSpriteExtra::create(
            sprite,
            this,
            menu_selector(BatuPauseHook::onBatuCounter)
        );

        auto menu = CCMenu::create();
        menu->addChild(button);

        auto winSize =
            CCDirector::sharedDirector()->getWinSize();

        menu->setPosition({
            winSize.width / 2.f,
            30.f
        });

        menu->setID("batu-counter-menu"_spr);

        this->addChild(menu, 10);
    }

    void onBatuCounter(CCObject*) {
        FLAlertLayer::create(
            "Batu Counter",
            Batu::getSummary(),
            "OK"
        )->show();
    }
};
