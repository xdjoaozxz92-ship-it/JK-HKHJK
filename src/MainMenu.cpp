#include "Includes.hpp"

#include <Geode/modify/MenuLayer.hpp>
#include <Geode/ui/Button.hpp>

// osu!-style start menu
class ManiaMenu : public CCLayer {
    void addButton(char const* text, float y, std::function<void()> action) {
        auto size = CCDirector::get()->getWinSize();

        auto node = CCNode::create();
        node->setContentSize({ 170.f, 34.f });
        node->addChild(CCLayerColor::create({ 110, 60, 200, 255 }, 170.f, 34.f));

        auto label = CCLabelBMFont::create(text, "bigFont.fnt");
        label->setScale(0.55f);
        label->setPosition({ 85.f, 18.f });
        node->addChild(label);

        auto btn = Button::createWithNode(node, [action](Button*) { action(); });
        btn->setPosition({ size.width * 0.72f, y });
        this->addChild(btn, 2);
    }

    static void openLevels(SearchType type) {
        auto scene = LevelBrowserLayer::scene(GJSearchObject::create(type));
        CCDirector::get()->pushScene(CCTransitionFade::create(0.3f, scene));
    }

    bool init() override {
        if (!CCLayer::init()) return false;

        auto size = CCDirector::get()->getWinSize();
        float middle = size.height / 2.f;

        this->addChild(CCLayerColor::create({ 22, 14, 40, 255 }, size.width, size.height));

        // big pulsing circle, click to play
        auto circle = CCNode::create();
        circle->setContentSize({ 180.f, 180.f });

        auto draw = CCDrawNode::create();
        draw->drawDot({ 90.f, 90.f }, 90.f, { 1.f, 1.f, 1.f, 1.f });
        draw->drawDot({ 90.f, 90.f }, 82.f, { 1.f, 0.24f, 0.73f, 1.f });
        circle->addChild(draw);

        auto title = CCLabelBMFont::create("Geo!Mania", "bigFont.fnt");
        title->setScale(0.7f);
        title->setPosition({ 90.f, 92.f });
        circle->addChild(title);

        auto logo = Button::createWithNode(circle, [](Button*) { openLevels(SearchType::SavedLevels); });
        logo->setPosition({ size.width * 0.3f, middle });
        this->addChild(logo, 3);

        circle->runAction(CCRepeatForever::create(CCSequence::create(
            CCEaseSineInOut::create(CCScaleTo::create(0.4f, 1.05f)),
            CCEaseSineInOut::create(CCScaleTo::create(0.4f, 1.f)),
            nullptr
        )));

        this->addButton("Play", middle + 90.f, [] { openLevels(SearchType::SavedLevels); });
        this->addButton("Editor", middle + 45.f, [] { openLevels(SearchType::MyLevels); });
        this->addButton("Options", middle, [] { openSettingsPopup(Mod::get(), false); });
        this->addButton("Hub", middle - 45.f, [] {
            geode::utils::web::openLinkInBrowser("https://claude.ai/artifact/Ngpz9uJfAoRZvNJ5WGuwwe");
        });
        this->addButton("Back to GD", middle - 90.f, [] {
            CCDirector::get()->popSceneWithTransition(0.3f, PopTransition::kPopTransitionFade);
        });

        this->setKeypadEnabled(true);
        return true;
    }

    void keyBackClicked() override {
        CCDirector::get()->popSceneWithTransition(0.3f, PopTransition::kPopTransitionFade);
    }

public:
    static void open() {
        auto ret = new ManiaMenu();
        if (!ret->init()) {
            delete ret;
            return;
        }
        ret->autorelease();

        auto scene = CCScene::create();
        scene->addChild(ret);
        CCDirector::get()->pushScene(CCTransitionFade::create(0.3f, scene));
    }
};

class $modify(GeoManiaMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;

        // round button in the bottom row, next to the trophy and the gear
        auto spr = CCSprite::createWithSpriteFrameName("GJ_plainBtn_001.png");
        auto icon = CCSprite::create("icon.png"_spr);
        icon->setPosition(spr->getContentSize() / 2.f);
        spr->addChild(icon);

        auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(GeoManiaMenuLayer::onMania));
        btn->setID("mania-button"_spr);

        if (auto menu = this->getChildByID("bottom-menu")) {
            menu->addChild(btn);
            menu->updateLayout();
        } else {
            auto own = CCMenu::create();
            own->setPosition({ CCDirector::get()->getWinSize().width / 2.f, 90.f });
            own->addChild(btn);
            this->addChild(own, 100);
        }

        // open by itself the first time the game reaches the main menu
        static bool shown = false;
        if (!shown) {
            shown = true;
            queueInMainThread([] { ManiaMenu::open(); });
        }

        return true;
    }

    void onMania(CCObject*) {
        ManiaMenu::open();
    }
};
