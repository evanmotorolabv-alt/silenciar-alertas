#pragma once

#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>

#include <string>

// Ventana del menu de pausa para elegir desde que % se silencian las alertas
// en el nivel actual (o volver a usar el % global).
class ThresholdPopup : public geode::Popup {
protected:
    std::string m_key;
    int m_value = 50;
    bool m_useGlobal = true;
    int m_currentPercent = 0;
    cocos2d::CCLabelBMFont* m_valueLabel = nullptr;
    cocos2d::CCLabelBMFont* m_modeLabel = nullptr;

    bool init(std::string key, std::string const& levelName, int currentPercent);
    void refreshLabels();

    void onStep(cocos2d::CCObject* sender);
    void onUseCurrent(cocos2d::CCObject*);
    void onUseGlobal(cocos2d::CCObject*);
    void onSave(cocos2d::CCObject*);
    void onOpenSettings(cocos2d::CCObject*);

public:
    static ThresholdPopup* create(std::string key, std::string const& levelName, int currentPercent);
};
