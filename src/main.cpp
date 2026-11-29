#include <Geode/Geode.hpp>
#include <Geode/modify/CCKeyboardDispatcher.hpp>

using namespace geode::prelude;

class $modify(StartPosKeyDispatcher, CCKeyboardDispatcher) {
    bool dispatchKeyboardMSG(enumKeyCodes key, bool down, bool repeat, double timestamp) {
        if (down && !repeat && key == KEY_NumPad5) {
            if (auto editor = LevelEditorLayer::get()) {
                if (editor->m_player1) {
                    CCPoint pos = editor->m_player1->getPosition();
                    // 31 = StartPos object ID
                    editor->createObject(31, pos, false);
                    log::info("StartPos placed at {}, {}", pos.x, pos.y);
                }
            }
        }
        return CCKeyboardDispatcher::dispatchKeyboardMSG(key, down, repeat, timestamp);
    }
};