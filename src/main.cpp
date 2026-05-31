#include <Geode/Geode.hpp>
#include <Geode/modify/CCKeyboardDispatcher.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>

using namespace geode::prelude;

static std::string pendingKey(int levelID) {
    return fmt::format("pending_startpos_{}", levelID);
}

static int getGamemode(PlayerObject* p) {
    if (p->m_isShip)   return 1;
    if (p->m_isBall)   return 2;
    if (p->m_isBird)   return 3;
    if (p->m_isDart)   return 4;
    if (p->m_isRobot)  return 5;
    if (p->m_isSpider) return 6;
    if (p->m_isSwing)  return 7;
    return 0;
}

static Speed getSpeed(float ps) {
    if (ps < 281.f) return Speed::Slow;
    if (ps < 349.f) return Speed::Normal;
    if (ps < 427.f) return Speed::Fast;
    if (ps < 522.f) return Speed::Faster;
    return Speed::Fastest;
}

static const char* speedName(Speed s) {
    switch (s) {
        case Speed::Slow:    return "slow";
        case Speed::Normal:  return "normal";
        case Speed::Fast:    return "fast";
        case Speed::Faster:  return "faster";
        case Speed::Fastest: return "fastest";
        default:             return "?";
    }
}

class $modify(MyKeyboardDispatcher, CCKeyboardDispatcher) {
    bool dispatchKeyboardMSG(cocos2d::enumKeyCodes key, bool isDown, bool isRepeat, double dt) {
        bool ret = CCKeyboardDispatcher::dispatchKeyboardMSG(key, isDown, isRepeat, dt);

        if (key == cocos2d::enumKeyCodes::KEY_C && isDown && !isRepeat) {
            auto* pl = PlayLayer::get();
            if (pl && pl->m_isPracticeMode && pl->m_player1) {
                auto* p = pl->m_player1;
                float x      = p->getPositionX();
                float y      = p->getPositionY();
                int   gm     = getGamemode(p);
                Speed spd    = getSpeed(p->m_playerSpeed);
                float isMini = p->getScaleX() < 0.9f ? 1.f : 0.f;
                float isFlip = p->m_isUpsideDown ? 1.f : 0.f;

                int levelID = pl->m_level->m_levelID.value();
                auto skey = pendingKey(levelID);
                auto entries = Mod::get()->getSavedValue<std::vector<std::vector<float>>>(skey, {});
                entries.push_back({x, y, (float)gm, (float)spd, isMini, isFlip});
                Mod::get()->setSavedValue(skey, entries);

                Notification::create(
                    fmt::format("startpos saved — {} | {}{}", speedName(spd),
                        gm == 0 ? "cube" : gm == 1 ? "ship" : gm == 2 ? "ball" :
                        gm == 3 ? "ufo" : gm == 4 ? "wave" : gm == 5 ? "robot" :
                        gm == 6 ? "spider" : "swing",
                        isMini > 0.5f ? " mini" : ""),
                    NotificationIcon::Success
                )->show();
            }
        }

        return ret;
    }
};

class $modify(MyLevelEditorLayer, LevelEditorLayer) {
    bool init(GJGameLevel* level, bool noUI) {
        if (!LevelEditorLayer::init(level, noUI)) return false;

        auto skey = pendingKey(level->m_levelID.value());
        auto entries = Mod::get()->getSavedValue<std::vector<std::vector<float>>>(skey, {});
        if (entries.empty()) return true;

        auto copy = entries;
        Mod::get()->setSavedValue(skey, std::vector<std::vector<float>>{});

        Loader::get()->queueInMainThread([this, copy]() {
            int placed = 0;
            int updated = 0;

            for (auto& e : copy) {
                if (e.size() < 6) continue;

                float tx = e[0];
                StartPosObject* existing = nullptr;

                auto* objs = this->m_objects;
                for (unsigned i = 0; i < objs->count(); ++i) {
                    auto* go = static_cast<GameObject*>(objs->objectAtIndex(i));
                    if (go->m_objectID == 31 && std::abs(go->getPositionX() - tx) < 30.f) {
                        existing = static_cast<StartPosObject*>(go);
                        break;
                    }
                }

                StartPosObject* target = existing;
                if (!target) {
                    target = static_cast<StartPosObject*>(
                        this->createObject(31, {e[0], e[1]}, false)
                    );
                    if (target) ++placed;
                } else {
                    ++updated;
                }

                if (!target || !target->m_startSettings) continue;

                target->m_startSettings->m_startMode   = (int)e[2];
                target->m_startSettings->m_startSpeed  = (Speed)(int)e[3];
                target->m_startSettings->m_startMini   = e[4] > 0.5f;
                target->m_startSettings->m_isFlipped   = e[5] > 0.5f;
                target->m_startSettings->m_resetCamera = false;
            }

            gd::string msg;
            if (placed > 0 && updated > 0)
                msg = fmt::format("{} placed, {} updated — save!", placed, updated);
            else if (placed > 0)
                msg = fmt::format("{} startpos placed — save!", placed);
            else
                msg = fmt::format("{} startpos updated — save!", updated);

            Notification::create(msg, NotificationIcon::Success)->show();
        });

        return true;
    }
};
