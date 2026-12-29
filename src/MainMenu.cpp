#include "Includes.hpp"

#include <Geode/modify/MenuLayer.hpp>

#include <Geode/ui/Button.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/web.hpp>

// in-game hub: lists and downloads the files of a public GitHub repository
class HubPopup : public Popup {
    std::vector<std::pair<std::string, std::string>> m_files; // name, url
    std::string m_folder = "charts";
    int m_page = 0;
    CCNode* m_list = nullptr;
    CCLabelBMFont* m_status = nullptr;
    async::TaskHolder<web::WebResponse> m_listTask;
    async::TaskHolder<web::WebResponse> m_fileTask;

    Button* makeButton(std::string const& text, std::function<void()> action) {
        auto spr = ButtonSprite::create(text.c_str());
        spr->setScale(0.5f);
        return Button::createWithNode(spr, [action](Button*) { action(); });
    }

    void addButton(CCNode* parent, std::string const& text, CCPoint pos, std::function<void()> action) {
        auto btn = this->makeButton(text, action);
        btn->setPosition(pos);
        parent->addChild(btn);
    }

    void render() {
        m_list->removeAllChildren();
        for (int i = 0; i < 5; i++) {
            size_t index = m_page * 5 + i;
            if (index >= m_files.size()) break;
            auto file = m_files[index];
            float y = 165.f - i * 27.f;

            auto label = CCLabelBMFont::create(file.first.c_str(), "bigFont.fnt");
            label->setAnchorPoint({ 0.f, 0.5f });
            label->limitLabelWidth(190.f, 0.45f, 0.1f);
            label->setPosition({ 20.f, y });
            m_list->addChild(label);

            this->addButton(m_list, "Get", { 260.f, y }, [this, file] { this->download(file.first, file.second); });
        }
    }

    void open(std::string folder) {
        m_folder = folder;
        m_page = 0;
        m_files.clear();
        this->render();
        m_status->setString("Loading...");

        auto request = web::WebRequest().userAgent("geo-mania");
        m_listTask.spawn(
            request.get("https://api.github.com/repos/xdjoaozxz92-ship-it/geo-mania/contents/" + folder),
            [this](web::WebResponse response) {
                auto json = response.json();
                if (!response.ok() || !json.isOk()) {
                    m_status->setString("Nothing here yet");
                    return;
                }
                auto items = json.unwrap();
                for (auto const& item : items) {
                    auto name = item["name"].asString().unwrapOr("");
                    auto url = item["download_url"].asString().unwrapOr("");
                    auto ext = utf8ToPath(name).extension();
                    bool wanted = m_folder == "skins" ? ext == ".png" : ext == ".gh" || ext == ".json";
                    if (wanted && !url.empty()) m_files.push_back({ name, url });
                }
                m_status->setString(m_files.empty() ? "Nothing here yet" : m_folder.c_str());
                this->render();
            }
        );
    }

    void download(std::string name, std::string url) {
        bool skin = m_folder == "skins";
        auto target = configFolder(m_folder.c_str()) / (skin ? std::filesystem::path("arrow.png") : utf8ToPath(name).filename());
        m_status->setString("Downloading...");

        auto request = web::WebRequest().userAgent("geo-mania");
        m_fileTask.spawn(request.get(url), [this, target, skin](web::WebResponse response) {
            if (!response.ok()) {
                m_status->setString("Download failed");
                return;
            }
            auto const& data = response.data();
            std::ofstream file(target, std::ios::binary);
            file.write(reinterpret_cast<char const*>(data.data()), data.size());
            file.close();
            m_status->setString(!file ? "Could not save" : skin ? "Saved! Restart the game" : "Saved! Pick it in Macro file");
        });
    }

    bool setup() {
        if (!Popup::init(300.f, 250.f)) return false;
        this->setTitle("Geo!Mania Hub");

        this->addButton(m_mainLayer, "Charts", { 95.f, 195.f }, [this] { this->open("charts"); });
        this->addButton(m_mainLayer, "Skins", { 205.f, 195.f }, [this] { this->open("skins"); });

        m_list = CCNode::create();
        m_mainLayer->addChild(m_list);

        m_status = CCLabelBMFont::create("", "bigFont.fnt");
        m_status->setScale(0.3f);
        m_status->setPosition({ 150.f, 36.f });
        m_mainLayer->addChild(m_status);

        this->addButton(m_mainLayer, "<", { 30.f, 24.f }, [this] {
            if (m_page > 0) { m_page--; this->render(); }
        });
        this->addButton(m_mainLayer, ">", { 270.f, 24.f }, [this] {
            if (static_cast<size_t>((m_page + 1) * 5) < m_files.size()) { m_page++; this->render(); }
        });

        this->open("charts");
        return true;
    }

public:
    static HubPopup* create() {
        auto ret = new HubPopup();
        if (ret->setup()) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }
};

// Hub button in the bottom row of the main menu
class $modify(GeoManiaMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;

        auto spr = CCSprite::createWithSpriteFrameName("GJ_plainBtn_001.png");
        auto icon = CCSprite::create("icon.png"_spr);
        icon->setPosition(spr->getContentSize() / 2.f);
        spr->addChild(icon);

        auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(GeoManiaMenuLayer::onHub));
        btn->setID("hub-button"_spr);

        if (auto menu = this->getChildByID("bottom-menu")) {
            menu->addChild(btn);
            menu->updateLayout();
        } else {
            auto own = CCMenu::create();
            own->setPosition({ CCDirector::get()->getWinSize().width / 2.f, 90.f });
            own->addChild(btn);
            this->addChild(own, 100);
        }

        return true;
    }

    void onHub(CCObject*) {
        if (auto popup = HubPopup::create()) popup->show();
    }
};
