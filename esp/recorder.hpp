#pragma once
// JSONL no contrato de telemetria v1: meta, frame (com ts_ms), end.
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

namespace demo {

constexpr size_t kNameMax = 64;

struct Player {
    uint32_t id = 0;
    uint16_t flags = 0;
    uint8_t  team = 255;
    float    pos[3] = {};
    float    rot[4] = { 0.f, 0.f, 0.f, 1.f };
    float    hp = -1.f;
    char     name[kNameMax] = {};
};

struct Config {
    std::wstring dir;
    uint32_t flush_every = 16;
    uint64_t rotate_bytes = 256ull * 1024ull * 1024ull;
};

bool init(const Config& cfg);
void shutdown();
bool active();
void toggle();

bool frame(uint32_t tick, const std::vector<Player>& players, uint32_t local_id);
uint64_t frames();
uint64_t dropped();

} // namespace demo