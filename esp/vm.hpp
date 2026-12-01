
// ================================================================================
// Source archive verified by @imguisource_bot
// Channels:
// - ImGui Source (t.me/ImGui_Source_FIXNEY)
// - shit src 🧨 (t.me/il2cpp_src)
// ================================================================================

#pragma once
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <map>
#include <unordered_set>
#include <vector>
#include "capture.hpp"

namespace hd {
using u64 = std::uint64_t;
using Root = std::pair<u64,unsigned>; // CR3 and paging mode: legacy, PAE, long
struct Mapping { u64 va, pa, size; bool writable; };
bool local_copy(void* dst, const void* src, size_t bytes);
int invoke_read(void* fn, void* vm, u64 address, void* dst, size_t bytes);
void* invoke_cpu(void* fn, void* vm, unsigned cpu);
u64 invoke_cr3(void* fn, void* cpu);
bool invoke_normal(void* fn, void* vm, u64 address);

struct PhysicalMemory {
    virtual ~PhysicalMemory() = default;
    virtual bool physical(u64 address,void* dst,size_t bytes) const = 0;
};
inline u64 user_space_signature(const PhysicalMemory& memory,Root root) {
    std::array<unsigned char,4096> bytes{};
    unsigned length=root.second==2?32:4096;
    if(!memory.physical(root.first,bytes.data(),length))return 0;
    unsigned count=root.second==1?1024:(root.second==2?4:256),width=root.second==1?4:8;
    u64 hash=1469598103934665603ULL;unsigned present=0;
    for(unsigned i=0;i<count;++i) {
        u64 value=0;std::memcpy(&value,bytes.data()+i*width,width);
        if(root.second==2?!(value&1):((value&5)!=5))continue;
        u64 frame=value&(root.second==1?0xfffff000ULL:0x000ffffffffff000ULL);
        hash^=(u64(i)+1)*0x9e3779b97f4a7c15ULL^frame;hash*=1099511628211ULL;++present;
    }
    return present?hash:0;
}
class Vm final : public PhysicalMemory {
    void* vm_{};
    void* read_{};
    void* normal_{};
    void* cpu_{};
    void* cr3_{};
    void* cr4_{};
    void* efer_{};
    unsigned cpus_{};
public:
    bool connect();
    bool physical(u64 address, void* dst, size_t bytes) const override {
        if (!vm_ || !bytes || address > 0x1000000000ULL || bytes > 0x1000000000ULL-address) return false;
        for (u64 page=address&~4095ULL; page<address+bytes; page+=4096)
            if (!invoke_normal(normal_, vm_, page)) return false;
        return invoke_read(read_,vm_,address,dst,bytes)==0;
    }
    std::vector<Root> roots() const {
        std::vector<Root> result;
        for (unsigned i=0;i<cpus_;++i) {
            void* cpu=invoke_cpu(cpu_,vm_,i);
            if(!cpu)continue;
            unsigned mode=(invoke_cr3(efer_,cpu)&0x400)?3:((invoke_cr3(cr4_,cpu)&0x20)?2:1);
            u64 mask=mode==2?0xffffffe0ULL:(mode==1?0xfffff000ULL:0x000ffffffffff000ULL);
            u64 root=invoke_cr3(cr3_,cpu)&mask;
            Root key{root,mode};
            if (root && root<0x1000000000ULL && std::find(result.begin(),result.end(),key)==result.end()) result.push_back(key);
        }
        return result;
    }
};

class Space {
    const PhysicalMemory& vm_;
    std::map<u64,std::array<u64,512>> tables_;
    unsigned mode_;
    bool table(u64 pa, const std::array<u64,512>*& out) {
        pa&=0x000ffffffffff000ULL;
        if (!pa || pa>=0x1000000000ULL) return false;
        auto existing=tables_.find(pa);
        if (existing!=tables_.end()) { out=&existing->second; return true; }
        std::array<u64,512> data{};
        if (!vm_.physical(pa,data.data(),4096)) return false;
        out=&tables_.emplace(pa,data).first->second;
        return true;
    }
    bool word(u64 address,u64& value,unsigned width=8) {
        const std::array<u64,512>* page;
        if(!table(address&~4095ULL,page))return false;
        value=(*page)[(address&4095)/8];
        if(width==4)value=(value>>((address&7)*8))&0xffffffffULL;
        return true;
    }
    void append(std::vector<Mapping>& out,u64 va,u64 pa,u64 size,bool writable) {
        if(!out.empty()&&out.back().va+out.back().size==va&&out.back().pa+out.back().size==pa&&out.back().writable==writable)out.back().size+=size;
        else out.push_back({va,pa,size,writable});
    }
    void walk32(std::vector<Mapping>& out) {
        unsigned directories=mode_==2?4:1;
        unsigned entries=mode_==2?512:1024;
        unsigned width=mode_==2?8:4;
        for(unsigned top=0;top<directories;++top) {
            u64 directory=root&0xfffff000ULL,topEntry{};
            if(mode_==2) {if(!word((root&0xffffffe0ULL)+top*8,topEntry)||!(topEntry&1))continue;directory=topEntry&0x000ffffffffff000ULL;}
            for(unsigned di=0;di<entries;++di) {
                u64 de{};if(!word(directory+u64(di)*width,de,width)||(de&5)!=5)continue;
                unsigned shift=mode_==2?21:22;
                u64 va=(u64(top)<<30)+(u64(di)<<shift);
                if(de&128) {
                    u64 size=1ULL<<shift;
                    u64 pa=mode_==2?(de&0x000fffffffe00000ULL):((de&0xffc00000ULL)|((de&0x1fe000ULL)<<19));
                    append(out,va,pa,size,(de&2)!=0);continue;
                }
                u64 leaf=de&(mode_==2?0x000ffffffffff000ULL:0xfffff000ULL);
                for(unsigned ti=0;ti<entries;++ti) {
                    u64 te{};if(!word(leaf+u64(ti)*width,te,width)||(te&5)!=5)continue;
                    append(out,va+u64(ti)*4096,te&(mode_==2?0x000ffffffffff000ULL:0xfffff000ULL),4096,(de&te&2)!=0);
                }
            }
        }
    }
    void walk(u64 pa, int level, u64 base, bool writable, std::vector<Mapping>& out) {
        if (out.size()>2000000) return;
        const std::array<u64,512>* entries;
        if (!table(pa,entries)) return;
        unsigned count=level==4?256:512;
        for (unsigned i=0;i<count;++i) {
            u64 e=(*entries)[i];
            if ((e&5)!=5) continue; // present user mappings only
            u64 va=base+(u64(i)<<(12+(level-1)*9));
            bool write=writable&&(e&2);
            if (level==1 || ((level==2 || level==3) && (e&128))) {
                u64 size=1ULL<<(12+(level-1)*9);
                u64 phys=(e&0x000ffffffffff000ULL)&~(size-1);
                if (phys>=0x1000000000ULL || size>0x1000000000ULL-phys) continue;
                if (!out.empty() && out.back().va+out.back().size==va && out.back().pa+out.back().size==phys && out.back().writable==write)
                    out.back().size+=size;
                else out.push_back({va,phys,size,write});
            } else walk(e,level-1,va,write,out);
        }
    }
public:
    u64 root{};
    explicit Space(const PhysicalMemory& vm,u64 cr3,unsigned mode=3):vm_(vm),mode_(mode),root(cr3) {}
    void clear() { tables_.clear(); }
    unsigned mode() const {return mode_;}
    bool translate(u64 va,u64& pa) {
        if (va>=0x0000800000000000ULL) return false;
        if(mode_!=3) {
            if(va>=0x100000000ULL)return false;
            u64 de{},te{};
            if(mode_==2) {
                u64 top{};if(!word((root&0xffffffe0ULL)+((va>>30)&3)*8,top)||!(top&1))return false;
                if(!word((top&0x000ffffffffff000ULL)+((va>>21)&511)*8,de)||(de&5)!=5)return false;
                if(de&128) {pa=(de&0x000fffffffe00000ULL)+(va&0x1fffff);return true;}
                if(!word((de&0x000ffffffffff000ULL)+((va>>12)&511)*8,te)||(te&5)!=5)return false;
                pa=(te&0x000ffffffffff000ULL)+(va&4095);return true;
            }
            if(!word((root&0xfffff000ULL)+((va>>22)&1023)*4,de,4)||(de&5)!=5)return false;
            if(de&128) {pa=(de&0xffc00000ULL)+((de&0x1fe000ULL)<<19)+(va&0x3fffff);return true;}
            if(!word((de&0xfffff000ULL)+((va>>12)&1023)*4,te,4)||(te&5)!=5)return false;
            pa=(te&0xfffff000ULL)+(va&4095);return true;
        }
        u64 current=root;
        for (int level=4;level>=1;--level) {
            const std::array<u64,512>* t;
            if (!table(current,t)) return false;
            u64 e=(*t)[(va>>(12+(level-1)*9))&511];
            if ((e&5)!=5) return false;
            u64 frame=e&0x000ffffffffff000ULL;
            if (level==1 || ((level==2||level==3)&&(e&128))) {
                u64 size=1ULL<<(12+(level-1)*9);
                pa=(frame&~(size-1))+(va&(size-1));return true;
            }
            current=frame;
        }
        return false;
    }
    bool read(u64 va,void* dst,size_t size) {
        if (!dst || !size || va>=0x0000800000000000ULL || size>0x0000800000000000ULL-va) return false;
        auto* out=static_cast<unsigned char*>(dst);
        while (size) {
            u64 pa; if(!translate(va,pa)) return false;
            size_t n=std::min<size_t>(size,4096-(va&4095));
            if(!vm_.physical(pa,out,n))return false;
            va+=n;out+=n;size-=n;
        }
        return true;
    }
    template<class T> bool get(u64 address,T& result) { T temp{};if(!read(address,&temp,sizeof(temp)))return false;result=temp;return true; }
    template<class T> T value(u64 address) { T result{};get(address,result);return result; }
    std::vector<Mapping> mappings() { clear();std::vector<Mapping> out;if(mode_==3)walk(root,4,0,true,out);else walk32(out);return out; }
};
}
