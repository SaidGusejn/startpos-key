#include <Geode/Geode.hpp>
#include <Geode/loader/SettingV3.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/EditorPauseLayer.hpp>
#include <sstream>
#include <cstdio>

using namespace geode::prelude;

struct SPState {
    int mode = 0;          // 0 cube, 1 ship, 2 ball, 3 ufo, 4 wave, 5 robot, 6 spider, 7 swing
    bool flipped = false;
    float speed = 0.9f;
    bool mini = false;
    bool dual = false;
};

template <class T>
static int modeOf(T* p) {
    if (p->m_isShip) return 1;
    if (p->m_isBall) return 2;
    if (p->m_isBird) return 3;
    if (p->m_isDart) return 4;
    if (p->m_isRobot) return 5;
    if (p->m_isSpider) return 6;
    if (p->m_isSwing) return 7;
    return 0;
}

static Speed speedOf(float s) {
    if (s < 0.8f) return Speed::Slow;
    if (s < 1.0f) return Speed::Normal;
    if (s < 1.2f) return Speed::Fast;
    if (s < 1.45f) return Speed::Faster;
    return Speed::Fastest;
}

static StartPosObject* placeStartPos(LevelEditorLayer* ed, CCPoint pos, SPState st) {
    auto sp = typeinfo_cast<StartPosObject*>(ed->createObject(31, pos, false));
    if (!sp || !sp->m_startSettings) return nullptr;

    auto s = sp->m_startSettings;
    auto lvl = ed->m_levelSettings;

    s->m_startMode = st.mode;
    s->m_isFlipped = st.flipped;
    s->m_startSpeed = speedOf(st.speed);
    s->m_startMini = st.mini;
    s->m_startDual = st.dual;

    if (lvl) {
        s->m_platformerMode = lvl->m_platformerMode;
        s->m_twoPlayerMode = lvl->m_twoPlayerMode;
        s->m_mirrorMode = lvl->m_mirrorMode;
        s->m_rotateGameplay = lvl->m_rotateGameplay;
        s->m_reverseGameplay = lvl->m_reverseGameplay;
        s->m_resetCamera = lvl->m_resetCamera;
    }

    int layer = (int)Mod::get()->getSettingValue<int64_t>("startpos-layer");
    sp->m_editorLayer = layer < 0 ? ed->m_currentLayer : layer;
    return sp;
}

// ---------- export (in-game) ----------

static void exportCode(PlayLayer* pl) {
    if (!pl || !pl->m_player1) return;

    std::string out = "SPK1";
    int count = 0;
    auto add = [&](CCPoint p, int mode, bool flip, float speed, bool mini, bool dual) {
        out += fmt::format("|{:.2f},{:.2f},{},{},{:.2f},{},{}",
            p.x, p.y, mode, flip ? 1 : 0, speed, mini ? 1 : 0, dual ? 1 : 0);
        count++;
    };

    auto p1 = pl->m_player1;
    bool mini = p1->m_vehicleSize != 1.f;

    if (Mod::get()->getSettingValue<bool>("startpos-at-checkpoints")) {
        if (pl->m_checkpointArray) {
            for (auto cp : CCArrayExt<CheckpointObject*>(pl->m_checkpointArray)) {
                auto pc = cp->m_player1Checkpoint;
                auto obj = cp->m_physicalCheckpointObject;
                if (!pc || !obj) continue;
                add(obj->getPosition(), modeOf(pc), pc->m_isUpsideDown,
                    p1->m_playerSpeed, mini, cp->m_gameState.m_isDualMode);
            }
        }
    } else {
        add(p1->getPosition(), modeOf(p1), p1->m_isUpsideDown,
            p1->m_playerSpeed, mini, pl->m_gameState.m_isDualMode);
    }

    if (count == 0) {
        Notification::create("No checkpoints found", NotificationIcon::Error)->show();
        return;
    }
    geode::utils::clipboard::write(out);
    Notification::create(fmt::format("StartPos code copied ({})", count),
        NotificationIcon::Success)->show();
}

// ---------- import (editor) ----------

static int importCode(LevelEditorLayer* ed, std::string const& code) {
    std::stringstream ss(code);
    std::string item;
    std::getline(ss, item, '|');
    if (item.rfind("SPK1", 0) != 0) return -1;

    int n = 0;
    while (std::getline(ss, item, '|')) {
        float x, y, speed;
        int mode, flip, mini, dual;
        if (sscanf(item.c_str(), "%f,%f,%d,%d,%f,%d,%d",
                   &x, &y, &mode, &flip, &speed, &mini, &dual) != 7) continue;
        SPState st;
        st.mode = mode;
        st.flipped = flip != 0;
        st.speed = speed;
        st.mini = mini != 0;
        st.dual = dual != 0;
        if (placeStartPos(ed, CCPoint{x, y}, st)) n++;
    }
    return n;
}

static void importFromClipboard() {
    auto ed = LevelEditorLayer::get();
    if (!ed) return;
    int n = importCode(ed, geode::utils::clipboard::read());
    if (n < 0)
        Notification::create("No StartPos code in clipboard", NotificationIcon::Error)->show();
    else
        Notification::create(fmt::format("Placed {} StartPos", n), NotificationIcon::Success)->show();
}

// ---------- hooks ----------

class $modify(SPEditor, LevelEditorLayer) {
    void placeFromKey() {
        if (!m_player1) return;
        SPState st;
        st.mode = modeOf(m_player1);
        st.flipped = m_player1->m_isUpsideDown;
        st.speed = m_player1->m_playerSpeed;
        st.mini = m_player1->m_vehicleSize != 1.f;
        st.dual = m_gameState.m_isDualMode;
        placeStartPos(this, m_player1->getPosition(), st);
    }
};

class $modify(SPPause, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();
        auto menu = CCMenu::create();
        auto btn = CCMenuItemSpriteExtra::create(
            ButtonSprite::create("StartPos"), this, menu_selector(SPPause::onSPCode));
        menu->addChild(btn);
        auto win = CCDirector::get()->getWinSize();
        menu->setPosition({win.width - 70.f, 30.f});
        this->addChild(menu);
    }
    void onSPCode(CCObject*) {
        exportCode(PlayLayer::get());
    }
};

class $modify(SPEditorPause, EditorPauseLayer) {
    void customSetup() {
        EditorPauseLayer::customSetup();
        auto menu = CCMenu::create();
        auto btn = CCMenuItemSpriteExtra::create(
            ButtonSprite::create("Import SP"), this, menu_selector(SPEditorPause::onSPImport));
        menu->addChild(btn);
        auto win = CCDirector::get()->getWinSize();
        menu->setPosition({win.width - 70.f, win.height - 30.f});
        this->addChild(menu);
    }
    void onSPImport(CCObject*) {
        importFromClipboard();
    }
};

$execute {
    listenForKeybindSettingPresses("place-key",
        [](Keybind const&, bool down, bool repeat, double) {
            if (down && !repeat) {
                if (auto ed = LevelEditorLayer::get())
                    static_cast<SPEditor*>(ed)->placeFromKey();
                else if (auto pl = PlayLayer::get())
                    exportCode(pl);
            }
            return false;
        });
}
