#include "Includes.hpp"

#include <Geode/modify/EditorUI.hpp>
#include <Geode/ui/Button.hpp>

// In-game chart editor. Saves the same format as the web editor.
class ChartEditorPopup : public Popup {
    GJGameLevel* m_level = nullptr;
    std::vector<std::array<int, 3>> m_notes; // step, lane, length
    double m_bpm = 120.0;
    double m_offset = 0.0;
    int m_first = 0;
    int m_length = 0;
    std::array<std::array<CCLayerColor*, 4>, 8> m_cells{};
    std::array<std::array<CCSprite*, 4>, 8> m_arrows{};
    std::array<CCLabelBMFont*, 8> m_times{};
    CCLabelBMFont* m_info = nullptr;

    std::vector<std::vector<std::array<int, 3>>> m_history;
    inline static std::vector<std::array<int, 3>> s_clipboard;

    void remember() { m_history.push_back(m_notes); }

    void undo() {
        if (m_history.empty()) return;
        m_notes = m_history.back();
        m_history.pop_back();
        this->refresh();
    }

    // copies the 8 rows on screen, relative to the bottom one
    void copy() {
        s_clipboard.clear();
        for (auto const& n : m_notes) {
            if (n[0] >= m_first && n[0] < m_first + 8) {
                s_clipboard.push_back({ n[0] - m_first, n[1], std::min(n[2], m_first + 7 - n[0]) });
            }
        }
    }

    void paste() {
        if (s_clipboard.empty()) return;
        this->remember();
        std::erase_if(m_notes, [&](auto const& n) {
            return n[0] <= m_first + 7 && m_first <= n[0] + n[2];
        });
        for (auto const& n : s_clipboard) {
            m_notes.push_back({ m_first + n[0], n[1], n[2] });
        }
        std::sort(m_notes.begin(), m_notes.end());
        this->refresh();
    }

    void mirror() {
        this->remember();
        for (auto& n : m_notes) n[1] = 3 - n[1];
        this->refresh();
    }

    std::filesystem::path chartPath() {
        return configFolder("charts") / fmt::format("chart-{}.gh", getIDString(m_level));
    }

    double stepTime() { return 30.0 / m_bpm; }

    void addButton(char const* text, CCPoint pos, std::function<void()> action) {
        auto spr = ButtonSprite::create(text);
        spr->setScale(0.5f);
        auto btn = Button::createWithNode(spr, [action](Button*) { action(); });
        btn->setPosition(pos);
        m_mainLayer->addChild(btn);
    }

    void load() {
        std::ifstream file(this->chartPath(), std::ios::binary);
        if (!file) {
            // charts saved before the .gh extension
            auto old = utf8ToPath(Mod::get()->getSaveDir().string()) / this->chartPath().filename();
            std::error_code ec;
            if (!std::filesystem::exists(old, ec)) old.replace_extension(".gdr.json");
            file = std::ifstream(old, std::ios::binary);
        }
        if (!file) return;
        std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        auto parsed = matjson::parse(text);
        if (!parsed.isOk()) return;
        auto json = parsed.unwrap();
        m_bpm = std::clamp(json["bpm"].asDouble().unwrapOr(120.0), 40.0, 300.0);
        m_offset = json["offset"].asDouble().unwrapOr(0.0);
        for (auto const& n : json["steps"]) {
            m_notes.push_back({
                static_cast<int>(n[0].asInt().unwrapOr(0)),
                static_cast<int>(n[1].asInt().unwrapOr(0)) % 4,
                static_cast<int>(n[2].asInt().unwrapOr(0))
            });
        }
    }

    void save() {
        std::string steps, notes;
        for (auto const& [s, l, d] : m_notes) {
            auto sep = steps.empty() ? "" : ",";
            auto frame = static_cast<int>(std::max(0.0, (m_offset + s * this->stepTime()) * 240.0));
            steps += fmt::format("{}[{},{},{}]", sep, s, l, d);
            notes += fmt::format("{}[{},{},{}]", sep, l, frame, static_cast<int>(d * this->stepTime() * 240.0));
        }
        std::ofstream file(this->chartPath(), std::ios::binary);
        file << fmt::format(
            "{{\"geohero\":1,\"bpm\":{},\"offset\":{},\"steps\":[{}],\"notes\":[{}]}}",
            m_bpm, m_offset, steps, notes
        );
        file.close();

        if (!file) {
            FLAlertLayer::create("Geo!Mania", "Could not save the chart.", "OK")->show();
            return;
        }

        Mod::get()->setSavedValue(getIDString(m_level), pathToUtf8(this->chartPath()));
        FLAlertLayer::create("Geo!Mania", "Chart saved! Play the level and press the mod button.", "OK")->show();
    }

    void toggle(int step, int lane) {
        this->remember();

        auto hit = std::find_if(m_notes.begin(), m_notes.end(), [&](auto const& n) {
            return n[1] == lane && step >= n[0] && step <= n[0] + n[2];
        });

        if (hit != m_notes.end()) {
            m_notes.erase(hit);
        } else {
            // only one note at a time, the mod does not judge chords
            std::erase_if(m_notes, [&](auto const& n) {
                return n[0] <= step + m_length && step <= n[0] + n[2];
            });
            m_notes.push_back({ step, lane, m_length });
            std::sort(m_notes.begin(), m_notes.end());
        }

        this->refresh();
    }

    void refresh() {
        std::array<ccColor3B, 4> colors{ ccColor3B{ 55, 180, 230 }, ccColor3B{ 221, 210, 52 }, ccColor3B{ 241, 60, 62 }, ccColor3B{ 102, 224, 54 } };

        for (int row = 0; row < 8; row++) {
            int step = m_first + row;
            m_times[row]->setString(fmt::format("{:.1f}s", m_offset + step * this->stepTime()).c_str());

            for (int lane = 0; lane < 4; lane++) {
                bool covered = false;
                bool head = false;
                for (auto const& n : m_notes) {
                    if (n[1] == lane && step >= n[0] && step <= n[0] + n[2]) {
                        covered = true;
                        head = step == n[0];
                    }
                }
                m_cells[row][lane]->setColor(colors[lane]);
                m_cells[row][lane]->setOpacity(covered ? 190 : 45);
                m_arrows[row][lane]->setVisible(head);
            }
        }

        m_info->setString(fmt::format("BPM {}  |  long: {}  |  notes: {}", static_cast<int>(m_bpm), m_length, m_notes.size()).c_str());
    }

    bool setup(GJGameLevel* level) {
        if (!Popup::init(300.f, 290.f)) return false;

        m_level = level;
        this->setTitle("Chart Editor");
        this->load();

        for (int row = 0; row < 8; row++) {
            float y = 66.f + row * 21.f;

            m_times[row] = CCLabelBMFont::create("", "bigFont.fnt");
            m_times[row]->setScale(0.3f);
            m_times[row]->setPosition({ 36.f, y });
            m_mainLayer->addChild(m_times[row]);

            for (int lane = 0; lane < 4; lane++) {
                auto node = CCNode::create();
                node->setContentSize({ 52.f, 19.f });

                m_cells[row][lane] = CCLayerColor::create({ 255, 255, 255, 45 }, 52.f, 19.f);
                node->addChild(m_cells[row][lane]);

                auto arrow = CCSprite::create("arrow.png"_spr);
                arrow->setScale(17.f / arrow->getContentWidth());
                arrow->setRotation(std::array{ -90.f, 0.f, 90.f, 180.f }[lane]);
                arrow->setPosition({ 26.f, 9.5f });
                node->addChild(arrow);
                m_arrows[row][lane] = arrow;

                auto btn = Button::createWithNode(node, [this, row, lane](Button*) {
                    this->toggle(m_first + row, lane);
                });
                btn->setPosition({ 90.f + lane * 55.f, y });
                m_mainLayer->addChild(btn);
            }
        }

        m_info = CCLabelBMFont::create("", "bigFont.fnt");
        m_info->setScale(0.32f);
        m_info->setPosition({ 150.f, 45.f });
        m_mainLayer->addChild(m_info);

        this->addButton("Down", { 30.f, 20.f }, [this] { m_first = std::max(0, m_first - 4); this->refresh(); });
        this->addButton("Up", { 72.f, 20.f }, [this] { m_first += 4; this->refresh(); });
        this->addButton("Long", { 116.f, 20.f }, [this] { m_length = m_length >= 4 ? 0 : m_length + 1; this->refresh(); });
        this->addButton("BPM-", { 164.f, 20.f }, [this] { m_bpm = std::max(40.0, m_bpm - 5.0); this->refresh(); });
        this->addButton("BPM+", { 213.f, 20.f }, [this] { m_bpm = std::min(300.0, m_bpm + 5.0); this->refresh(); });
        this->addButton("Save", { 265.f, 20.f }, [this] { this->save(); });

        this->addButton("Undo", { 50.f, 243.f }, [this] { this->undo(); });
        this->addButton("Copy", { 115.f, 243.f }, [this] { this->copy(); });
        this->addButton("Paste", { 182.f, 243.f }, [this] { this->paste(); });
        this->addButton("Mirror", { 250.f, 243.f }, [this] { this->mirror(); });

        this->refresh();
        return true;
    }

public:
    static ChartEditorPopup* create(GJGameLevel* level) {
        auto ret = new ChartEditorPopup();
        if (ret->setup(level)) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }
};

class $modify(GeoManiaEditorUI, EditorUI) {
    bool init(LevelEditorLayer* layer) {
        if (!EditorUI::init(layer)) return false;

        auto spr = CCSprite::createWithSpriteFrameName("GJ_plainBtn_001.png");
        auto icon = CCSprite::create("icon.png"_spr);
        icon->setPosition(spr->getContentSize() / 2.f);
        spr->addChild(icon);
        spr->setScale(0.65f);

        auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(GeoManiaEditorUI::onChartEditor));

        auto menu = CCMenu::create();
        menu->setID("geomania-editor-menu"_spr);
        menu->setPosition({ 75.f, CCDirector::get()->getWinSize().height / 2.f });
        menu->addChild(btn);
        this->addChild(menu, 100);

        return true;
    }

    void onChartEditor(CCObject*) {
        if (auto popup = ChartEditorPopup::create(m_editorLayer->m_level)) {
            popup->show();
        }
    }
};

$on_mod(Loaded) {
    configFolder("charts");
    configFolder("skins");
}
