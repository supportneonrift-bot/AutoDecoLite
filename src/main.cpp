#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/utils/web.hpp>
#include <Geode/utils/file.hpp>
#include <Geode/utils/base64.hpp>
#include <Geode/utils/async.hpp>
#include <algorithm>
#include "Config.hpp"

using namespace geode::prelude;

class $modify(DecoUI, EditorUI) {
    struct Fields {
        async::TaskHolder<web::WebResponse> request;
    };

    bool init(LevelEditorLayer* layer);
    void onMenu(CCObject*);

    void say(std::string const& text) {
        FLAlertLayer::create("Auto Deco", text, "OK")->show();
    }

    void generate(std::string const& idea) {
        auto key = Mod::get()->getSettingValue<std::string>("api-key");
        if (key.empty()) return say("Pon tu API key en los ajustes del mod");
        if (m_fields->request.isPending()) return say("Espera, sigo trabajando");

        auto sel = this->getSelectedObjects();
        if (!sel || sel->count() < 2) return say("Selecciona un area (2 objetos o mas)");

        float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
        for (auto o : CCArrayExt
