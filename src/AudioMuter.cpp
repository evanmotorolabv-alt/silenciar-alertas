#include "AudioMuter.hpp"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <fstream>
#include <functional>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace audio_muter {
    // Logger opcional (lo pone main.cpp para escribir en la consola de Geode).
    static std::function<void(std::string const&)> g_logger;
    void setLogger(std::function<void(std::string const&)> logger) {
        g_logger = std::move(logger);
    }
    static void logMsg(std::string const& msg) {
        if (g_logger) g_logger(msg);
    }
}

#ifdef _WIN32

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <objbase.h>
#include <mmdeviceapi.h>
#include <audiopolicy.h>

namespace audio_muter {
namespace {

// ---------------------------------------------------------------------------
// Utilidades
// ---------------------------------------------------------------------------

// Puntero COM minimo (para no depender de WRL/ATL).
template <class T>
struct Com {
    T* p = nullptr;
    Com() = default;
    Com(Com const&) = delete;
    Com& operator=(Com const&) = delete;
    Com(Com&& other) noexcept : p(other.p) { other.p = nullptr; }
    Com& operator=(Com&& other) noexcept {
        if (this != &other) {
            reset();
            p = other.p;
            other.p = nullptr;
        }
        return *this;
    }
    ~Com() { reset(); }
    void reset() {
        if (p) {
            p->Release();
            p = nullptr;
        }
    }
    T** put() {
        reset();
        return &p;
    }
    T* operator->() const { return p; }
    explicit operator bool() const { return p != nullptr; }
};

std::wstring widen(std::string const& s) {
    if (s.empty()) return {};
    int len = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring out(static_cast<size_t>(len), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), out.data(), len);
    return out;
}

std::string narrow(std::wstring const& w) {
    if (w.empty()) return {};
    int len = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    std::string out(static_cast<size_t>(len), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), out.data(), len, nullptr, nullptr);
    return out;
}

std::wstring lower(std::wstring s) {
    if (!s.empty()) {
        CharLowerBuffW(s.data(), static_cast<DWORD>(s.size()));
    }
    return s;
}

// Nombre del ejecutable de un proceso, en minusculas ("obs64.exe").
std::wstring exeNameOf(DWORD pid) {
    HANDLE proc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!proc) return {};
    wchar_t buffer[1024];
    DWORD size = static_cast<DWORD>(sizeof(buffer) / sizeof(buffer[0]));
    std::wstring name;
    if (QueryFullProcessImageNameW(proc, 0, buffer, &size)) {
        name.assign(buffer, size);
        auto slash = name.find_last_of(L"\\/");
        if (slash != std::wstring::npos) name = name.substr(slash + 1);
        name = lower(std::move(name));
    }
    CloseHandle(proc);
    return name;
}

// Recorre todas las sesiones de audio de todas las salidas activas
// (por si las alertas van a unos audifonos y el juego a otra salida).
// fn(instanceId, exeName, ISimpleAudioVolume*)
template <class Fn>
void forEachSession(Fn&& fn) {
    Com<IMMDeviceEnumerator> enumerator;
    if (FAILED(CoCreateInstance(
        __uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
        __uuidof(IMMDeviceEnumerator), reinterpret_cast<void**>(enumerator.put())
    ))) {
        return;
    }

    Com<IMMDeviceCollection> devices;
    if (FAILED(enumerator->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, devices.put()))) {
        return;
    }

    UINT deviceCount = 0;
    devices->GetCount(&deviceCount);

    DWORD const selfPid = GetCurrentProcessId();
    std::unordered_map<DWORD, std::wstring> nameCache;

    for (UINT d = 0; d < deviceCount; ++d) {
        Com<IMMDevice> device;
        if (FAILED(devices->Item(d, device.put()))) continue;

        Com<IAudioSessionManager2> manager;
        if (FAILED(device->Activate(
            __uuidof(IAudioSessionManager2), CLSCTX_ALL, nullptr,
            reinterpret_cast<void**>(manager.put())
        ))) {
            continue;
        }

        Com<IAudioSessionEnumerator> sessions;
        if (FAILED(manager->GetSessionEnumerator(sessions.put()))) continue;

        int sessionCount = 0;
        sessions->GetCount(&sessionCount);

        for (int i = 0; i < sessionCount; ++i) {
            Com<IAudioSessionControl> control;
            if (FAILED(sessions->GetSession(i, control.put()))) continue;

            Com<IAudioSessionControl2> control2;
            if (FAILED(control->QueryInterface(
                __uuidof(IAudioSessionControl2), reinterpret_cast<void**>(control2.put())
            ))) {
                continue;
            }

            // Nunca tocar los sonidos del sistema ni al propio Geometry Dash.
            if (control2->IsSystemSoundsSession() == S_OK) continue;

            DWORD pid = 0;
            if (FAILED(control2->GetProcessId(&pid)) || pid == 0 || pid == selfPid) continue;

            LPWSTR rawId = nullptr;
            std::wstring instanceId;
            if (SUCCEEDED(control2->GetSessionInstanceIdentifier(&rawId)) && rawId) {
                instanceId = rawId;
                CoTaskMemFree(rawId);
            }
            if (instanceId.empty()) continue;

            auto cached = nameCache.find(pid);
            if (cached == nameCache.end()) {
                cached = nameCache.emplace(pid, exeNameOf(pid)).first;
            }
            if (cached->second.empty()) continue;

            Com<ISimpleAudioVolume> volume;
            if (FAILED(control->QueryInterface(
                __uuidof(ISimpleAudioVolume), reinterpret_cast<void**>(volume.put())
            ))) {
                continue;
            }

            fn(instanceId, cached->second, std::move(volume));
        }
    }
}

// ---------------------------------------------------------------------------
// Estado compartido con el hilo principal
// ---------------------------------------------------------------------------

std::mutex g_mutex;
std::condition_variable g_cv;
bool g_wantMuted = false;
bool g_dirty = false;
bool g_stop = false;
bool g_targetsChanged = false;
std::unordered_set<std::wstring> g_targets;
std::atomic<bool> g_requestedMuted { false };
std::thread* g_thread = nullptr; // a proposito sin destruir si el juego crashea
std::filesystem::path g_markerFile;

// ---------------------------------------------------------------------------
// Estado del hilo de trabajo (solo se toca desde ese hilo)
// ---------------------------------------------------------------------------

struct MutedSession {
    std::wstring exe;
    Com<ISimpleAudioVolume> volume;
};

std::unordered_map<std::wstring, MutedSession> s_muted; // por id de instancia
std::unordered_set<std::wstring> s_touchedExes;         // programas que silenciamos

void writeMarker() {
    if (g_markerFile.empty()) return;
    std::error_code ec;
    std::filesystem::create_directories(g_markerFile.parent_path(), ec);
    std::ofstream out(g_markerFile, std::ios::trunc);
    for (auto const& exe : s_touchedExes) {
        out << narrow(exe) << "\n";
    }
}

void removeMarker() {
    if (g_markerFile.empty()) return;
    std::error_code ec;
    std::filesystem::remove(g_markerFile, ec);
}

void muteTargets(std::unordered_set<std::wstring> const& targets) {
    if (targets.empty()) return;

    size_t newlyMuted = 0;
    bool touchedChanged = false;

    forEachSession([&](std::wstring const& id, std::wstring const& exe, Com<ISimpleAudioVolume> volume) {
        if (s_muted.count(id)) return;     // ya es nuestra
        if (!targets.count(exe)) return;   // no esta en la lista

        BOOL alreadyMuted = FALSE;
        volume->GetMute(&alreadyMuted);
        if (alreadyMuted) {
            // Si ya la habiamos silenciado antes (el programa se reinicio y Windows
            // recordo el silencio), la adoptamos para devolverle el sonido despues.
            // Si no, la silencio el usuario a mano: no la tocamos.
            if (s_touchedExes.count(exe)) {
                s_muted.emplace(id, MutedSession { exe, std::move(volume) });
            }
            return;
        }

        if (SUCCEEDED(volume->SetMute(TRUE, nullptr))) {
            ++newlyMuted;
            if (s_touchedExes.insert(exe).second) touchedChanged = true;
            s_muted.emplace(id, MutedSession { exe, std::move(volume) });
        }
    });

    if (touchedChanged) writeMarker();
    if (newlyMuted > 0) {
        logMsg("Silenciadas " + std::to_string(newlyMuted) + " sesion(es) de audio");
    }
}

void unmuteAll() {
    if (s_muted.empty() && s_touchedExes.empty()) return;

    size_t restored = 0;
    for (auto& [id, session] : s_muted) {
        if (session.volume && SUCCEEDED(session.volume->SetMute(FALSE, nullptr))) {
            ++restored;
        }
    }
    s_muted.clear();

    // Por si un programa que silenciamos se reinicio mientras tanto y volvio
    // a abrir silenciado (Windows recuerda el silencio por programa).
    if (!s_touchedExes.empty()) {
        forEachSession([&](std::wstring const&, std::wstring const& exe, Com<ISimpleAudioVolume> volume) {
            if (!s_touchedExes.count(exe)) return;
            BOOL muted = FALSE;
            volume->GetMute(&muted);
            if (muted && SUCCEEDED(volume->SetMute(FALSE, nullptr))) ++restored;
        });
    }
    s_touchedExes.clear();
    removeMarker();

    if (restored > 0) {
        logMsg("Sonido devuelto a " + std::to_string(restored) + " sesion(es) de audio");
    }
}

// Si el juego se cerro de golpe con algo silenciado, devolver el sonido.
void restoreFromMarker() {
    if (g_markerFile.empty()) return;
    std::error_code ec;
    if (!std::filesystem::exists(g_markerFile, ec)) return;

    std::ifstream in(g_markerFile);
    std::string line;
    while (std::getline(in, line)) {
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        if (!line.empty()) s_touchedExes.insert(lower(widen(line)));
    }
    in.close();

    logMsg("El juego se cerro con alertas silenciadas: devolviendo el sonido");
    unmuteAll(); // tambien borra el archivo
}

void workerMain() {
    HRESULT const comInit = CoInitializeEx(nullptr, COINIT_MULTITHREADED);

    restoreFromMarker();

    std::unique_lock lock(g_mutex);
    while (true) {
        auto ready = [] { return g_dirty || g_stop; };
        if (g_wantMuted) {
            // Mientras esta silenciado, revisar cada poco por si un programa
            // de la lista abre una sesion de audio nueva.
            g_cv.wait_for(lock, std::chrono::milliseconds(1500), ready);
        }
        else {
            g_cv.wait(lock, ready);
        }

        bool const stop = g_stop;
        bool const want = g_wantMuted;
        bool const targetsChanged = g_targetsChanged;
        auto const targets = g_targets;
        g_dirty = false;
        g_targetsChanged = false;
        lock.unlock();

        if (stop) {
            unmuteAll();
            break;
        }
        if (targetsChanged) unmuteAll();
        if (want) muteTargets(targets);
        else unmuteAll();

        lock.lock();
    }

    if (SUCCEEDED(comInit)) CoUninitialize();
}

} // namespace

void start(std::filesystem::path markerFile) {
    std::lock_guard lock(g_mutex);
    if (g_thread) return;
    g_markerFile = std::move(markerFile);
    g_stop = false;
    g_thread = new std::thread(workerMain);
}

void setTargets(std::vector<std::string> exeNames) {
    std::unordered_set<std::wstring> targets;
    for (auto const& name : exeNames) {
        auto w = lower(widen(name));
        if (w.empty()) continue;
        if (w.size() < 4 || w.compare(w.size() - 4, 4, L".exe") != 0) w += L".exe";
        targets.insert(std::move(w));
    }
    {
        std::lock_guard lock(g_mutex);
        if (targets == g_targets) return;
        g_targets = std::move(targets);
        g_targetsChanged = true;
        g_dirty = true;
    }
    g_cv.notify_one();
}

void setMuted(bool muted) {
    g_requestedMuted = muted;
    {
        std::lock_guard lock(g_mutex);
        if (g_wantMuted == muted) return;
        g_wantMuted = muted;
        g_dirty = true;
    }
    g_cv.notify_one();
}

bool isMuted() {
    return g_requestedMuted;
}

void shutdown() {
    std::thread* thread = nullptr;
    {
        std::lock_guard lock(g_mutex);
        if (!g_thread) return;
        g_stop = true;
        g_wantMuted = false;
        g_dirty = true;
        thread = g_thread;
        g_thread = nullptr;
    }
    g_requestedMuted = false;
    g_cv.notify_one();
    if (thread->joinable()) thread->join();
    delete thread;
}

} // namespace audio_muter

#else // !_WIN32: este mod solo hace algo en Windows

namespace audio_muter {
    static std::atomic<bool> g_requestedMuted { false };
    void start(std::filesystem::path) {}
    void setTargets(std::vector<std::string>) {}
    void setMuted(bool muted) { g_requestedMuted = muted; }
    bool isMuted() { return g_requestedMuted; }
    void shutdown() { g_requestedMuted = false; }
}

#endif
