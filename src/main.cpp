#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/utils/web.hpp>
#include <Geode/utils/file.hpp>
#include <Geode/utils/base64.hpp>
#include <Geode/utils/async.hpp>
#include <algorithm>

using namespace geode::prelude;

static const char* MODES[] = {"Deco nivel", "BG deco", "G deco", "Dibujo"};
static const char* DECOS[] = {"Brillo", "Pulso", "Varillas", "Nubes"};
static const int IDS[] = {503, 50, 15, 48};
static const char* COLORS[] = {"Neon", "Fuego", "Hielo"};
static const ccColor3B PAL[3][3] = {
    {{0,140,255}, {150,50,255}, {255,70,190}},
    {{255,40,0}, {255,130,0}, {255,220,0}},
    {{255,255,255}, {120,220,255}, {40,100,255}}
};

static int g_mode = 0, g_deco = 0, g_color = 0;
static std::string g_image, g_type;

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
        for (auto o : CCArrayExt<GameObject*>(sel)) {
            x0 = std::min(x0, o->getPositionX());
            x1 = std::max(x1, o->getPositionX());
            y0 = std::min(y0, o->getPositionY());
            y1 = std::max(y1, o->getPositionY());
        }
        int w = static_cast<int>((x1 - x0) / 30.f) + 1;
        int h = static_cast<int>((y1 - y0) / 30.f) + 1;
        if (w > 40 || h > 20) return say("Area muy grande (maximo 40x20)");

        std::vector<std::string> map(h, std::string(w, '.'));
        for (auto o : CCArrayExt<GameObject*>(m_editorLayer->m_objects)) {
            int c = static_cast<int>((o->getPositionX() - x0) / 30.f + .5f);
            int r = static_cast<int>((y1 - o->getPositionY()) / 30.f + .5f);
            if (c >= 0 && c < w && r >= 0 && r < h) map[r][c] = '#';
        }

        std::string prompt = fmt::format(
            "Editor de Geometry Dash. Modo: {}. Estilo: {}. Pedido: {}. "
            "Mapa {}x{} (# = objeto existente):\n",
            MODES[g_mode], DECOS[g_deco], idea, w, h);
        for (auto& row : map) prompt += row + "\n";
        prompt += "Responde SOLO con el mismo tamano de filas usando . (vacio) "
            "y 1,2,3 (color). Nunca pongas nada sobre #. Deco nivel: adorna "
            "junto a los objetos. BG deco: fondo disperso. G deco: suelo. "
            "Dibujo: dibuja el pedido o la imagen de referencia.";

        auto content = matjson::Value::array();
        if (!g_image.empty()) {
            auto source = matjson::Value::object();
            source["type"] = "base64";
            source["media_type"] = g_type;
            source["data"] = g_image;
            auto img = matjson::Value::object();
            img["type"] = "image";
            img["source"] = source;
            content.push(img);
        }
        auto text = matjson::Value::object();
        text["type"] = "text";
        text["text"] = prompt;
        content.push(text);

        auto msg = matjson::Value::object();
        msg["role"] = "user";
        msg["content"] = content;
        auto messages = matjson::Value::array();
        messages.push(msg);
        auto body = matjson::Value::object();
        body["model"] = "claude-sonnet-5-6";
        body["max_tokens"] = 4000;
        body["messages"] = messages;

        auto req = web::WebRequest();
        req.header("x-api-key", key);
        req.header("anthropic-version", "2023-06-01");
        req.bodyJSON(body);

        int mode = g_mode, deco = g_deco, color = g_color;
        Notification::create("Claude esta pensando...")->show();
        m_fields->request.spawn(
            req.post("https://api.anthropic.com/v1/messages"),
            [this, x0, y1, w, h, mode, deco, color](web::WebResponse res) {
                if (!res.ok()) return say(fmt::format("Error {}", res.code()));
                auto json = res.json().unwrapOr(matjson::Value::object());
                std::string out;
                for (auto& block : json["content"]) {
                    out += block["text"].asString().unwrapOr("");
                }
                this->build(out, x0, y1, w, h, mode, deco, color);
            });
    }

    void build(std::string const& out, float x0, float y1, int w, int h,
               int mode, int deco, int color) {
        for (int i = 0; i < 3; i++) {
            auto a = m_editorLayer->m_effectManager->getColorAction(901 + i);
            if (!a) continue;
            a->m_color = a->m_fromColor = a->m_toColor = PAL[color][i];
        }
        int r = 0, total = 0;
        size_t start = 0;
        while (start < out.size() && r < h) {
            size_t end = out.find('\n', start);
            if (end == std::string::npos) end = out.size();
            auto line = out.substr(start, end - start);
            start = end + 1;
            if (line.empty() || line.find_first_not_of(".123#\r") != std::string::npos)
                continue;
            for (int c = 0; c < w && c < (int)line.size(); c++) {
                if (line[c] < '1' || line[c] > '3') continue;
                auto obj = m_editorLayer->createObject(
                    mode == 3 ? 211 : IDS[deco],
                    { x0 + c * 30.f, y1 - r * 30.f }, false);
                if (!obj) continue;
                int ch = 901 + line[c] - '1';
                obj->m_isNoTouch = true;
                obj->m_zLayer = mode == 1 ? ZLayer::B3 : ZLayer::B2;
                obj->m_editorLayer = 99;
                if (obj->m_baseColor) obj->m_baseColor->m_colorID = ch;
                if (obj->m_detailColor) obj->m_detailColor->m_colorID = ch;
                total++;
            }
            r++;
        }
        say(fmt::format("Listo: {} objetos en la capa 99", total));
    }
};

class DecoMenu : public geode::Popup {
protected:
    DecoUI* m_ui = nullptr;
    TextInput* m_input = nullptr;
    async::TaskHolder<file::PickResult> m_pick;

    void button(char const* text, float y, std::function<void(ButtonSprite*)> fn) {
        auto spr = ButtonSprite::create(text);
        spr->setScale(.6f);
        auto btn = CCMenuItemExt::createSpriteExtra(spr, [fn, spr](auto) { fn(spr); });
        btn->setPosition({ 140.f, y });
        m_buttonMenu->addChild(btn);
    }

    bool init(DecoUI* ui) {
        if (!Popup::init(280.f, 260.f)) return false;
        m_ui = ui;
        this->setTitle("Auto Deco");
        button(MODES[g_mode], 205, [](auto s) { g_mode = (g_mode + 1) % 4; s->setString(MODES[g_mode]); });
        button(DECOS[g_deco], 173, [](auto s) { g_deco = (g_deco + 1) % 4; s->setString(DECOS[g_deco]); });
        button(COLORS[g_color], 141, [](auto s) { g_color = (g_color + 1) % 3; s->setString(COLORS[g_color]); });
        m_input = TextInput::create(230.f, "Que quieres?");
        m_input->setCommonFilter(CommonFilter::Any);
        m_input->setPosition({ 140.f, 108.f });
        m_mainLayer->addChild(m_input);
        button("Referencia", 72, [this](auto) { this->pickImage(); });
        button("Aceptar", 36, [this](auto) {
            m_ui->generate(m_input->getString());
            this->onClose(nullptr);
        });
        return true;
    }

    void pickImage() {
        m_pick.spawn(file::pick(file::PickMode::OpenFile, {}), [](file::PickResult res) {
            if (res.isErr()) return;
            auto path = res.unwrap();
            if (!path) return;
            auto data = file::readBinary(*path);
            if (data.isErr()) return;
            auto bytes = data.unwrap();
            if (bytes.size() < 4 || bytes.size() > 3'000'000) {
                Notification::create("Usa una imagen de menos de 3 MB")->show();
                return;
            }
            g_type = bytes[0] == 0x89 ? "image/png" : "image/jpeg";
            g_image = base64::encode(bytes, base64::Base64Variant::Normal);
            Notification::create("Imagen cargada")->show();
        });
    }

public:
    static DecoMenu* create(DecoUI* ui) {
        auto ret = new DecoMenu();
        if (ret->init(ui)) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }
};

bool DecoUI::init(LevelEditorLayer* layer) {
    if (!EditorUI::init(layer)) return false;
    auto spr = ButtonSprite::create("Auto Deco");
    spr->setScale(.5f);
    auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(DecoUI::onMenu));
    auto menu = CCMenu::createWithItem(btn);
    auto size = CCDirector::get()->getWinSize();
    menu->setPosition({ size.width - 60.f, size.height - 55.f });
    this->addChild(menu, 100);
    return true;
}

void DecoUI::onMenu(CCObject*) {
    DecoMenu::create(this)->show();
}
