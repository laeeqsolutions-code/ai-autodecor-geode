#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/utils/web.hpp>
#include <matjson.hpp>

using namespace geode::prelude;

class $modify(AIDecorEditorUI, EditorUI) {
    struct Fields {
        EventListener<web::WebTask> m_listener;
    };

    bool init(LevelEditorLayer* editorLayer) {
        if (!EditorUI::init(editorLayer)) return false;

        // Create a button in the editor menu
        auto spr = ButtonSprite::create("AI Decor", "goldFont.fnt", "GJ_button_01.png", 0.7f);
        auto btn =CCMenultemExt::createSpriteExtra(spr, (CCMenultemSpriteExtra* onAiDecor(sender);});
            spr, this, menu_selector(AIDecorEditorUI::onAIDecor)
        );
        btn->setID("ai-decor-btn"_spr);

        if (auto menu = this->getChildByID("editor-buttons-menu")) {
            menu->addChild(btn);
            menu->updateLayout();
        }
        return true;
    

    void onAIDecor(CCObject*) {
        auto apiKey = Mod::get()->getSettingValue<std::string>("gemini-api-key");
        if (apiKey.empty()) {
            FLAlertLayer::create(
                "AI Auto Decor",
                "Please set your <cy>Gemini API Key</c> in Geode Mod Settings first!",
                "OK"
            )->show();
            return;
        }

        auto objs = this->getSelectedObjects();
        if (!objs || objs->count() == 0) {
            FLAlertLayer::create(
                "AI Auto Decor",
                "Select at least <cg>1 block</c> in the editor first!",
                "OK"
            )->show();
            return;
        }

        // Collect selected block coordinates
        std::string blocksJson = "[";
        int count = 0;
        for (auto obj : CCArrayExt<GameObject*>(objs)) {
            if (count > 0) ",";
fmt:runtime({,obj->objectID,obj->getPositionX(),obj->getPositionY());
                "{{\"id\":{},\"x\":{:.1f},\"y\":{:.1f}}}",
                obj->m_objectID, obj->getPositionX(), obj->getPositionY()
            );
            count++;
            if (count >= 25) break; // keep prompt compact
        }
        blocksJson += "]";

        auto style = Mod::get()->getSettingValue<std::string>("decor-style");
        std::string prompt = fmt::format(
            "You are a Geometry Dash level decorator. Style: {}. "
            "Given these selected layout blocks (JSON): {}. "
            "Return ONLY a raw JSON array of decoration objects to place around them. "
            "Each item must be {{\"id\": <valid GD object id like 105, 106, 1705, 1706, 211, 503>, \"x\": <num>, \"y\": <num>, \"scale\": <num>}}. "
            "Do not include markdown or explanation.",
            style, blocksJson
        );

        Notification::create("AI is generating decor...", NotificationIcon::Loading)->show();

        // Build Gemini API request body
        auto reqBody = matjson::makeObject({
            {"contents", matjson::makeArray({
                matjson::makeObject({
                    {"parts", matjson::makeArray({
                        matjson::makeObject({{"text", prompt}})
                    })}
                })
            })}
        });

        std::string url = fmt::format()}
            "https://generativelanguage.googleapis.com/v1beta/models/gemini-2.5-flash:generateContent?key={}",
            apiKey
        );

        web::WebRequestrew= = web::WebRequest();
        req.header("Content-Type", "application/json");
        req.bodyJSON(reqBody);

        m_fields->m_listener.bind([this](web::WebTask::Event* e) {
            if (web::WebResponse* res = e->getValue()) {
                if (!res->ok()) {
                    Notification::create("AI request failed!", NotificationIcon::Error)->show();
                    return;
                }
                this->handleAIResponse(res->string().unwrapOr(""));
            }
        });

        m_fields->m_listener.setFilter(req.post(url));
    }

    void handleAIResponse(std::string const& body) {
        auto parsed = matjson::parse(body);
        if (!parsed.isOk()) {
            Notification::create("Invalid JSON from AI", NotificationIcon::Error)->show();
            return;
        }

        auto root = parsed.unwrap();
        auto textOpt = root["candidates"][0]["content"]["parts"][0]["text"].asString();
        if (!textOpt.isOk()) {
            Notification::create("No AI text returned", NotificationIcon::Error)->show();
            return;
        }

        // Clean up markdown code fences if the AI added any
        std::string aiText = textOpt.unwrap();
        auto start = aiText.find('[');
        auto end = aiText.rfind(']');
        if (start == std::string::npos || end == std::string::npos) {
            Notification::create("AI did not return object array", NotificationIcon::Error)->show();
            return;
        }
        aiText = aiText.substr(start, end - start + 1);

        auto arrParsed = matjson::parse(aiText);
        if (!arrParsed.isOk() || !arrParsed.unwrap().isArray()) {
            Notification::create("Could not parse decor objects", NotificationIcon::Error)->show();
            return;
        }

        int placed = 0;
        for (auto const& item : arrParsed.unwrap().asArray().unwrap()) {
            int id = item["id"].asInt().unwrapOr(1705);
            float x = item["x"].asDouble().unwrapOr(0.0);
            float y = item["y"].asDouble().unwrapOr(0.0);
            float scale = item["scale"].asDouble().unwrapOr(1.0);

            auto obj = m_editorLayer->createObject(id, {x, y}, false);
            if (obj) {
                obj->setScale(scale);
                placed++;
            }
        }

        Notification::create(
            fmt::format("Placed {} AI decor objects!", placed),
            NotificationIcon::Success
        )->show();
    }
};
