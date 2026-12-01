
// ================================================================================
// Powered by @imguisource_bot | Channels: @ImGui_Source_FIXNEY, @il2cpp_src
// ================================================================================

#include "collector.hpp"
#include <cmath>
#include <set>
#include <sstream>

namespace hd {
namespace {
bool pointer(u64 p) { return p>=0x10000 && p<0x0000800000000000ULL; }
u64 ptr(Space& s,u64 address) { return s.value<profile::ptr_type>(address); }
bool classNameIs(Space& s,u64 klass,const char* expected,bool prefix=false) {
    u64 name=ptr(s,klass+profile::class_name_offset);char text[32]{};
    if(!s.read(name,text,sizeof(text)))return false;
    size_t n=std::strlen(expected);return n<sizeof(text)&&std::memcmp(text,expected,n)==0&&(prefix||text[n]==0);
}
bool finite(Vec3 p) { return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z)&&std::abs(p.x)<100000&&std::abs(p.y)<100000&&std::abs(p.z)<100000; }
float distance(Vec3 a,Vec3 b) { float x=a.x-b.x,y=a.y-b.y,z=a.z-b.z;return std::sqrt(x*x+y*y+z*z); }
Vec4 multiply(const Matrix& m,Vec4 p) {
    return {m.v[0]*p.x+m.v[4]*p.y+m.v[8]*p.z+m.v[12]*p.w,
        m.v[1]*p.x+m.v[5]*p.y+m.v[9]*p.z+m.v[13]*p.w,
        m.v[2]*p.x+m.v[6]*p.y+m.v[10]*p.z+m.v[14]*p.w,
        m.v[3]*p.x+m.v[7]*p.y+m.v[11]*p.z+m.v[15]*p.w};
}
bool matrixFinite(const Matrix& m) { for(float f:m.v)if(!std::isfinite(f)||std::abs(f)>1000000)return false;return true; }
bool viewValid(const Matrix& m) {
    if(!matrixFinite(m)||std::abs(m.v[15]-1)>0.01f)return false;
    if(std::abs(m.v[3])+std::abs(m.v[7])+std::abs(m.v[11])>0.01f)return false;
    for(int i=0;i<3;i++) { float n=m.v[i*4]*m.v[i*4]+m.v[i*4+1]*m.v[i*4+1]+m.v[i*4+2]*m.v[i*4+2];if(n<0.8f||n>1.2f)return false; }
    return true;
}
bool projectionValid(const Matrix& m) {
    return matrixFinite(m)&&std::abs(m.v[15])<0.001f&&std::abs(std::abs(m.v[11])-1)<0.01f&&std::abs(m.v[0])>0.1f&&std::abs(m.v[0])<20&&std::abs(m.v[5])>0.1f&&std::abs(m.v[5])<20;
}
Vec3 rotate(Vec4 q,Vec3 p) {
    Vec3 uv{q.y*p.z-q.z*p.y,q.z*p.x-q.x*p.z,q.x*p.y-q.y*p.x};
    Vec3 uuv{q.y*uv.z-q.z*uv.y,q.z*uv.x-q.x*uv.z,q.x*uv.y-q.y*uv.x};
    return {p.x+2*(q.w*uv.x+uuv.x),p.y+2*(q.w*uv.y+uuv.y),p.z+2*(q.w*uv.z+uuv.z)};
}
struct TransformEntry { Vec4 pos,rot,scale; };
bool validEntry(const TransformEntry& e) {
    float norm=e.rot.x*e.rot.x+e.rot.y*e.rot.y+e.rot.z*e.rot.z+e.rot.w*e.rot.w;
    return finite({e.pos.x,e.pos.y,e.pos.z})&&finite({e.scale.x,e.scale.y,e.scale.z})&&std::isfinite(norm)&&std::abs(norm-1)<0.1f&&std::abs(e.scale.x)>0.00001f&&std::abs(e.scale.y)>0.00001f&&std::abs(e.scale.z)>0.00001f;
}
}
bool project(const Matrix& view,const Matrix& projection,Vec3 p,int width,int height,float& x,float& y) {
    Vec4 v=multiply(view,{p.x,p.y,p.z,1}),c=multiply(projection,v);
    if(-v.z<0.05f||!std::isfinite(c.w)||std::abs(c.w)<0.0001f)return false;
    x=(c.x/c.w+1)*width*0.5f;y=(1-c.y/c.w)*height*0.5f;
    return std::isfinite(x)&&std::isfinite(y)&&x>-width&&x<2*width&&y>-height&&y<2*height;
}
bool projectCombined(const Matrix& matrix,Vec3 p,int width,int height,float& x,float& y) {
    Vec4 clip=multiply(matrix,{p.x,p.y,p.z,1});
    if(!std::isfinite(clip.w)||clip.w<0.05f)return false;
    x=(clip.x/clip.w+1)*width*0.5f;y=(1-clip.y/clip.w)*height*0.5f;
    return std::isfinite(x)&&std::isfinite(y)&&x>-width&&x<2*width&&y>-height&&y<2*height;
}
bool Collector::image(Space& s,const std::vector<Mapping>& maps,u64& base,std::atomic<bool>& stop) {
    std::array<unsigned char,64> header{};
    for(const auto& m:maps) {
        for(u64 off=0;off<m.size;off+=4096) {
            if(stop)return false;
            if(!vm_.physical(m.pa+off,header.data(),header.size()) || header!=profile::elf_header)continue;
            std::array<unsigned char,profile::fingerprint.size()> fingerprint{};
            u64 candidate=m.va+off;
            if(s.read(candidate+profile::fingerprint_rva,fingerprint.data(),fingerprint.size()) && fingerprint==profile::fingerprint) { base=candidate;return true; }
        }
    }
    return false;
}
bool Collector::discover(std::atomic<bool>& stop) {
    for(unsigned i=0;i<100&&!stop;++i) { for(auto r:vm_.roots())++roots_[r];Sleep(10); }
    std::vector<std::pair<Root,unsigned>> ranked(roots_.begin(),roots_.end());
    std::sort(ranked.begin(),ranked.end(),[](auto a,auto b){return a.second>b.second;});
    unsigned tried=0;
    for(auto [root,hits]:ranked) {
        if(stop)return false;
        if(std::find(attempted_.begin(),attempted_.end(),root)!=attempted_.end())continue;
        attempted_.push_back(root);
        Space candidate(vm_,root.first,root.second);auto maps=candidate.mappings();u64 found{};
        { std::ostringstream message;message<<"Scanning guest root 0x"<<std::hex<<root.first<<std::dec<<"; paging="<<root.second<<"; mapped ranges="<<maps.size();log_(message.str()); }
        if(image(candidate,maps,found,stop)) {
            space_=std::make_unique<Space>(vm_,root.first,root.second);base_=found;maps_=std::move(maps);
            rootSignature_=user_space_signature(vm_,root);rootObserved_=GetTickCount64();
            std::ostringstream out;out<<"Matched installed libunity: CR3=0x"<<std::hex<<root.first<<" base=0x"<<found;log_(out.str());return true;
        }
        if(++tried>=4)break;
    }
    if(attempted_.size()>=roots_.size()) { attempted_.clear();roots_.clear(); }
    return false;
}
void Collector::scan(size_t budget,std::atomic<bool>& stop) {
    std::array<profile::ptr_type,4096/sizeof(profile::ptr_type)> words{};size_t read=0;
    while(scanMap_<maps_.size()&&read<budget&&!stop) {
        const auto& m=maps_[scanMap_];
        if(scanOffset_>=m.size) { ++scanMap_;scanOffset_=0;continue; }
        u64 address=m.va+scanOffset_;
        if(vm_.physical(m.pa+scanOffset_,words.data(),4096)) {
            for(size_t i=0;i<words.size();++i) {
                u64 object=address+i*sizeof(profile::ptr_type);
                if(words[i]==playerClass_ && players_.size()<256 && !playerSet_.contains(object)) {
                    auto& s=*space_;
                    u64 stats=ptr(s,object+profile::stats);
                    unsigned char team=s.value<unsigned char>(object+profile::team);
                    if(ptr(s,stats)==statsClass_&&team>=1&&team<=2&&s.value<u64>(object+profile::net_id)) {
                        playerSet_.insert(object);players_.push_back(object);
                    }
                }
                if(words[i]==cameraClass_ && cameras_.size()<256 && cameraSet_.insert(object).second)cameras_.push_back(object);
            }
        }
        read+=4096;scanOffset_+=4096;
    }
    if(scanMap_>=maps_.size()) { scanMap_=0;scanOffset_=0; }
}
bool Collector::transform(u64 managed,Vec3& out) {
    auto& s=*space_;
    if(ptr(s,managed)!=transformClass_)return false;
    u64 native=ptr(s,managed+profile::native_object);if(!pointer(native))return false;
    auto decode=[&](int dataOff,int indexOff,int entryOff,int parentOff)->bool {
        auto entry=[&](u64 address,TransformEntry& e) {
            auto found=entryCache_.find(address);
            if(found==entryCache_.end()) {
                std::array<unsigned char,48> raw{};if(!s.read(address,raw.data(),raw.size()))return false;
                found=entryCache_.emplace(address,raw).first;
            }
            std::memcpy(&e,found->second.data(),sizeof(e));return validEntry(e);
        };
        u64 data=ptr(s,native+dataOff);int index{};
        if(!pointer(data)||!s.get(native+indexOff,index)||index<0||index>1048576)return false;
        u64 entries=ptr(s,data+entryOff),parents=ptr(s,data+parentOff);
        if(!pointer(entries)||!pointer(parents)||entries==parents)return false;
        TransformEntry e{};if(!entry(entries+u64(index)*48,e))return false;
        Vec3 result{e.pos.x,e.pos.y,e.pos.z};std::set<int> visited;
        for(int depth=0;depth<128;++depth) {
            u64 parentAddress=parents+u64(index)*4;int parent{};
            auto cachedParent=parentCache_.find(parentAddress);
            if(cachedParent==parentCache_.end()){if(!s.get(parentAddress,parent))return false;parentCache_.emplace(parentAddress,parent);}
            else parent=cachedParent->second;
            if(parent==-1) { out=result;return finite(out); }
            if(parent<0||parent>1048576||!visited.insert(parent).second)return false;
            if(!entry(entries+u64(parent)*48,e))return false;
            result=rotate(e.rot,{result.x*e.scale.x,result.y*e.scale.y,result.z*e.scale.z});
            result={result.x+e.pos.x,result.y+e.pos.y,result.z+e.pos.z};index=parent;
        }
        return false;
    };
    if(decode(transformData_,transformIndex_,transformEntries_,transformParents_))return true;
    if constexpr(profile::pointer_size==4)return false;
    // The old reader's native layout is not metadata. Probe a bounded set and
    // accept only a valid quaternion/scale hierarchy terminating at parent -1.
    for(int d:{0x38,0x40,0x48,0x50})for(int i:{0x40,0x48,0x50,0x58}) {
        if(d==i)continue;
        for(int e:{0x18,0x20,0x28})if(decode(d,i,e,e+8)) {
            transformData_=d;transformIndex_=i;transformEntries_=e;transformParents_=e+8;return true;
        }
    }
    return false;
}
bool Collector::position(u64 player,Vec3& out) {
    auto& s=*space_;
    u64 body=ptr(s,player+profile::body);
    if constexpr(profile::pointer_size==4)
        return pointer(body)&&transform(ptr(s,body+profile::body_root),out);
    if(pointer(body))for(unsigned off:{profile::body_root,profile::body_head,0x20U,0x38U})if(transform(ptr(s,body+off),out))return true;
    u64 container=ptr(s,player+profile::parts),list=ptr(s,container+profile::part_list);
    u64 array=ptr(s,list+profile::list_items);int count=s.value<int>(list+profile::list_size);
    if(!pointer(array)||count<1||count>128)return false;
    for(int i=0;i<count;++i) {
        u64 part=ptr(s,array+profile::array_data+u64(i)*profile::pointer_size);if(!pointer(part))continue;
        for(unsigned off:{profile::body_root,profile::body_head,0x20U,0x40U,0x38U})if(transform(ptr(s,part+off),out))return true;
    }
    return false;
}
bool Collector::bones(u64 player,std::array<Vec3,19>& points,unsigned& mask) {
    mask=0;if constexpr(profile::pointer_size!=4)return false;
    auto& s=*space_;
    u64 container=ptr(s,player+profile::parts),list=ptr(s,container+profile::part_list);
    int count=s.value<int>(list+profile::list_size);u64 array=ptr(s,list+profile::list_items);
    if(!pointer(array)||count<1||count>128)return false;
    std::array<std::uint32_t,128> parts{};
    if(!s.read(array+profile::array_data,parts.data(),count*4))return false;
    u64 model=0;
    if(auto cached=modelCache_.find(player);cached!=modelCache_.end())
        if(std::find(parts.begin(),parts.begin()+count,cached->second)!=parts.begin()+count)model=cached->second;
    if(!model)for(int i=0;i<count;++i)if(classNameIs(s,ptr(s,parts[i]),"bis")){model=parts[i];break;}
    if(!model){modelCache_.erase(player);return false;}
    if(modelCache_.size()>256)modelCache_.clear();modelCache_[player]=model;
    u64 bindings=ptr(s,model+0x18);
    if(!classNameIs(s,ptr(s,bindings),"CharacterBindings"))return false;
    u64 dictionary=ptr(s,bindings+0x10);
    if(!classNameIs(s,ptr(s,dictionary),"BonesDictionary"))return false;
    u64 map=ptr(s,dictionary+8),entries=ptr(s,map+0xc);
    int used=s.value<int>(map+0x10),capacity=s.value<int>(entries+0xc);
    if(!pointer(entries)||used<1||used>128||capacity<used||capacity>256)return false;
    struct Entry {int hash,next,key;std::uint32_t value;};
    std::array<Entry,128> records{};
    if(!s.read(entries+0x10,records.data(),used*sizeof(Entry)))return false;
    if(ptr(s,map+0xc)!=entries||s.value<int>(map+0x10)!=used)return false;
    for(int i=0;i<used;++i) {
        const auto& e=records[i];if(e.hash<0||e.key<0||e.key>=int(points.size()))continue;
        Vec3 p{};if(transform(e.value,p)){points[e.key]=p;mask|=1U<<e.key;}
    }
    return (mask&(1U<<10))!=0;
}
Frame Collector::tick(int width,int height,std::atomic<bool>& stop) {
    entryCache_.clear();parentCache_.clear();
    Frame frame;frame.produced=GetTickCount64();
    if(!space_) {
        if(!vm_.connect()) {
            std::string reason=capture_reason();
            if(reason!=transportReason_) {transportReason_=reason;log_(reason);}
            frame.status="Waiting for emulator VM";return frame;
        }
        if(!transportLogged_) { log_("Connected to installed BstkVMM read APIs; sampling CPU address spaces");transportLogged_=true; }
        if(!discover(stop)) { frame.status="Locating game memory";return frame; }
    }
    auto& s=*space_;s.clear();
    const u64 clock=GetTickCount64();
    if(clock-rootChecked_>=250) {
        for(auto current:vm_.roots())if(user_space_signature(vm_,current)==rootSignature_)rootObserved_=clock;
        rootChecked_=clock;
    }
    if(clock-rootObserved_>2000) {
        frame.status="Waiting for game address space";
        if(clock-rootObserved_>10000) {
            space_.reset();players_.clear();cameras_.clear();playerSet_.clear();cameraSet_.clear();roots_.clear();attempted_.clear();
            scanMap_=0;scanOffset_=0;activeWorld_=0;activeRegistryReady_=false;cameraReady_=false;
        }
        return frame;
    }
    unsigned char first[64]{};
    if(!s.read(base_,first,sizeof(first))||std::memcmp(first,profile::elf_header.data(),64)) {
        space_.reset();players_.clear();cameras_.clear();playerSet_.clear();cameraSet_.clear();
        roots_.clear();attempted_.clear();scanMap_=0;scanOffset_=0;
        activeWorld_=0;activeRegistryReady_=false;cameraReady_=false;
        frame.status="Game address space changed";return frame;
    }
    playerClass_=ptr(s,base_+profile::player_type);statsClass_=ptr(s,base_+profile::stats_type);
    cameraClass_=ptr(s,base_+profile::camera_type);transformClass_=ptr(s,base_+profile::transform_type);
    if(!pointer(playerClass_)||!pointer(cameraClass_)||!pointer(transformClass_)) { frame.status="Waiting for game classes";return frame; }
    u64 now=GetTickCount64();
    if((!activeRegistryReady_||!cameraReady_) && now-mapped_>15000) {
        u64 cursor=scanMap_<maps_.size()?maps_[scanMap_].va+scanOffset_:0;
        maps_=s.mappings();scanMap_=0;scanOffset_=0;
        if(cursor) {
            while(scanMap_<maps_.size() && maps_[scanMap_].va+maps_[scanMap_].size<=cursor)++scanMap_;
            if(scanMap_<maps_.size() && cursor>=maps_[scanMap_].va)scanOffset_=cursor-maps_[scanMap_].va;
        }
        mapped_=now;
    }
    size_t scanBudget=4*1024*1024;
    if constexpr(profile::pointer_size==4)scanBudget=activeRegistryReady_&&cameraReady_?512*1024:8*1024*1024;
    if(!activeRegistryReady_ || !cameraReady_) {
        scan(scanBudget,stop);nextDiscovery_=now;
    }
    auto stale=[&](u64 p,u64 klass){return ptr(s,p)!=klass;};
    std::erase_if(players_,[&](u64 p){if(stale(p,playerClass_)||!s.value<u64>(p+profile::net_id)){playerSet_.erase(p);return true;}return false;});
    std::erase_if(cameras_,[&](u64 p){if(stale(p,cameraClass_)||!ptr(s,p+profile::native_object)){cameraSet_.erase(p);return true;}return false;});
    std::vector<u64> actorObjects=players_;
    if constexpr(profile::pointer_size==4) {
        u64 registryClass=ptr(s,base_+profile::registry_type);
        std::set<u64> worlds;if(activeWorld_)worlds.insert(activeWorld_);
        for(u64 p:players_){u64 world=ptr(s,p+profile::world);if(pointer(world))worlds.insert(world);}
        std::vector<u64> best;int bestScore=-1;u64 selectedWorld=0;
        for(u64 world:worlds) {
            u64 registry=ptr(s,world+profile::world_registry);
            if(!registryClass||ptr(s,registry)!=registryClass)continue;
            u64 store=ptr(s,registry+profile::registry_store);
            if(!classNameIs(s,ptr(s,store),"ibc"))continue;
            u64 collection=ptr(s,store+profile::store_objects);
            if(!classNameIs(s,ptr(s,collection),"cmz",true))continue;
            u64 array=ptr(s,collection+profile::list_items);
            int count=s.value<int>(collection+profile::list_size);
            auto capacity=s.value<profile::ptr_type>(array+profile::array_length);
            if(count<1||count>4096||capacity<unsigned(count)||capacity>65536)continue;
            std::vector<profile::ptr_type> items(count);
            if(!s.read(array+profile::array_data,items.data(),items.size()*sizeof(profile::ptr_type)))continue;
            if(ptr(s,collection+profile::list_items)!=array||s.value<int>(collection+profile::list_size)!=count)continue;
            std::vector<u64> actors;std::unordered_set<u64> unique;unsigned owners=0;
            for(auto object:items) {
                if(!pointer(object)||ptr(s,object)!=playerClass_||!unique.insert(object).second)continue;
                if(ptr(s,object+profile::world)!=world)continue;
                actors.push_back(object);if(s.value<unsigned char>(object+profile::local)==1)++owners;
            }
            int score=(owners?100000:0)+int(actors.size());
            if(!actors.empty()&&score>bestScore){bestScore=score;best=std::move(actors);selectedWorld=world;}
        }
        activeRegistryReady_=!best.empty();
        if(!activeRegistryReady_){activeWorld_=0;frame.status="Waiting for active player registry";return frame;}
        activeWorld_=selectedWorld;actorObjects=std::move(best);
    }
    struct Player { u64 object,world;unsigned team,hp,maxHp;bool local;Vec3 pos{};bool hasPosition{};std::array<Vec3,19> bones{};unsigned boneMask{}; };
    std::vector<Player> valid;unsigned localTeam=0;u64 localWorld=0;Vec3 localPos{};bool localPose=false;
    for(u64 p:actorObjects) {
        if(ptr(s,p)!=playerClass_)continue;
        if(!s.value<u64>(p+profile::net_id))continue;
        Player v{};v.object=p;v.world=ptr(s,p+profile::world);v.team=s.value<unsigned char>(p+profile::team);
        unsigned char owned=2;if(!s.get(p+profile::local,owned)||owned>1||v.team<1||v.team>2)continue;
        v.local=owned==1;u64 stats=ptr(s,p+profile::stats);
        if(ptr(s,stats)!=statsClass_)continue;
        unsigned short hp{},maxHp{};
        if(!s.get(stats+profile::hp,hp)||!s.get(stats+profile::max_hp,maxHp)||maxHp==0||maxHp>10000||hp>maxHp)continue;
        v.hp=hp;v.maxHp=maxHp;v.hasPosition=position(p,v.pos);
        if(v.local) { localTeam=v.team;localWorld=v.world;if(v.hasPosition){localPos=v.pos;localPose=true;} }
        valid.push_back(v);
    }
    frame.tracked=unsigned(valid.size());
    if(!localTeam) { frame.status="Waiting for local player";return frame; }
    for(auto& player:valid)if(!player.local&&player.team!=localTeam&&player.world==localWorld&&player.hp)
        bones(player.object,player.bones,player.boneMask);
    struct Camera { Matrix view,projection;u64 identity{};Matrix combined{};bool hasCombined{}; };
    std::vector<Camera> cameraData;
    for(u64 c:cameras_) {
        u64 native=ptr(s,c+profile::native_object);if(!pointer(native))continue;
        if constexpr(profile::pointer_size==4) {
            Matrix view{},projection{};
            static_assert(profile::camera_projection==profile::camera_view+sizeof(Matrix));
            std::array<Matrix,3> matrices{};
            if(s.read(native+profile::camera_view,matrices.data(),sizeof(matrices))) {
                view=matrices[0];projection=matrices[1];
                if(viewValid(view)&&projectionValid(projection)&&matrixFinite(matrices[2]))
                    cameraData.push_back({view,projection,native,matrices[2],true});
            }
            continue;
        }
        std::array<unsigned char,0x600> raw{};if(!s.read(native,raw.data(),raw.size()))continue;
        std::vector<Matrix> views,projections;
        for(size_t off=0x20;off+64<=raw.size();off+=16) {
            Matrix m{};std::memcpy(&m,raw.data()+off,sizeof(m));
            if(viewValid(m))views.push_back(m);if(projectionValid(m))projections.push_back(m);
        }
        for(auto& view:views)for(auto& projection:projections)if(cameraData.size()<256)cameraData.push_back({view,projection});
    }
    cameraReady_=!cameraData.empty();
    // Choose the camera by its world position, not by the number of opponents
    // it happens to project. Switching cameras on that count causes jumps.
    if(localPose && cameraData.size()>1) {
        auto cameraEye=[&](const Camera& c) {
            const auto& v=c.view.v;
            Vec3 eye{-(v[0]*v[12]+v[1]*v[13]+v[2]*v[14]),
                     -(v[4]*v[12]+v[5]*v[13]+v[6]*v[14]),
                     -(v[8]*v[12]+v[9]*v[13]+v[10]*v[14])};
            return eye;
        };
        auto cameraDistance=[&](const Camera& c) {return distance(cameraEye(c),{localPos.x,localPos.y+1.6f,localPos.z});};
        auto chosen=std::min_element(cameraData.begin(),cameraData.end(),[&](const Camera& a,const Camera& b){return cameraDistance(a)<cameraDistance(b);});
        // The weapon camera shares the world camera pose but uses a narrower
        // FOV (observed 40 vs 60 degrees). Its projection magnifies motion.
        Vec3 referenceEye=cameraEye(*chosen);
        for(auto candidate=cameraData.begin();candidate!=cameraData.end();++candidate)
            if(distance(cameraEye(*candidate),referenceEye)<0.15f &&
               std::abs(candidate->projection.v[5])<std::abs(chosen->projection.v[5]))chosen=candidate;
        auto previous=std::find_if(cameraData.begin(),cameraData.end(),[&](const Camera& c){return c.identity&&c.identity==selectedCamera_;});
        // Camera bob and weapon cameras can exchange nearest-distance order
        // during mouse movement. Keep the selected camera while it is valid.
        if(previous!=cameraData.end() && distance(cameraEye(*previous),cameraEye(*chosen))<0.15f &&
           std::abs(previous->projection.v[5]-chosen->projection.v[5])<0.01f)chosen=previous;
        if(selectedCamera_!=chosen->identity) {
            std::ostringstream message;message<<"Selected camera 0x"<<std::hex<<chosen->identity;
            log_(message.str());
        }
        selectedCamera_=chosen->identity;
        Camera selected=*chosen;cameraData.assign(1,selected);
    }
    for(const auto& cam:cameraData) {
        auto screen=[&](Vec3 point,float& x,float& y) {
            if(!cam.hasCombined)return project(cam.view,cam.projection,point,width,height,x,y);
            return projectCombined(cam.combined,point,width,height,x,y);
        };
        std::vector<Box> projected;
        for(const auto& p:valid) {
            if(p.local||p.team==localTeam||p.world!=localWorld||!p.hp||!p.hasPosition)continue;
            float fx,fy,hx,hy;
            // A missing bone must not change the coordinate convention for one
            // frame. Use the same root-anchored height on every frame.
            Vec3 top{p.pos.x,p.pos.y+1.65f,p.pos.z};
            if(!screen(p.pos,fx,fy)||!screen(top,hx,hy))continue;
            float h=fy-hy;if(h<8||h>height*1.5f)continue;
            float cx=(fx+hx)*0.5f;
            Box box{cx-h*0.17f,hy,cx+h*0.17f,fy,p.hp,p.maxHp,localPose?distance(localPos,p.pos):-1};
            std::array<Point,19> projectedBones{};unsigned mask=0;
            float left=float(width*2),right=float(-width),upper=float(height*2),lower=float(-height);
            for(unsigned i=0;i<p.bones.size();++i)if(p.boneMask&(1U<<i)) {
                const auto& bone=p.bones[i];
                if(distance(bone,p.pos)>3.0f)continue;
                auto& point=projectedBones[i];if(!screen(bone,point.x,point.y))continue;
                mask|=1U<<i;left=std::min(left,point.x);right=std::max(right,point.x);
                upper=std::min(upper,point.y);lower=std::max(lower,point.y);
            }
            for(auto link:boneLinks)if((mask&(1U<<link[0]))&&(mask&(1U<<link[1])))
                box.skeleton.push_back({projectedBones[link[0]],projectedBones[link[1]]});
            if(mask&(1U<<10)) {
                Vec3 head=p.bones[10];Point center{},rim{};
                if(screen({head.x,head.y+0.07f,head.z},center.x,center.y)&&screen({head.x,head.y+0.17f,head.z},rim.x,rim.y)) {
                    box.head=center;box.headRadius=std::hypot(center.x-rim.x,center.y-rim.y);
                    left=std::min(left,center.x-box.headRadius);right=std::max(right,center.x+box.headRadius);
                    upper=std::min(upper,center.y-box.headRadius);lower=std::max(lower,center.y+box.headRadius);
                }
            }
            if(box.skeleton.size()>=10 && (mask&(1U<<5)) && (mask&(1U<<6))) {
                float padding=std::max(1.0f,(lower-upper)*0.025f);
                box.left=left-padding;box.right=right+padding;box.top=upper-padding;box.bottom=lower+padding;
            }
            projected.push_back(std::move(box));
        }
        if(projected.size()>frame.boxes.size())frame.boxes=std::move(projected);
    }
    frame.status=frame.boxes.empty()?(cameraData.empty()?"Waiting for valid camera":"Waiting for visible opponents"):"ESP active";
    return frame;
}
}
