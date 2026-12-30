#pragma once

using namespace geode::prelude;

#include "EditorIDs.hpp"
#include <gdr/gdr.hpp>

struct Replay : gdr::Replay<Replay, gdr::Input<>> {};

class Shake : public CCActionInterval {

private:

    CCPoint m_initialPosition = {0, 0};

    float m_strength = 0.f;

    Shake(float strength)
        : m_strength(strength) {}

    void startWithTarget(CCNode* target) override {
        CCActionInterval::startWithTarget(target);

        m_initialPosition = target->getPosition();
    }

    void update(float time) override {
        m_pTarget->setPosition(m_initialPosition + CCPoint{(CCRANDOM_0_1() * 2 - 1) * m_strength, 0});
    }

public:

    static Shake* create(float duration, float strength) {
        Shake* ret = new Shake(strength);

        if (ret->initWithDuration(duration)) {
            ret->autorelease();
            return ret;
        }

        delete ret;
        return nullptr;
    }

};

// Geode v6: paths are saved as UTF-8 strings
static std::string pathToUtf8(std::filesystem::path const& path) {
    auto u8 = path.u8string();
    return std::string(u8.begin(), u8.end());
}

static std::filesystem::path utf8ToPath(std::string const& str) {
    return std::filesystem::path(std::u8string(str.begin(), str.end()));
}

template <string::ConstexprString S, typename T>
const T& getSetting() {
    static T value = (
        listenForSettingChanges<T>(S.data(), [](T val) {
            value = val;
        }),
        Mod::get()->getSettingValue<T>(S.data())
    );

    return value;
}

static std::string getIDString(GJGameLevel* level) {
    return fmt::format("{}-{}", EditorIDs::getID(level), static_cast<int>(level->m_levelType));
}

static void setHookEnabled(std::string_view name, bool enabled) {
    for (auto hook : Mod::get()->getHooks()) {
        if (hook->getDisplayName() == name) {
            (void)(enabled ? hook->enable() : hook->disable());
            break;
        }
    }
}

// "Arrow" uses the same layout as "Circle"
static bool isMania() {
    return getSetting<"mania-style", bool>();
}

// geode/config/<mod id>/charts and /skins
static std::filesystem::path configFolder(char const* name) {
    auto dir = utf8ToPath(Mod::get()->getConfigDir().string()) / name;
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    return dir;
}

// skins/arrow.png replaces the default arrow (white images tint best)
static CCSprite* arrowSprite() {
    auto custom = configFolder("skins") / "arrow.png";
    std::error_code ec;
    if (std::filesystem::exists(custom, ec)) {
        if (auto spr = CCSprite::create(pathToUtf8(custom).c_str())) return spr;
    }
    return CCSprite::create("arrow.png"_spr);
}

static bool isUpscroll() {
    return false; // targets at the bottom, notes fall from above
}

static bool isRoundNote() {
    if (isMania()) return true;

    auto style = getSetting<"note-style", std::string>();
    return style == "Circle" || style == "Arrow";
}
