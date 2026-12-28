#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>

using namespace geode::prelude;

class $modify(MyEditorUI, EditorUI) {
    bool init(LevelEditorLayer* editorLayer) {
        if (!EditorUI::init(editorLayer)) {
            return false;
        }

        // Clean button using CCMenuItemExt (capital 'I', not lowercase 'l')
        auto btn = CCMenuItemExt::createSpriteExtra(
            CCSprite::createWithSpriteFrameName("GJ_plusBtn_001.png"),
            [this](auto) {
                FLAlertLayer::create(
                    "Auto Decorator",
                    "Mod loaded and button works!",
                    "OK"
                )->show();
            }
        );
        btn->setID("auto-decorate-btn"_spr);

        if (auto menu = this->getChildByID("editor-buttons-menu")) {
            menu->addChild(btn);
            menu->updateLayout();
        }

        return true;
    }
};
