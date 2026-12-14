#include <Geode/Geode.hpp>
#include <Geode/modify/CCKeyboardDispatcher.hpp>
#include <Geode/modify/EditorPauseLayer.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>
#include "CodeEditorPopup.hpp"

using namespace geode::prelude;

static void openCodePopup() {
    auto editor = LevelEditorLayer::get();
    if (!editor || !editor->m_level) return;
    if (CCScene::get()->getChildByType<CodeEditorPopup>(0)) return;

    // getLevelString() returns the already-decompressed object string.
    std::string code = std::string(editor->getLevelString());
    CodeEditorPopup::create(code, levelKey(editor->m_level))->show();
}

// Hotkey: F10 (F8 is already used by the game's editor).
// If this fails to compile with a signature error, remove the "double timestamp"
// parameter (older bindings) or add it (newer bindings).
class $modify(CodeKeyDispatcher, CCKeyboardDispatcher) {
    bool dispatchKeyboardMSG(enumKeyCodes key, bool down, bool repeat, double timestamp) {
        if (down && !repeat && key == enumKeyCodes::KEY_F10 && LevelEditorLayer::get()) {
            openCodePopup();
            return true;
        }
        bool result = CCKeyboardDispatcher::dispatchKeyboardMSG(key, down, repeat, timestamp);
        // lets the popup's "Add Object" flow jump from id -> x -> y
        if (down && !repeat && key == enumKeyCodes::KEY_Enter) {
            CodeEditorPopup::notifyEnter();
        }
        return result;
    }
};

// A "Code" button in the editor pause menu (works on every platform).
class $modify(CodePauseLayer, EditorPauseLayer) {
    void customSetup() {
        EditorPauseLayer::customSetup();

        auto menu = CCMenu::create();
        auto btn = CCMenuItemSpriteExtra::create(
            ButtonSprite::create("Code", "bigFont.fnt", "GJ_button_04.png", 0.6f),
            this, menu_selector(CodePauseLayer::onCodeEditor));
        menu->addChild(btn);
        auto win = CCDirector::sharedDirector()->getWinSize();
        menu->setPosition(ccp(win.width - 50.f, 30.f));
        this->addChild(menu);
    }

    void onCodeEditor(CCObject*) {
        openCodePopup();
    }
};

// The popup compresses your edited code when you press Apply. When the editor loads
// the level again, the compressed string is swapped in and saved with the level.
class $modify(CodeEditorLayer, LevelEditorLayer) {
    bool init(GJGameLevel* level, bool noUI) {
        if (level) {
            auto& edits = pendingEdits();
            auto it = edits.find(levelKey(level));
            if (it != edits.end()) {
                level->m_levelString = it->second;
                edits.erase(it);
            }
        }
        return LevelEditorLayer::init(level, noUI);
    }
};
