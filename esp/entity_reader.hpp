#pragma once
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace dyn {

constexpr size_t kNameMax = 64; // UTF-8

struct Player {
    uint32_t id = 0;
    uint16_t flags = 0;
    uint8_t  team = 255;
    float    pos[3] = {};
    float    rot[4] = { 0.f, 0.f, 0.f, 1.f };
    float    hp = -1.f;
    char     name[kNameMax] = {};
};

struct Context {
    uint64_t klass_bindings = 0;
    uint64_t klass_object = 0;
    uint64_t klass_netref = 0;
    uint64_t method_find = 0;
    uint64_t type_bindings = 0;
    uint64_t array_hold = 0;

    size_t off_camera = 0, off_local = 0, off_hp = 0, off_team = 0, off_name = 0;
    size_t off_netref = 0, off_instid = 0;

    uint64_t cache[64] = {};
    size_t cache_n = 0;
    uint64_t cache_stamp = 0;
    uint32_t local_id = 0;

    std::unordered_map<uint64_t, uint32_t> ids; // chave estavel -> id
    uint32_t next_id = 1;

    bool ready = false;
    char resolved[256] = {};
};

bool init(Context& ctx);
void reset(Context& ctx);
bool poll(Context& ctx, std::vector<Player>& out);

} // namespace dyn