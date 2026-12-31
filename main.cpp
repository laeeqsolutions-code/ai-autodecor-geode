#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/utils/web.hpp>
#include <Geode/utils/async.hpp>

using namespace geode::prelude;

// Edit this to change how the AI builds and decorates
static constexpr auto SYSTEM = R"(You are an expert Geometry Dash 2.2 level creator working inside the editor.
Reply with ONLY a JSON object, no markdown:
{"message":"short note","delete":[object indexes],"add":["1,ID,2,X,3,Y", ...]}
Each "add" entry is a GD object string of key,value pairs:
1 id, 2 x, 3 y, 4 flipX, 5 flipY, 6 rotation, 20 editor layer, 21 main color channel,
22 detail color channel, 24 z layer (-3..9), 25 z order, 32 scale, 57 groups (dot separated).
One block is 30 units. The lowest block on the ground is at y=15.
To change or move an object, delete its index and add the new version.
Color trigger: id 899, keys 23 channel, 7 red, 8 green, 9 blue, 10 duration.
Known gameplay ids: 1 block, 8 spike, 39 half spike, 35 yellow pad, 36 yellow orb,
67 blue pad, 84 blue orb, 140 pink pad, 141 pink orb, 10/11 gravity portals,
12 cube, 13 ship, 47 ball, 111 ufo, 660 wave, 745 robot.
Decoration rules:
- Never block the player's path or change gameplay unless asked.
- Reuse the decoration ids and style found in the objects you are given.
- Pick 2-3 matching colors. Layer: background (low z layer, larger, darker), structure, then small details.
- Outline block edges, fill empty space, vary scale and rotation, avoid plain repetition.
- When asked for a layout, keep every jump possible.
- At most 250 new objects per reply.)";

class AIPopup : public Popup {
    LevelEditorLayer* m_editor = nullptr;
    TextInput* m_key = nullptr;
    TextInput* m_prompt = nullptr;
    CCLabelBMFont* m_status = nullptr;
    std::vector<Ref<GameObject>> m_sent;
    async::TaskHolder<web::WebResponse> m_task;
    bool m_busy = false;

    bool init(LevelEditorLayer* editor) {
        if (!Popup::init(380.f, 220.f)) return false;
        m_editor = editor;
        this->setTitle("AI Deco");

        m_key = TextInput::create(320.f, "Gemini API key");
        m_key->setCommonFilter(CommonFilter::Any);
        m_key->setMaxCharCount(300);
        m_key->setPasswordChar('*');
        m_key->setString(Mod::get()->getSavedValue<std::string>("key"));
        m_mainLayer->addChildAtPosition(m_key, Anchor::Center, {0, 45});

        m_prompt = TextInput::create(320.f, "decorate this / build me a layout");
        m_prompt->setCommonFilter(CommonFilter::Any);
        m_prompt->setMaxCharCount(500);
        m_mainLayer->addChildAtPosition(m_prompt, Anchor::Center, {0, 5});

        m_status = CCLabelBMFont::create("Select objects first to limit the area", "bigFont.fnt");
        m_status->setScale(0.35f);
        m_mainLayer->addChildAtPosition(m_status, Anchor::Center, {0, -35});

        auto btn = CCMenuItemSpriteExtra::create(
            ButtonSprite::create("Launch"), this, menu_selector(AIPopup::onLaunch));
        m_buttonMenu->addChildAtPosition(btn, Anchor::Center, {0, -70});
        return true;
    }

    void status(std::string const& text) {
        m_status->setString(text.c_str());
        m_status->limitLabelWidth(340.f, 0.4f, 0.1f);
    }

    void onLaunch(CCObject*) {
        if (m_busy) return;
        std::string key(m_key->getString());
        std::string prompt(m_prompt->getString());
        if (key.empty() || prompt.empty()) return status("Enter a key and a request");
        Mod::get()->setSavedValue<std::string>("key", key);

        m_sent.clear();
        auto source = m_editor->m_editorUI->getSelectedObjects();
        if (!source || source->count() == 0) source = m_editor->m_objects;

        std::string level;
        for (auto obj : CCArrayExt<GameObject*>(source)) {
            if (m_sent.size() >= 600) break;
            level += fmt::format("{}: {}\n", m_sent.size(), std::string(obj->getSaveString(m_editor)));
            m_sent.push_back(obj);
        }

        auto parts = [](std::string const& text) {
            return std::vector<matjson::Value>{ matjson::makeObject({{"text", text}}) };
        };
        auto body = matjson::makeObject({
            {"systemInstruction", matjson::makeObject({{"parts", parts(SYSTEM)}})},
            {"contents", std::vector<matjson::Value>{ matjson::makeObject({
                {"role", "user"},
                {"parts", parts("Objects (index: data):\n" + level + "\nRequest: " + prompt)}
            })}},
            {"generationConfig", matjson::makeObject({
                {"responseMimeType", "application/json"},
                {"maxOutputTokens", 32000}
            })}
        });

        auto req = web::WebRequest();
        req.header("x-goog-api-key", key);
        req.header("content-type", "application/json");
        req.bodyJSON(body);
        req.timeout(std::chrono::seconds(300));

        m_busy = true;
        status("Thinking... keep this window open");
        m_task.spawn(req.post("https://generativelanguage.googleapis.com/v1beta/models/gemini-3.8-flash:generateContent"),
            [this](web::WebResponse res) { this->onReply(std::move(res)); });
    }

    void onReply(web::WebResponse res) {
        m_busy = false;
        if (!res.ok()) {
            log::error("{}", res.string().unwrapOr("no body"));
            return status(fmt::format("API error {} (see Geode log)", res.code()));
        }
        auto json = res.json().unwrapOrDefault();
        std::string text;
        for (auto& part : json["candidates"][0]["content"]["parts"]) {
            if (!part["thought"].asBool().unwrapOr(false))
                text += part["text"].asString().unwrapOr("");
        }
        auto a = text.find('{');
        auto b = text.rfind('}');
        if (a == std::string::npos || b == std::string::npos || b < a)
            return status("Bad reply, try a smaller request");
        auto parsed = matjson::parse(text.substr(a, b - a + 1));
        if (!parsed) return status("Reply was cut off, ask for less");
        auto plan = parsed.unwrap();

        std::string objects;
        for (auto& item : plan["add"]) {
            auto s = item.asString().unwrapOr("");
            if (s.starts_with("1,")) objects += s + ";";
        }

        auto ui = m_editor->m_editorUI;
        ui->deselectAll();
        std::set<int> gone;
        for (auto& item : plan["delete"]) {
            int i = static_cast<int>(item.asInt().unwrapOr(-1));
            if (i >= 0 && i < static_cast<int>(m_sent.size()) && gone.insert(i).second)
                ui->deleteObject(m_sent[i], false);
        }
        if (!objects.empty()) m_editor->createObjectsFromString(objects, false, false);
        m_sent.clear();
        status(plan["message"].asString().unwrapOr("Done"));
    }

public:
    static AIPopup* create(LevelEditorLayer* editor) {
        auto ret = new AIPopup;
        if (ret->init(editor)) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }
};

class $modify(AIEditorUI, EditorUI) {
    bool init(LevelEditorLayer* editor) {
        if (!EditorUI::init(editor)) return false;
        auto menu = CCMenu::create();
        auto btn = CCMenuItemSpriteExtra::create(
            ButtonSprite::create("AI"), this, menu_selector(AIEditorUI::onAI));
        btn->setScale(0.7f);
        menu->addChild(btn);
        auto size = CCDirector::get()->getWinSize();
        menu->setPosition({size.width / 2, size.height - 50});
        this->addChild(menu, 100);
        return true;
    }
    void onAI(CCObject*) {
        AIPopup::create(m_editorLayer)->show();
    }
};
