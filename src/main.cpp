
#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>

#include <vector>
#include <string>
#include <cstdint>
#include <algorithm>

using namespace geode::prelude;

namespace Batu {

    constexpr int MIN_TPS = 1;
    constexpr int MAX_TPS = 10000;
    constexpr int DEFAULT_TPS = 240;

    // Common presets. Custom values are also possible with +/- buttons.
    constexpr int TPS_PRESETS[] = {
        240, 360, 480, 720, 1200, 1440, 2555
    };

    struct InputEvent {
        int64_t frame = 0;
        int button = 0;
        bool down = false;
        bool player1 = true;
    };

    struct Recorder {
        std::vector<InputEvent> events;

        bool recording = false;
        int levelID = -1;
        int64_t deathFrame = -1;
        int tps = DEFAULT_TPS;

        void reset() {
            events.clear();
            deathFrame = -1;
        }
    };

    static Recorder recorder;

    static int getTPS() {
        int value = Mod::get()->getSavedValue<int>(
            "recording-tps",
            DEFAULT_TPS
        );

        return std::clamp(value, MIN_TPS, MAX_TPS);
    }

    static void setTPS(int value) {
        recorder.tps = std::clamp(
            value,
            MIN_TPS,
            MAX_TPS
        );

        Mod::get()->setSavedValue<int>(
            "recording-tps",
            recorder.tps
        );
    }

    static void changeTPS(int amount) {
        setTPS(recorder.tps + amount);
    }

    static void nextPreset() {
        int current = recorder.tps;
        int next = TPS_PRESETS[0];

        for (size_t i = 0;
             i < std::size(TPS_PRESETS);
             ++i) {

            if (TPS_PRESETS[i] > current) {
                next = TPS_PRESETS[i];
                setTPS(next);
                return;
            }
        }

        setTPS(TPS_PRESETS[0]);
    }

    // Macro timeline frame, based on the selected recording TPS.
    static int64_t getFrame(GJBaseGameLayer* layer) {
        if (!layer)
            return 0;

        double time = layer->m_gameState.m_levelTime;

        if (time < 0.0)
            time = 0.0;

        return static_cast<int64_t>(
            time * static_cast<double>(recorder.tps)
        );
    }

    static std::string getSummary() {
        if (recorder.events.empty()) {
            return fmt::format(
                "No macro inputs recorded.\n\n"
                "Selected TPS: {}\n"
                "Start a normal level and make some inputs.",
                recorder.tps
            );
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
            "BATU FRAME COUNTER\n\n"
            "Recorded inputs: {}\n"
            "Presses: {}\n"
            "Releases: {}\n"
            "First frame: {}\n"
            "Last frame: {}\n"
            "Recording TPS: {}\n"
            "Level ID: {}\n\n"
            "Macro recording is active only during gameplay.",
            recorder.events.size(),
            presses,
            releases,
            recorder.events.front().frame,
            recorder.events.back().frame,
            recorder.tps,
            recorder.levelID
        );
    }

    static std::string getTPSLabel() {
        return fmt::format("TPS: {}", recorder.tps);
    }
}

// Capture input events.
class $modify(BatuInputHook, GJBaseGameLayer) {

    void handleButton(bool down, int button, bool isPlayer1) {
        auto layer = PlayLayer::get();

        if (
            layer &&
            static_cast<GJBaseGameLayer*>(layer) == this &&
            Batu::recorder.recording &&
            layer->m_player1 &&
            !layer->m_player1->m_isDead &&
            !layer->m_levelEndAnimationStarted
        ) {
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

// Level recording lifecycle.
class $modify(BatuPlayHook, PlayLayer) {

    void setupHasCompleted() {
        PlayLayer::setupHasCompleted();

        Batu::recorder.reset();

        Batu::recorder.tps = Batu::getTPS();

        Batu::recorder.levelID =
            m_level ? m_level->m_levelID.value() : -1;

        // This first-stage recorder records normal mode only.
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

// Pause menu.
class $modify(BatuPauseHook, PauseLayer) {

    CCMenuItemSpriteExtra* createBatuButton(
        const char* text,
        SEL_MenuHandler callback
    ) {
        auto sprite = ButtonSprite::create(
            text,
            "goldFont.fnt",
            "GJ_button_01.png",
            0.55f
        );

        return CCMenuItemSpriteExtra::create(
            sprite,
            this,
            callback
        );
    }

    void customSetup() {
        PauseLayer::customSetup();

        auto winSize =
            CCDirector::sharedDirector()->getWinSize();

        auto menu = CCMenu::create();
        menu->setID("batu-counter-menu"_spr);

        auto counterButton = createBatuButton(
            "BATU COUNTER",
            menu_selector(BatuPauseHook::onBatuCounter)
        );

        auto presetButton = createBatuButton(
            Batu::getTPSLabel().c_str(),
            menu_selector(BatuPauseHook::onNextPreset)
        );

        auto minusButton = createBatuButton(
            "TPS -1",
            menu_selector(BatuPauseHook::onTPSMinus)
        );

        auto plusButton = createBatuButton(
            "TPS +1",
            menu_selector(BatuPauseHook::onTPSPlus)
        );

        menu->addChild(counterButton);
        menu->addChild(presetButton);
        menu->addChild(minusButton);
        menu->addChild(plusButton);

        counterButton->setPosition({0.f, 42.f});
        presetButton->setPosition({0.f, 8.f});
        minusButton->setPosition({-65.f, -26.f});
        plusButton->setPosition({65.f, -26.f});

        menu->setPosition({
            winSize.width / 2.f,
            48.f
        });

        this->addChild(menu, 10);
    }

    void onBatuCounter(CCObject*) {
        FLAlertLayer::create(
            "Batu Counter",
            Batu::getSummary(),
            "OK"
        )->show();
    }

    void onNextPreset(CCObject*) {
        Batu::nextPreset();

        FLAlertLayer::create(
            "Recording TPS",
            fmt::format(
                "Selected TPS: {}\n\n"
                "This value will be used for the next recording.",
                Batu::recorder.tps
            ),
            "OK"
        )->show();
    }

    void onTPSMinus(CCObject*) {
        Batu::changeTPS(-1);

        FLAlertLayer::create(
            "Recording TPS",
            fmt::format(
                "Selected TPS: {}",
                Batu::recorder.tps
            ),
            "OK"
        )->show();
    }

    void onTPSPlus(CCObject*) {
        Batu::changeTPS(1);

        FLAlertLayer::create(
            "Recording TPS",
            fmt::format(
                "Selected TPS: {}",
                Batu::recorder.tps
            ),
            "OK"
        )->show();
    }
};
