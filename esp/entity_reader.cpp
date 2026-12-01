#include "entity_reader.hpp"
#include "il2cpp_api.hpp"

#include <cmath>
#include <cstring>
#include <windows.h>

namespace dyn {
namespace {

constexpr size_t kObjCachedPtr   = 0x10;
constexpr size_t kCompGameObject = 0x08;
constexpr size_t kGoActive       = 0x68;
constexpr size_t kTrsLocalPos    = 0x38;
constexpr size_t kTrsLocalRot    = 0x44;
constexpr size_t kTrsFather      = 0x68;
constexpr size_t kArrayData      = 0x20;

inline uint64_t rd(uint64_t p) { return p ? *reinterpret_cast<uint64_t*>(p) : 0; }
inline float rdf(uint64_t p) { return p ? *reinterpret_cast<float*>(p) : 0.f; }
inline uint8_t rdb(uint64_t p) { return p ? *reinterpret_cast<uint8_t*>(p) : 0; }

void compose(const float p[3], const float q[4], float out[3]) {
    const float x = p[0] + out[0] * (1.f - 2.f * (q[1] * q[1] + q[2] * q[2]))
                         + out[1] * 2.f * (q[0] * q[1] - q[2] * q[3])
                         + out[2] * 2.f * (q[0] * q[2] + q[1] * q[3]);
    const float y = p[1] + out[0] * 2.f * (q[0] * q[1] + q[2] * q[3])
                         + out[1] * (1.f - 2.f * (q[0] * q[0] + q[2] * q[2]))
                         + out[2] * 2.f * (q[1] * q[2] - q[0] * q[3]);
    const float z = p[2] + out[0] * 2.f * (q[0] * q[2] - q[1] * q[3])
                         + out[1] * 2.f * (q[1] * q[2] + q[0] * q[3])
                         + out[2] * (1.f - 2.f * (q[0] * q[0] + q[1] * q[1]));
    out[0] = x; out[1] = y; out[2] = z;
}

bool world_pos(uint64_t trs, float out[3]) {
    __try {
        if (!trs) return false;
        std::memcpy(out, reinterpret_cast<void*>(trs + kTrsLocalPos), 12);
        for (int i = 0; i < 8; ++i) {
            uint64_t father = rd(trs + kTrsFather);
            if (!father) break;
            float pp[3], pq[4];
            std::memcpy(pp, reinterpret_cast<void*>(father + kTrsLocalPos), 12);
            std::memcpy(pq, reinterpret_cast<void*>(father + kTrsLocalRot), 16);
            compose(pp, pq, out);
            trs = father;
        }
        return std::isfinite(out[0]) && std::isfinite(out[1]) && std::isfinite(out[2]);
    }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

void utf8(const uint16_t* w, int32_t len, char* out, size_t cap) {
    WideCharToMultiByte(CP_UTF8, 0, reinterpret_cast<const wchar_t*>(w), len, out, static_cast<int>(cap - 1), nullptr, nullptr);
}

size_t pick(uint64_t klass, const char* const* names, size_t n) {
    for (size_t i = 0; i < n; ++i) {
        const size_t o = il2::field_offset(klass, names[i]);
        if (o) return o;
    }
    return 0;
}

uint64_t find_image() {
    size_t n = 0;
    const uint64_t* asms = reinterpret_cast<const uint64_t*>(
        abi::call(il2::fn_domain_assemblies, il2::domain, reinterpret_cast<uint64_t>(&n)));
    if (!asms) return 0;
    for (size_t i = 0; i < n; ++i) {
        const uint64_t img = abi::call(il2::fn_assembly_image, asms[i]);
        if (!img) continue;
        if (il2::class_from_name(img, "Axlebolt.Standoff.Gameplay.Player", "PlayerBindings")) return img;
    }
    return 0;
}

void refresh(Context& ctx) {
    ctx.cache_n = 0;
    uint64_t exc = 0;
    uint64_t args[1] = { ctx.type_bindings };
    const uint64_t arr = abi::call(il2::fn_runtime_invoke, ctx.method_find, 0,
                                   reinterpret_cast<uint64_t>(args), reinterpret_cast<uint64_t>(&exc));
    if (!arr || exc) return;
    ctx.array_hold = arr;

    const size_t n = static_cast<size_t>(abi::call(il2::fn_array_length, arr));
    for (size_t i = 0; i < n && ctx.cache_n < 64; ++i) {
        const uint64_t obj = rd(arr + kArrayData + i * 8);
        if (obj) ctx.cache[ctx.cache_n++] = obj;
    }
}

} // namespace

bool init(Context& ctx) {
    reset(ctx);
    if (!il2::init()) return false;

    const uint64_t img = find_image();
    if (!img) return false;

    ctx.klass_bindings = il2::class_from_name(img, "Axlebolt.Standoff.Gameplay.Player", "PlayerBindings");
    ctx.klass_object   = il2::class_from_name(img, "UnityEngine", "Object");
    if (!ctx.klass_bindings || !ctx.klass_object) return false;

    const uint64_t m = abi::call(il2::fn_class_method, ctx.klass_object,
                                 reinterpret_cast<uint64_t>("FindObjectsOfType"), 1);
    if (!m) return false;
    ctx.method_find = m;

    const uint64_t type = abi::call(il2::fn_class_get_type, ctx.klass_bindings);
    ctx.type_bindings = type ? abi::call(il2::fn_type_get_object, type) : 0;
    if (!ctx.type_bindings) return false;

    static const char* cam[]  = { "CameraPlaceholder", "cameraPlaceholder", "Camera" };
    static const char* loc[]  = { "IsLocal", "isLocal", "Local", "isOwned" };
    static const char* hp[]   = { "Health", "health", "Hp", "hp", "CurrentHealth" };
    static const char* team[] = { "Team", "team", "TeamId", "teamId" };
    static const char* name[] = { "Nickname", "nickname", "Name", "name", "Nick" };

    ctx.off_camera = pick(ctx.klass_bindings, cam, 3);
    ctx.off_local  = pick(ctx.klass_bindings, loc, 4);
    ctx.off_hp     = pick(ctx.klass_bindings, hp, 5);
    ctx.off_team   = pick(ctx.klass_bindings, team, 4);
    ctx.off_name   = pick(ctx.klass_bindings, name, 5);
    if (!ctx.off_camera) return false;

    snprintf(ctx.resolved, sizeof(ctx.resolved),
             "cam=%zu local=%zu hp=%zu team=%zu name=%zu",
             ctx.off_camera, ctx.off_local, ctx.off_hp, ctx.off_team, ctx.off_name);

    ctx.ready = true;
    return true;
}

void reset(Context& ctx) { ctx = Context{}; }

bool poll(Context& ctx, std::vector<Player>& out) {
    out.clear();
    if (!ctx.ready) return false;

    const uint64_t now = GetTickCount64();
    if (now - ctx.cache_stamp > 500) {
        refresh(ctx);
        ctx.cache_stamp = now;
    }

    ctx.local_id = 0;

    for (size_t i = 0; i < ctx.cache_n; ++i) {
        const uint64_t b = ctx.cache[i];
        if (il2::object_class(b) != ctx.klass_bindings) continue;

        const uint64_t go = rd(b + kCompGameObject);
        if (!go || !rdb(go + kGoActive)) continue;

        const uint64_t cam_obj = rd(b + ctx.off_camera);
        const uint64_t trs = rd(cam_obj + kObjCachedPtr);
        if (!trs) continue;

        Player p{};
        if (!world_pos(trs, p.pos)) continue;
        __try { std::memcpy(p.rot, reinterpret_cast<void*>(trs + kTrsLocalRot), 16); }
        __except (EXCEPTION_EXECUTE_HANDLER) { p.rot[3] = 1.f; }

        const uint64_t nref = ctx.off_netref ? rd(b + ctx.off_netref) : 0;
        uint32_t base_id = 0;
        if (nref) base_id = static_cast<uint32_t>(rd(nref + ctx.off_instid) & 0xFFFFFFFFu);
        if (!base_id) base_id = static_cast<uint32_t>((b >> 4) & 0xFFFFFFFFu);

        auto it = ctx.ids.find(b);
        if (it == ctx.ids.end()) {
            const uint32_t id = ctx.next_id++;
            ctx.ids.emplace(b, id);
            p.id = id;
        } else {
            p.id = it->second;
        }

        if (ctx.off_local && rdb(b + ctx.off_local)) { p.flags |= 1u << 1; ctx.local_id = p.id; }
        if (ctx.off_hp) p.hp = rdf(b + ctx.off_hp); else p.flags |= 1u << 6;
        if (ctx.off_team) p.team = rdb(b + ctx.off_team); else p.flags |= 1u << 7;

        if (ctx.off_name) {
            const uint64_t str = rd(b + ctx.off_name);
            if (str) {
                const uint64_t w = abi::call(il2::fn_string_chars, str);
                const int32_t len = static_cast<int32_t>(abi::call(il2::fn_string_length, str));
                if (w && len > 0) utf8(reinterpret_cast<const uint16_t*>(w), len, p.name, kNameMax);
            } else {
                p.flags |= 1u << 8;
            }
        } else {
            p.flags |= 1u << 8;
        }

        if (p.hp > 0.f) p.flags |= 1u;
        out.push_back(p);
        if (out.size() >= 32) break;
    }
    return !out.empty();
}

} // namespace dyn