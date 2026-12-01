#include "recorder.hpp"

#include <chrono>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <windows.h>

namespace demo {
namespace {

// ---- nomes de chave do contrato v1: ajuste so aqui ----
constexpr const char* kKeyTick   = "tick";
constexpr const char* kKeyTs     = "ts_ms";
constexpr const char* kKeyLocal  = "local";
constexpr const char* kKeyPos    = "pos";
constexpr const char* kKeyRot    = "rot";
// ------------------------------------------------------

std::mutex g_mx;
Config g_cfg;
std::ofstream g_out;
std::wstring g_dir, g_tmp, g_final;

std::atomic<bool> g_active{ false };
std::atomic<bool> g_inited{ false };
std::atomic<uint64_t> g_frames{ 0 };
std::atomic<uint64_t> g_dropped{ 0 };
std::atomic<uint64_t> g_bytes{ 0 };
uint32_t g_pending = 0;
std::chrono::steady_clock::time_point g_t0;

void put_str(std::string& o, const char* s, size_t n) {
    o += '"';
    for (size_t i = 0; i < n && s[i]; ++i) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        if (c == '"' || c == '\\') { o += '\\'; o += static_cast<char>(c); }
        else if (c < 0x20) { char b[8]; snprintf(b, sizeof(b), "\\u%04x", c); o += b; }
        else o += static_cast<char>(c);
    }
    o += '"';
}

std::wstring module_dir() {
    wchar_t buf[MAX_PATH]{};
    GetModuleFileNameW(nullptr, buf, MAX_PATH);
    if (wchar_t* s = wcsrchr(buf, L'\\')) *s = L'\0';
    return buf;
}

std::wstring make_name() {
    SYSTEMTIME st; GetLocalTime(&st);
    wchar_t n[128];
    swprintf(n, 128, L"telemetry_%04u%02u%02u_%02u%02u%02u.jsonl",
             st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
    return g_dir + L"\\" + n;
}

bool open_file() {
    std::error_code ec;
    std::filesystem::create_directories(g_dir, ec);
    g_final = make_name();
    g_tmp = g_final + L".tmp";
    g_out.open(g_tmp, std::ios::binary | std::ios::trunc);
    if (!g_out.is_open()) return false;
    g_bytes.store(0);

    std::string meta;
    meta.reserve(512);
    meta += "{\"t\":\"meta\",\"schema\":1,\"producer\":\"esp/dyn\",\"game\":\"com.axlebolt.standoff2\",";
    meta += "\"observed\":[\"x\",\"y\",\"z\",\"rot\",\"hp\",\"team\",\"name\",\"local\"],";
    meta += "\"absent\":[\"ammo\",\"shots\",\"damage\",\"grenades\",\"round\",\"map\",\"score\",\"server_tick\"],";
    meta += "\"id_rule\":\"instance_id>name>ptr\",\"units\":\"meters_unverified\"}";
    g_out.write(meta.data(), static_cast<std::streamsize>(meta.size()));
    g_out.put('\n');
    g_out.flush();
    return true;
}

void close_file() {
    if (!g_out.is_open()) return;
    std::string end = "{\"t\":\"end\",\"frames\":" + std::to_string(g_frames.load()) +
                      ",\"dropped\":" + std::to_string(g_dropped.load()) + "}";
    g_out.write(end.data(), static_cast<std::streamsize>(end.size()));
    g_out.put('\n');
    g_out.flush();
    g_out.close();
    std::error_code ec;
    std::filesystem::rename(g_tmp, g_final, ec);
}

void rotate_locked() {
    close_file();
    open_file();
}

} // namespace

bool init(const Config& cfg) {
    if (g_inited.exchange(true)) return false;
    g_cfg = cfg;
    g_dir = cfg.dir.empty() ? (module_dir() + L"\\telemetry") : cfg.dir;
    g_t0 = std::chrono::steady_clock::now();
    if (!open_file()) { g_inited.store(false); return false; }
    return true;
}

void shutdown() {
    if (!g_inited.exchange(false)) return;
    g_active.store(false);
    std::lock_guard<std::mutex> lk(g_mx);
    close_file();
}

bool active() { return g_active.load(); }
void toggle() { if (g_inited.load()) g_active.store(!g_active.load()); }

bool frame(uint32_t tick, const std::vector<Player>& players, uint32_t local_id) {
    if (!g_active.load() || !g_inited.load()) return false;

    const auto ts = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - g_t0).count();

    std::string o;
    o.reserve(4096);
    o += "{\"t\":\"frame\",\"";
    o += kKeyTick; o += "\":"; o += std::to_string(tick);
    o += ",\""; o += kKeyTs; o += "\":"; o += std::to_string(ts);
    o += ",\""; o += kKeyLocal; o += "\":"; o += std::to_string(local_id);
    o += ",\"n\":"; o += std::to_string(players.size());
    o += ",\"players\":[";
    for (size_t i = 0; i < players.size(); ++i) {
        const Player& p = players[i];
        if (i) o += ',';
        o += "{\"id\":"; o += std::to_string(p.id);
        o += ",\"flags\":"; o += std::to_string(p.flags);
        o += ",\"team\":"; o += std::to_string(static_cast<int>(p.team));
        o += ",\"hp\":"; o += std::to_string(p.hp);
        char b[200];
        snprintf(b, sizeof(b),
                 ",\"%s\":[%.4f,%.4f,%.4f],\"%s\":[%.4f,%.4f,%.4f,%.4f]",
                 kKeyPos, p.pos[0], p.pos[1], p.pos[2],
                 kKeyRot, p.rot[0], p.rot[1], p.rot[2], p.rot[3]);
        o += b;
        o += ",\"name\":"; put_str(o, p.name, kNameMax);
        o += '}';
    }
    o += "]}";

    std::lock_guard<std::mutex> lk(g_mx);
    if (!g_out.is_open()) { g_dropped.fetch_add(1); return false; }
    g_out.write(o.data(), static_cast<std::streamsize>(o.size()));
    g_out.put('\n');
    g_bytes.fetch_add(o.size() + 1);
    g_frames.fetch_add(1);
    if (++g_pending >= g_cfg.flush_every) { g_out.flush(); g_pending = 0; }
    if (g_bytes.load() > g_cfg.rotate_bytes) rotate_locked();
    return true;
}

uint64_t frames() { return g_frames.load(); }
uint64_t dropped() { return g_dropped.load(); }

} // namespace demo