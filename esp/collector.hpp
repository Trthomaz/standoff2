
// ================================================================================
// Source published by: @imguisource_bot
// Follow: t.me/ImGui_Source_FIXNEY (ImGui Source)
// Backup: t.me/il2cpp_src (shit src 🧨)
// ================================================================================

#pragma once
#include "vm.hpp"
#include "profile32.hpp"
#include <atomic>
#include <functional>
#include <memory>
#include <string>

namespace hd {
struct Vec3 { float x,y,z; };
struct Vec4 { float x,y,z,w; };
struct Matrix { float v[16]; };
struct Point {float x{},y{};};
struct BoneLine {Point a,b;};
struct Box { float left,top,right,bottom;unsigned hp,maxHp;float distance;std::vector<BoneLine> skeleton;Point head{};float headRadius{}; };
inline constexpr std::array<int,19> boneIds{0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18};
inline constexpr std::array<std::array<unsigned,2>,18> boneLinks{{{0,7},{7,8},{8,9},{9,10},{8,11},{11,13},{13,15},{15,17},{8,12},{12,14},{14,16},{16,18},{0,1},{1,3},{3,5},{0,2},{2,4},{4,6}}};
struct Frame { std::vector<Box> boxes;std::string status;u64 produced{};unsigned tracked{}; };
using Log=std::function<void(const std::string&)>;
class Collector {
    Vm vm_;
    std::unique_ptr<Space> space_;
    std::vector<Mapping> maps_;
    std::vector<u64> players_,cameras_;
    std::unordered_set<u64> playerSet_,cameraSet_;
    u64 base_{},playerClass_{},statsClass_{},cameraClass_{},transformClass_{};
    size_t scanMap_{};u64 scanOffset_{};
    int transformData_=profile::transform_data,transformIndex_=profile::transform_index,transformEntries_=profile::transform_entries,transformParents_=profile::transform_parents;
    u64 refreshed_{},mapped_{},nextDiscovery_{};
    u64 activeWorld_{},rootSignature_{},rootObserved_{},rootChecked_{};
    bool activeRegistryReady_{},cameraReady_{};
    u64 selectedCamera_{};
    std::unordered_map<u64,u64> modelCache_;
    std::unordered_map<u64,std::array<unsigned char,48>> entryCache_;
    std::unordered_map<u64,int> parentCache_;
    std::map<Root,unsigned> roots_;
    std::vector<Root> attempted_;
    Log log_;
    bool transportLogged_{};
    std::string transportReason_;
    bool image(Space& s,const std::vector<Mapping>& maps,u64& base,std::atomic<bool>& stop);
    bool discover(std::atomic<bool>& stop);
    void scan(size_t budget,std::atomic<bool>& stop);
    bool transform(u64 managed,Vec3& out);
    bool position(u64 player,Vec3& out);
    bool bones(u64 player,std::array<Vec3,19>& points,unsigned& mask);
public:
    explicit Collector(Log log):log_(std::move(log)) {}
    Frame tick(int width,int height,std::atomic<bool>& stop);
};
bool project(const Matrix& view,const Matrix& projection,Vec3 p,int width,int height,float& x,float& y);
bool projectCombined(const Matrix& matrix,Vec3 p,int width,int height,float& x,float& y);
}
