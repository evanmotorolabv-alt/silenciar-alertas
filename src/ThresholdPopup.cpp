#include "ThresholdPopup.hpp"
#include "Config.hpp"

#include <Geode/ui/GeodeUI.hpp>
#include <Geode/ui/Notification.hpp>

#include <algorithm>

using namespace geode::prelude;

namespace {
    CCMenuItemSpriteExtra* makeButton(
        std::string const& text, char const* bg, float scale,
        CCObject* target, SEL_MenuHandler selector, int tag = 0
    ) {
        auto sprite = ButtonSprite::create(text.c_str(), "goldFont.fnt", bg, scale);
        auto button = CCMenuItemSpriteExtra::create(sprite, target, selector);
        button->setTag(tag);
        return button;
    }

    CCMenu* makeRow(float width) {
        auto row = CCMenu::create();
        row->setContentSize({ width, 32.f });
        row->setLayout(
            RowLayout::create()
                ->setAxisAlignment(AxisAlignment::Center)
                ->setGap(8.f)
        );
        return row;
    }
}

bool ThresholdPopup::init(std::string key, std::string const& levelName, int currentPercent) {
    if (!Popup::init(290.f, 235.f)) return false;

    m_key = std::move(key);
    m_currentPercent = std::clamp(currentPercent, 1, 100);

    int const own = cfg::levelOverride(m_key);
    m_useGlobal = own <= 0;
    m_value = m_useGlobal ? cfg::globalThreshold : own;

    this->setTitle("Silenciar alertas");

    auto nameLabel = CCLabelBMFont::create(levelName.c_str(), "goldFont.fnt");
    nameLabel->limitLabelWidth(250.f, .55f, .2f);
    m_mainLayer->addChildAtPosition(nameLabel, Anchor::Top, { 0.f, -45.f });

    m_valueLabel = CCLabelBMFont::create("", "bigFont.fnt");
    m_mainLayer->addChildAtPosition(m_valueLabel, Anchor::Center, { 0.f, 42.f });

    m_modeLabel = CCLabelBMFont::create("", "chatFont.fnt");
    m_mainLayer->addChildAtPosition(m_modeLabel, Anchor::Center, { 0.f, 15.f });

    // -5 -1 +1 +5
    auto steps = makeRow(260.f);
    for (int step : { -5, -1, 1, 5 }) {
        steps->addChild(makeButton(
            fmt::format("{:+}", step), "GJ_button_04.png", .75f,
            this, menu_selector(ThresholdPopup::onStep), step
        ));
    }
    m_buttonMenu->addChildAtPosition(steps, Anchor::Center, { 0.f, -18.f });
    steps->updateLayout();

    // Usar el % donde vas ahora / volver al global
    auto options = makeRow(270.f);
    options->addChild(makeButton(
        fmt::format("Donde voy ({}%)", m_currentPercent), "GJ_button_05.png", .55f,
        this, menu_selector(ThresholdPopup::onUseCurrent)
    ));
    options->addChild(makeButton(
        fmt::format("Global ({}%)", cfg::globalThreshold), "GJ_button_02.png", .55f,
        this, menu_selector(ThresholdPopup::onUseGlobal)
    ));
    m_buttonMenu->addChildAtPosition(options, Anchor::Center, { 0.f, -55.f });
    options->updateLayout();

    auto saveButton = makeButton(
        "Guardar", "GJ_button_01.png", .8f,
        this, menu_selector(ThresholdPopup::onSave)
    );
    m_buttonMenu->addChildAtPosition(saveButton, Anchor::Bottom, { 0.f, 25.f });

    // Engrane para abrir todos los ajustes del mod
    if (auto gear = CCSprite::createWithSpriteFrameName("accountBtn_settings_001.png")) {
        gear->setScale(.55f);
        auto gearButton = CCMenuItemSpriteExtra::create(
            gear, this, menu_selector(ThresholdPopup::onOpenSettings)
        );
        m_buttonMenu->addChildAtPosition(gearButton, Anchor::BottomRight, { -22.f, 22.f });
    }

    this->refreshLabels();
    return true;
}

void ThresholdPopup::refreshLabels() {
    m_valueLabel->setString(fmt::format("{}%", m_value).c_str());
    m_modeLabel->setString(
        m_useGlobal ? "Usando el % global (todos los niveles)"
                    : "% propio solo para este nivel"
    );
    m_modeLabel->limitLabelWidth(260.f, .7f, .3f);
}

void ThresholdPopup::onStep(CCObject* sender) {
    int const step = static_cast<CCNode*>(sender)->getTag();
    m_value = std::clamp(m_value + step, 1, 100);
    m_useGlobal = false;
    this->refreshLabels();
}

void ThresholdPopup::onUseCurrent(CCObject*) {
    m_value = m_currentPercent;
    m_useGlobal = false;
    this->refreshLabels();
}

void ThresholdPopup::onUseGlobal(CCObject*) {
    m_value = cfg::globalThreshold;
    m_useGlobal = true;
    this->refreshLabels();
}

void ThresholdPopup::onSave(CCObject*) {
    cfg::setLevelOverride(m_key, m_useGlobal ? 0 : m_value);

    auto text = m_useGlobal
        ? fmt::format("Este nivel usa el % global ({}%)", cfg::globalThreshold)
        : fmt::format("Alertas en silencio desde el {}% en este nivel", m_value);
    Notification::create(text, NotificationIcon::Success)->show();

    this->onClose(nullptr);
}

void ThresholdPopup::onOpenSettings(CCObject*) {
    geode::openSettingsPopup(Mod::get());
}

ThresholdPopup* ThresholdPopup::create(std::string key, std::string const& levelName, int currentPercent) {
    auto ret = new ThresholdPopup();
    if (ret->init(std::move(key), levelName, currentPercent)) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}
