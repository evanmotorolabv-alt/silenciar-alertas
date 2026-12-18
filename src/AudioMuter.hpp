#pragma once

#include <filesystem>
#include <functional>
#include <string>
#include <vector>

// Silencia (en el mezclador de volumen de Windows) los programas de la lista.
// Todo el trabajo con el audio se hace en un hilo aparte para que el juego
// nunca se trabe justo cuando llegas al porcentaje.
namespace audio_muter {
    // Funcion para escribir mensajes en el log (se llama desde otro hilo).
    void setLogger(std::function<void(std::string const&)> logger);

    // Arranca el hilo de trabajo. `markerFile` es un archivo que se crea
    // mientras hay programas silenciados; si el juego se cierra de golpe,
    // al volver a abrirlo se usa para devolver el sonido.
    void start(std::filesystem::path markerFile);

    // Lista de ejecutables a silenciar (ej. "obs64.exe"). Sin distinguir mayusculas.
    void setTargets(std::vector<std::string> exeNames);

    // Pide silenciar / devolver el sonido. Es instantaneo (no bloquea).
    void setMuted(bool muted);

    // Ultimo estado pedido.
    bool isMuted();

    // Devuelve el sonido de forma sincrona y detiene el hilo (al cerrar el juego).
    void shutdown();
}
