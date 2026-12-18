#pragma once

#include <Geode/Geode.hpp>

#include <string>

// Valores de configuracion en memoria (se actualizan cuando cambias los ajustes),
// para no leer los ajustes de Geode en cada frame.
namespace cfg {
    inline bool enabled = true;
    inline int globalThreshold = 50;
    inline bool inPractice = false;
    inline bool showIndicator = true;
    inline bool pauseButton = true;

    // Se incrementa cada vez que cambia algun umbral, para que el nivel
    // abierto lo vuelva a leer sin tener que consultar los ajustes cada frame.
    inline unsigned thresholdVersion = 0;

    // Clave unica para guardar el % propio de cada nivel.
    std::string levelKey(GJGameLevel* level);

    // % propio de un nivel (0 = usa el global).
    int levelOverride(std::string const& key);
    void setLevelOverride(std::string const& key, int percent);

    // % que se usa de verdad en un nivel.
    int effectiveThreshold(std::string const& key);
}
