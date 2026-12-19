
#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>

using namespace geode::prelude;

class $modify(BatuPlayLayer, PlayLayer) {
    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);

        static float elapsed = 0.f;
        static int frames = 0;

        elapsed += dt;
        frames++;

        if (elapsed >= 1.f) {
            log::info("Batu Frame Counter: {} FPS", frames);
            frames = 0;
            elapsed = 0.f;
        }
    }
};
