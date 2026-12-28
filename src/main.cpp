#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>

using namespace geode::prelude;

class $modify(MyEditorUI, EditorUI) {
    bool init(LevelEditorLayer* editorLayer) {
        if (!EditorUI::init(editorLayer)) {
            return false;
        }

        auto spr = CCSprite::createWithSpriteFrameName("GJ_plusBtn_001.png");
        if (!spr) {
            return true;
        }

        auto btn = CCMenuItemSpriteExtra::create(
            spr,
            this,
            menu_selector(MyEditorUI::onAutoDecorate)
        );
        btn->setID("auto-decorate-btn"_spr);

        if (auto menu = this->getChildByID("editor-buttons-menu")) {
            menu->addChild(btn);
            menu->updateLayout();
        } else {
            auto winSize = CCDirector::sharedDirector()->getWinSize();
            auto fallbackMenu = CCMenu::create();
            fallbackMenu->setID("auto-decorate-menu"_spr);
            fallbackMenu->setPosition(winSize.width - 35.f, winSize.height / 2.f);
            fallbackMenu->addChild(btn);
            this->addChild(fallbackMenu);
        }

        return true;
    }

    void onAutoDecorate(CCObject*) {
        FLAlertLayer::create(
            "Auto Decorator",
            "Mod loaded and button works!",
            "OK"
        )->show();
    }
};
