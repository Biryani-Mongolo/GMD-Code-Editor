#pragma once
#include <Geode/Geode.hpp>
#include <algorithm>
#include <cctype>
#include <map>
#include <string>
#include <vector>

using namespace geode::prelude;

// Edits waiting to be loaded the next time a level is opened in the editor.
// Key = level ID + name, value = compressed level string.
inline std::map<std::string, std::string>& pendingEdits() {
    static std::map<std::string, std::string> edits;
    return edits;
}

inline std::string levelKey(GJGameLevel* level) {
    return fmt::format("{}_{}", level->m_levelID.value(), std::string(level->m_levelName));
}

class CodeEditorPopup : public Popup<std::string const&, std::string const&> {
protected:
    static constexpr size_t PER_PAGE = 4;
    inline static CodeEditorPopup* s_active = nullptr;

    std::vector<std::string> m_segments; // [0] = header, rest = objects
    std::string m_key;
    size_t m_page = 0;
    std::vector<TextInput*> m_inputs;
    std::vector<CCLabelBMFont*> m_rowLabels;
    std::vector<CCNode*> m_previews;
    CCLabelBMFont* m_pageLabel = nullptr;

    // "Add Object" guided entry: stage 1 = id, 2 = x, 3 = y, 4 = rotation (optional)
    int m_guidedRow = -1;
    int m_guidedStage = 0;

    ~CodeEditorPopup() override {
        if (s_active == this) s_active = nullptr;
    }

    // ---- helpers ----
    static std::vector<std::string> splitCode(std::string const& code) {
        std::vector<std::string> out;
        std::string cur;
        for (char c : code) {
            if (c == ';') {
                out.push_back(cur);
                cur.clear();
            } else if (c != '\n' && c != '\r') {
                cur.push_back(c);
            }
        }
        if (!cur.empty()) out.push_back(cur);
        if (out.empty()) out.push_back("");
        return out;
    }

    static std::vector<std::string> splitOn(std::string const& s, char d) {
        std::vector<std::string> out;
        std::string cur;
        for (char c : s) {
            if (c == d) { out.push_back(cur); cur.clear(); }
            else cur.push_back(c);
        }
        out.push_back(cur);
        return out;
    }

    static std::string trimStr(std::string s) {
        size_t a = s.find_first_not_of(" \t");
        if (a == std::string::npos) return "";
        size_t b = s.find_last_not_of(" \t");
        return s.substr(a, b - a + 1);
    }

    static std::string stripNewlines(std::string s) {
        s.erase(std::remove(s.begin(), s.end(), '\n'), s.end());
        s.erase(std::remove(s.begin(), s.end(), '\r'), s.end());
        return s;
    }

    static bool isNumber(std::string const& s) {
        return !s.empty() && std::all_of(s.begin(), s.end(), [](unsigned char c) { return std::isdigit(c); });
    }

    // ---- readable view: "1,1,2,45,3,15" <-> "id=1, x=45, y=15" ----
    static std::vector<std::pair<std::string, std::string>> const& keyTable() {
        static std::vector<std::pair<std::string, std::string>> t = {
            {"1", "id"}, {"2", "x"}, {"3", "y"}, {"4", "flipX"}, {"5", "flipY"},
            {"6", "rotation"}, {"7", "red"}, {"8", "green"}, {"9", "blue"},
            {"10", "duration"}, {"11", "touchTriggered"}, {"20", "editorLayer"},
            {"21", "mainColor"}, {"22", "detailColor"}, {"24", "zLayer"},
            {"25", "zOrder"}, {"28", "moveX"}, {"29", "moveY"}, {"32", "scale"},
            {"35", "opacity"}, {"51", "targetGroup"}, {"57", "groups"},
            {"61", "editorLayer2"}
        };
        return t;
    }

    static std::string prettify(std::string const& raw) {
        if (raw.empty()) return raw;
        auto toks = splitOn(raw, ',');
        if (toks.size() % 2 != 0 || !isNumber(toks[0])) return raw; // header or unknown format
        std::string out;
        for (size_t i = 0; i + 1 < toks.size(); i += 2) {
            std::string name = toks[i];
            for (auto const& [k, n] : keyTable()) {
                if (k == toks[i]) { name = n; break; }
            }
            if (!out.empty()) out += ", ";
            out += name + "=" + toks[i + 1];
        }
        return out;
    }

    static std::string uglify(std::string const& shown) {
        if (shown.empty()) return shown;
        auto toks = splitOn(shown, ',');
        std::string out;
        for (auto& t : toks) {
            t = trimStr(t);
            auto eq = t.find('=');
            if (eq == std::string::npos) return shown; // already raw (or unparseable): keep as typed
            std::string name = trimStr(t.substr(0, eq));
            std::string val = t.substr(eq + 1);
            std::string key = name;
            if (!isNumber(name)) {
                key.clear();
                for (auto const& [k, n] : keyTable()) {
                    if (n == name) { key = k; break; }
                }
                if (key.empty()) return shown;
            }
            if (!out.empty()) out += ",";
            out += key + "," + val;
        }
        return out;
    }

    // ---- colour preview: id = red, x = blue, y = green ----
    void updatePreview(size_t row, std::string const& shown) {
        auto node = m_previews[row];
        node->removeAllChildren();
        node->setScale(1.f);

        std::string s = shown;
        if (s.empty()) return;
        if (s.find('=') == std::string::npos) s = prettify(s);

        auto toks = splitOn(s, ',');
        float x = 0.f;
        for (size_t t = 0; t < toks.size(); t++) {
            std::string tok = trimStr(toks[t]);
            if (tok.empty()) continue;

            auto eq = tok.find('=');
            std::string name = eq == std::string::npos ? tok : trimStr(tok.substr(0, eq));

            ccColor3B col = {200, 200, 200};
            if (name == "id" || name == "1") col = {255, 70, 70};
            else if (name == "x" || name == "2") col = {80, 140, 255};
            else if (name == "y" || name == "3") col = {70, 230, 90};

            std::string text = tok + (t + 1 < toks.size() ? "," : "");
            auto lbl = CCLabelBMFont::create(text.c_str(), "chatFont.fnt");
            lbl->setAnchorPoint(ccp(0.f, 0.5f));
            lbl->setPosition(ccp(x, 0.f));
            lbl->setColor(col);
            node->addChild(lbl);
            x += lbl->getContentSize().width + 6.f;
        }
        if (x > 0.f) node->setScale(std::min(0.8f, 380.f / x));
    }

    std::string joinCode() const {
        std::string out;
        for (auto const& s : m_segments) {
            out += s;
            out += ';';
        }
        return out;
    }

    size_t pageCount() const {
        return std::max<size_t>(1, (m_segments.size() + PER_PAGE - 1) / PER_PAGE);
    }

    void commitPage() {
        for (size_t i = 0; i < PER_PAGE; i++) {
            size_t idx = m_page * PER_PAGE + i;
            if (idx < m_segments.size()) {
                m_segments[idx] = uglify(stripNewlines(m_inputs[i]->getString()));
            }
        }
    }

    void loadPage() {
        for (size_t i = 0; i < PER_PAGE; i++) {
            size_t idx = m_page * PER_PAGE + i;
            bool valid = idx < m_segments.size();
            m_inputs[i]->setVisible(valid);
            m_inputs[i]->setEnabled(valid);
            m_rowLabels[i]->setVisible(valid);
            m_previews[i]->setVisible(valid);
            if (valid) {
                auto shown = prettify(m_segments[idx]);
                m_inputs[i]->setString(shown);
                updatePreview(i, shown);
                m_rowLabels[i]->setString(idx == 0 ? "hdr" : fmt::format("#{}", idx).c_str());
            }
        }
        m_pageLabel->setString(fmt::format("Page {}/{}", m_page + 1, pageCount()).c_str());
    }

    // ---- button callbacks ----
    void onPrev(CCObject*) {
        if (m_page == 0) return;
        commitPage();
        m_guidedRow = -1;
        m_page--;
        loadPage();
    }

    void onNext(CCObject*) {
        if (m_page + 1 >= pageCount()) return;
        commitPage();
        m_guidedRow = -1;
        m_page++;
        loadPage();
    }

    void onCopy(CCObject*) {
        commitPage();
        geode::utils::clipboard::write(joinCode());
        Notification::create("Level code copied", NotificationIcon::Success)->show();
    }

    void onPaste(CCObject*) {
        auto text = geode::utils::clipboard::read();
        if (text.empty()) {
            Notification::create("Clipboard is empty", NotificationIcon::Error)->show();
            return;
        }
        m_segments = splitCode(text);
        m_page = 0;
        m_guidedRow = -1;
        loadPage();
        Notification::create("Pasted code", NotificationIcon::Success)->show();
    }

    void onAddObject(CCObject*) {
        commitPage();
        m_segments.push_back("");
        m_page = pageCount() - 1;
        loadPage();

        size_t row = (m_segments.size() - 1) - m_page * PER_PAGE;
        m_guidedRow = static_cast<int>(row);
        m_guidedStage = 1;

        auto input = m_inputs[row];
        input->setString("id=");
        updatePreview(row, "id=");
        input->focus();
    }

    // Called when Enter is pressed anywhere while this popup is open.
    void onEnterPressed() {
        if (m_guidedRow < 0) return;
        auto input = m_inputs[m_guidedRow];
        std::string cur = stripNewlines(input->getString());

        auto eq = cur.rfind('=');
        bool hasValue = eq != std::string::npos && !trimStr(cur.substr(eq + 1)).empty();

        if (m_guidedStage == 4) {
            // rotation is optional: Enter with nothing typed skips it
            if (!hasValue) {
                auto pos = cur.rfind(", rotation=");
                if (pos != std::string::npos) cur = cur.substr(0, pos);
            }
            input->setString(cur);
            updatePreview(m_guidedRow, cur);
            m_guidedRow = -1;
            m_guidedStage = 0;
            return;
        }

        if (!hasValue) {
            // nothing typed yet for this part: stay on it
            input->setString(cur);
            input->focus();
            return;
        }

        if (m_guidedStage == 1) {
            cur += ", x=";
            m_guidedStage = 2;
        } else if (m_guidedStage == 2) {
            cur += ", y=";
            m_guidedStage = 3;
        } else {
            cur += ", rotation=";
            m_guidedStage = 4;
        }
        input->setString(cur);
        updatePreview(m_guidedRow, cur);
        input->focus();
    }

    void onApply(CCObject*) {
        commitPage();

        // drop unfinished objects (empty, or key/value pairs that don't match up)
        size_t removed = 0;
        for (size_t i = m_segments.size(); i-- > 1;) {
            auto const& s = m_segments[i];
            if (s.empty() || splitOn(s, ',').size() % 2 != 0) {
                m_segments.erase(m_segments.begin() + i);
                removed++;
            }
        }

        auto compressed = ZipUtils::compressString(joinCode(), false, 0);
        pendingEdits()[m_key] = std::string(compressed);

        std::string msg = "Your changes will be loaded the next time you open this level in the editor.";
        if (removed > 0) {
            msg += fmt::format("\n{} unfinished object(s) were skipped.", removed);
        }
        FLAlertLayer::create("Saved", msg, "OK")->show();
        this->onClose(nullptr);
    }

    bool setup(std::string const& code, std::string const& key) override {
        s_active = this;
        this->setTitle("Level Code");
        m_key = key;
        m_segments = splitCode(code);

        for (size_t i = 0; i < PER_PAGE; i++) {
            float y = 262.f - i * 52.f;

            auto label = CCLabelBMFont::create("", "goldFont.fnt");
            label->setScale(0.45f);
            m_mainLayer->addChildAtPosition(label, Anchor::BottomLeft, ccp(26.f, y));
            m_rowLabels.push_back(label);

            auto input = TextInput::create(380.f, "object", "chatFont.fnt");
            input->setCommonFilter(CommonFilter::Any);
            input->setMaxCharCount(6000);
            input->setCallback([this, i](std::string const& text) {
                this->updatePreview(i, text);
            });
            m_mainLayer->addChildAtPosition(input, Anchor::BottomLeft, ccp(255.f, y));
            m_inputs.push_back(input);

            auto preview = CCNode::create();
            m_mainLayer->addChildAtPosition(preview, Anchor::BottomLeft, ccp(65.f, y - 22.f));
            m_previews.push_back(preview);
        }

        auto menu = CCMenu::create();
        m_mainLayer->addChildAtPosition(menu, Anchor::BottomLeft, ccp(0.f, 0.f));

        auto prevSpr = CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
        prevSpr->setScale(0.6f);
        auto prevBtn = CCMenuItemSpriteExtra::create(prevSpr, this, menu_selector(CodeEditorPopup::onPrev));
        prevBtn->setPosition(ccp(150.f, 54.f));
        menu->addChild(prevBtn);

        auto nextSpr = CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
        nextSpr->setScale(0.6f);
        nextSpr->setFlipX(true);
        auto nextBtn = CCMenuItemSpriteExtra::create(nextSpr, this, menu_selector(CodeEditorPopup::onNext));
        nextBtn->setPosition(ccp(310.f, 54.f));
        menu->addChild(nextBtn);

        m_pageLabel = CCLabelBMFont::create("", "bigFont.fnt");
        m_pageLabel->setScale(0.5f);
        m_mainLayer->addChildAtPosition(m_pageLabel, Anchor::BottomLeft, ccp(230.f, 54.f));

        auto copyBtn = CCMenuItemSpriteExtra::create(
            ButtonSprite::create("Copy", "bigFont.fnt", "GJ_button_04.png", 0.6f),
            this, menu_selector(CodeEditorPopup::onCopy));
        copyBtn->setPosition(ccp(60.f, 24.f));
        menu->addChild(copyBtn);

        auto pasteBtn = CCMenuItemSpriteExtra::create(
            ButtonSprite::create("Paste", "bigFont.fnt", "GJ_button_04.png", 0.6f),
            this, menu_selector(CodeEditorPopup::onPaste));
        pasteBtn->setPosition(ccp(140.f, 24.f));
        menu->addChild(pasteBtn);

        auto applyBtn = CCMenuItemSpriteExtra::create(
            ButtonSprite::create("Apply", "goldFont.fnt", "GJ_button_01.png", 0.7f),
            this, menu_selector(CodeEditorPopup::onApply));
        applyBtn->setPosition(ccp(235.f, 24.f));
        menu->addChild(applyBtn);

        auto addBtn = CCMenuItemSpriteExtra::create(
            ButtonSprite::create("Add Object", "bigFont.fnt", "GJ_button_02.png", 0.55f),
            this, menu_selector(CodeEditorPopup::onAddObject));
        addBtn->setPosition(ccp(385.f, 24.f));
        menu->addChild(addBtn);

        this->loadPage();
        return true;
    }

public:
    static void notifyEnter() {
        if (s_active) s_active->onEnterPressed();
    }

    static CodeEditorPopup* create(std::string const& code, std::string const& key) {
        auto ret = new CodeEditorPopup();
        if (ret->initAnchored(460.f, 320.f, code, key)) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }
};
