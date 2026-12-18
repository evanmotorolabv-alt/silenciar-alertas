#include <Geode/Geode.hpp>
#include <Geode/loader/GameEvent.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>

#include "AudioMuter.hpp"
#include "Config.hpp"
#include "ThresholdPopup.hpp"

using namespace geode::prelude;

// ---------------------------------------------------------------------------
// Ajustes
// ---------------------------------------------------------------------------

// "obs64.exe, Streamlabs OBS.exe; chrome" -> lista limpia
static std::vector<std::string> parseApps(std::string const& text) {
    std::vector<std::string> apps;
    std::string current;
    auto flush = [&] {
        auto start = current.find_first_not_of(" \t\"'");
        auto end = current.find_last_not_of(" \t\"'");
        if (start != std::string::npos) apps.push_back(current.substr(start, end - start + 1));
        current.clear();
    };
    for (char c : text) {
        if (c == ',' || c == ';' || c == '\n' || c == '\r') flush();
        else current += c;
    }
    flush();
    return apps;
}

$on_mod(Loaded) {
    auto mod = Mod::get();

    cfg::enabled = mod->getSettingValue<bool>("enabled");
    cfg::globalThreshold = static_cast<int>(mod->getSettingValue<int64_t>("threshold"));
    cfg::inPractice = mod->getSettingValue<bool>("practice");
    cfg::showIndicator = mod->getSettingValue<bool>("indicator");
    cfg::pauseButton = mod->getSettingValue<bool>("pause-button");

    listenForSettingChanges<bool>("enabled", [](bool value) {
        cfg::enabled = value;
        if (!value) audio_muter::setMuted(false);
    });
    listenForSettingChanges<int64_t>("threshold", [](int64_t value) {
        cfg::globalThreshold = static_cast<int>(value);
        ++cfg::thresholdVersion;
    });
    listenForSettingChanges<bool>("practice", [](bool value) { cfg::inPractice = value; });
    listenForSettingChanges<bool>("indicator", [](bool value) { cfg::showIndicator = value; });
    listenForSettingChanges<bool>("pause-button", [](bool value) { cfg::pauseButton = value; });
    listenForSettingChanges<std::string>("apps", [](std::string value) {
        audio_muter::setTargets(parseApps(value));
    });

    audio_muter::setLogger([](std::string const& msg) { log::info("{}", msg); });
    audio_muter::setTargets(parseApps(mod->getSettingValue<std::string>("apps")));
    audio_muter::start(std::filesystem::path(mod->getSaveDir().native()) / "silenciado-ahora.txt");
}

// Al cerrar el juego: devolver el sonido sí o sí.
$on_game(Exiting) {
    audio_muter::shutdown();
}

// ---------------------------------------------------------------------------
// Nivel
// ---------------------------------------------------------------------------

class $modify(SilencePlayLayer, PlayLayer) {
    struct Fields {
        bool muted = false;
        bool completed = false;
        int threshold = 50;
        unsigned thresholdVersion = ~0u;
        std::string levelKey;
        Ref<CCLabelBMFont> indicator;
    };

    bool init(GJGameLevel* level, bool dontCreateObjects) {
        if (!PlayLayer::init(level, dontCreateObjects)) return false;

        auto fields = m_fields.self();
        fields->levelKey = cfg::levelKey(level);
        this->refreshThreshold();

        // Indicador pequeño abajo a la izquierda
        auto label = CCLabelBMFont::create("Alertas en silencio", "bigFont.fnt");
        label->setID("indicador"_spr);
        label->setScale(.3f);
        label->setOpacity(150);
        label->setAnchorPoint({ 0.f, 0.f });
        label->setPosition({ 4.f, 4.f });
        label->setVisible(false);
        if (m_uiLayer) m_uiLayer->addChild(label, 1000);
        else this->addChild(label, 1000);
        fields->indicator = label;

        return true;
    }

    void refreshThreshold() {
        auto fields = m_fields.self();
        fields->threshold = cfg::effectiveThreshold(fields->levelKey);
        fields->thresholdVersion = cfg::thresholdVersion;
    }

    void setAlertsMuted(bool muted) {
        auto fields = m_fields.self();
        fields->muted = muted;
        audio_muter::setMuted(muted);
        if (fields->indicator) fields->indicator->setVisible(muted && cfg::showIndicator);
    }

    bool shouldWatch() {
        if (!cfg::enabled) return false;
        if (m_isPlatformer) return false;                  // los de plataforma no tienen %
        if (m_isPracticeMode && !cfg::inPractice) return false;
        if (m_fields->completed) return false;
        return true;
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);

        auto fields = m_fields.self();
        if (fields->thresholdVersion != cfg::thresholdVersion) this->refreshThreshold();

        if (!this->shouldWatch()) {
            if (fields->muted) this->setAlertsMuted(false);
            return;
        }
        if (!fields->muted && this->getCurrentPercent() >= static_cast<float>(fields->threshold)) {
            this->setAlertsMuted(true);
        }
    }

    // Moriste (o reiniciaste) y empiezas de nuevo: vuelven las alertas.
    void resetLevel() {
        PlayLayer::resetLevel();
        m_fields->completed = false;
        if (m_fields->muted) this->setAlertsMuted(false);
    }

    // Lo pasaste: que suenen las alertas para celebrar.
    void levelComplete() {
        m_fields->completed = true;
        if (m_fields->muted) this->setAlertsMuted(false);
        PlayLayer::levelComplete();
    }

    void onQuit() {
        if (m_fields->muted) this->setAlertsMuted(false);
        PlayLayer::onQuit();
    }

    // Por si se sale del nivel por otro camino (ej. botón de editar).
    void onExit() {
        if (m_fields->muted) this->setAlertsMuted(false);
        PlayLayer::onExit();
    }
};

// ---------------------------------------------------------------------------
// Botón en el menú de pausa
// ---------------------------------------------------------------------------

class $modify(SilencePauseLayer, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();
        if (!cfg::pauseButton) return;

        auto playLayer = PlayLayer::get();
        if (!playLayer || playLayer->m_isPlatformer) return;

        CCNode* sprite = CCSprite::createWithSpriteFrameName("GJ_musicOffBtn_001.png");
        if (sprite) {
            sprite->setScale(30.f / std::max(sprite->getContentSize().height, 1.f));
        }
        else {
            sprite = CircleButtonSprite::create(
                CCLabelBMFont::create("%", "bigFont.fnt"),
                CircleBaseColor::Green, CircleBaseSize::Small
            );
        }

        auto button = CCMenuItemSpriteExtra::create(
            sprite, this, menu_selector(SilencePauseLayer::onSilenceButton)
        );
        button->setID("boton-silenciar"_spr);

        if (auto menu = this->getChildByIDRecursive("right-button-menu")) {
            menu->addChild(button);
            menu->updateLayout();
        }
        else {
            auto winSize = CCDirector::get()->getWinSize();
            auto ownMenu = CCMenu::create();
            ownMenu->setID("menu-silenciar"_spr);
            ownMenu->setPosition({ winSize.width - 30.f, winSize.height / 2.f });
            ownMenu->addChild(button);
            this->addChild(ownMenu, 10);
        }
    }

    void onSilenceButton(CCObject*) {
        auto playLayer = PlayLayer::get();
        if (!playLayer || !playLayer->m_level) return;

        auto popup = ThresholdPopup::create(
            cfg::levelKey(playLayer->m_level),
            std::string(playLayer->m_level->m_levelName),
            static_cast<int>(playLayer->getCurrentPercent())
        );
        if (popup) popup->show();
    }
};
