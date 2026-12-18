#include "Config.hpp"

#include <algorithm>

using namespace geode::prelude;

namespace cfg {
    std::string levelKey(GJGameLevel* level) {
        if (!level) return "desconocido";

        int const id = level->m_levelID.value();
        switch (level->m_levelType) {
            case GJLevelType::Main:
                return fmt::format("main-{}", id);
            case GJLevelType::Editor:
                // Niveles creados por ti (aun sin subir): se identifican por nombre.
                return fmt::format("local-{}", std::string(level->m_levelName));
            default:
                if (id > 0) return fmt::format("id-{}", id);
                return fmt::format("local-{}", std::string(level->m_levelName));
        }
    }

    int levelOverride(std::string const& key) {
        auto mod = Mod::get();
        auto saveKey = "nivel:" + key;
        if (!mod->hasSavedValue(saveKey)) return 0;
        return std::clamp(mod->getSavedValue<int>(saveKey), 0, 100);
    }

    void setLevelOverride(std::string const& key, int percent) {
        Mod::get()->setSavedValue<int>("nivel:" + key, std::clamp(percent, 0, 100));
        ++thresholdVersion;
    }

    int effectiveThreshold(std::string const& key) {
        int const own = levelOverride(key);
        return own > 0 ? own : globalThreshold;
    }
}
