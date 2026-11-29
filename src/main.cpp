#include <Geode/Geode.hpp>
#include <Geode/loader/SettingV3.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>

using namespace geode::prelude;

struct SPState {
    int mode = 0;          // 0 cube,1 ship,2 ball,3 ufo,4 wave,5 robot,6 spider,7 swing
    bool flipped = false;
    float speed = 0.9f;
    bool mini = false;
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
    s->m_startDual = ed->m_gameState.m_isDualMode;

    if (lvl) {
        s->m_platformerMode = lvl->m_platformerMode;
        s->m_twoPlayerMode = lvl->m_twoPlayerMode;
        s->m_mirrorMode = lvl->m_mirrorMode;
        s->m_rotateGameplay = lvl->m_rotateGameplay;
        s->m_reverseGameplay = lvl->m_reverseGameplay;
        s->m_freeMode = lvl->m_freeMode;
        s->m_resetCamera = lvl->m_resetCamera;
    }

    int layer = (int)Mod::get()->getSettingValue<int64_t>("startpos-layer");
    sp->m_editorLayer = layer < 0 ? ed->m_currentLayer : layer;
    return sp;
}

class $modify(SPEditor, LevelEditorLayer) {
    struct Fields {
        std::vector<std::pair<Ref<CheckpointObject>, Ref<StartPosObject>>> tracked;
    };

    void placeFromKey() {
        if (!m_player1) return;

        if (Mod::get()->getSettingValue<bool>("startpos-at-checkpoints")) {
            if (!m_checkpointArray) return;
            for (auto cp : CCArrayExt<CheckpointObject*>(m_checkpointArray)) {
                bool known = false;
                for (auto& t : m_fields->tracked)
                    if (t.first.data() == cp) { known = true; break; }
                if (known || !cp->m_player1Checkpoint) continue;

                auto pc = cp->m_player1Checkpoint;
                SPState st;
                st.mode = modeOf(pc);
                st.flipped = pc->m_isUpsideDown;
                st.speed = m_player1->m_playerSpeed;
                st.mini = m_player1->m_vehicleSize != 1.f;
                if (auto sp = placeStartPos(this, pc->m_position, st))
                    m_fields->tracked.push_back({cp, sp});
            }
        } else {
            SPState st;
            st.mode = modeOf(m_player1);
            st.flipped = m_player1->m_isUpsideDown;
            st.speed = m_player1->m_playerSpeed;
            st.mini = m_player1->m_vehicleSize != 1.f;
            placeStartPos(this, m_player1->getPosition(), st);
        }
    }

    void update(float dt) {
        LevelEditorLayer::update(dt);
        auto& tr = m_fields->tracked;
        for (size_t i = 0; i < tr.size();) {
            if (!m_checkpointArray || !m_checkpointArray->containsObject(tr[i].first)) {
                this->removeObject(tr[i].second, false);
                tr.erase(tr.begin() + i);
            } else {
                ++i;
            }
        }
    }
};

$execute {
    listenForKeybindSettingPresses("place-key",
        [](Keybind const&, bool down, bool repeat, double) {
            if (down && !repeat) {
                if (auto ed = LevelEditorLayer::get())
                    static_cast<SPEditor*>(ed)->placeFromKey();
            }
            return false;
        });
}
