// Synthetic file-operation tests: all names and bytes are invented.
#include "savestate_atomic.h"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>
#include <vector>
#include <stdexcept>
using namespace Core;
using std::string;
using Files = std::map<string,string>;
constexpr char T[]="slot", P[]="slot.prev", W[]="slot.tmp";
const string OLD="old0", NEW="new1";
struct Fork {int n;};
using Choices=std::vector<int>;
struct FS {
    Files f; bool atomic; Choices choices; size_t cursor=0;
    std::vector<Files> cuts;
    bool explore;
    int pick(int n) {
        if (!explore) return 0;
        if (cursor==choices.size()) throw Fork{n};
        int i=choices.at(cursor++); if(i<0||i>=n) std::abort(); return i;
    }
    void step(){ cuts.push_back(f); }
    SaveStateFileOps ops(){
        SaveStateFileOps o;
        o.atomic_replace=atomic;
        o.exists=[this](auto& k){return f.contains(k);};
        o.remove=[this](auto& k){int v=pick(3); if(!v)f.erase(k);step();return v!=1;};
        o.rename=[this](auto& s,auto& d){int v=pick(2); bool ok=!v&&f.contains(s)&&(atomic||!f.contains(d));if(ok){string value=f.at(s);f.erase(s);f[d]=value;}step();return ok;};
        o.get_size=[this](auto& k)->uint64_t{int v=pick(3);size_t z=f.contains(k)?f.at(k).size():0;step();return v==0?z:v==1?0:z+1;};
        o.write_flush_close=[this](auto& k,std::span<const uint8_t> h,std::span<const uint8_t> p){
            using R=SaveStateFileOps::WriteOutcome;
            if(pick(2)){step();return R::OpenFailed;} f[k].clear(); step();
            for(auto bytes:{h,p}){
                for(auto c:bytes){if(pick(2)){step();return R::WriteFailed;} f[k]+=char(c);step();}
            }
            if(pick(2)){step();return R::WriteFailed;}step(); // flush
            if(pick(2)){step();return R::WriteFailed;}step(); // close
            return R::Ok;
        };
        return o;
    }
};
auto save(FS& fs){std::array<uint8_t,2> h={'n','e'},p={'w','1'};return WriteSaveStateAtomic(T,h,p,fs.ops());}
bool readable(FS& fs,bool required){
    const auto k=ResolveSaveStateReadPath(T,fs.ops());
    return k.empty()?!required:(k!=W&&fs.f.contains(k)&&(fs.f.at(k)==OLD||fs.f.at(k)==NEW));
}
struct Counts{long leaves=0,cuts=0,bad=0,retry=0,ack=0;};
void visit(Files initial,bool mode,bool required,Choices path,Counts& s){
    FS fs{initial,mode,path,0,{},true};fs.step();
    try{
        auto result=save(fs);
        ++s.leaves;
        if(result==SaveStateAtomicResult::Ok&&(!fs.f.contains(T)||fs.f.at(T)!=NEW))++s.ack;
        for(const auto& snapshot:fs.cuts){
            ++s.cuts;FS boot{snapshot,mode,{},0,{},false};
            bool ok=readable(boot,required);RecoverSaveStateFile(T,boot.ops());ok=ok&&readable(boot,required);
            s.bad+=!ok;
            auto res=save(boot);s.retry+=(res!=SaveStateAtomicResult::Ok||boot.f!=Files{{T,NEW}});
        }
    }catch(Fork next){path.push_back(0);for(int i=0;i<next.n;++i){path.back()=i;visit(initial,mode,required,path,s);}}
}
int main(){
    Counts all;
    for(bool mode:{true,false}){
        Counts m;
        for(int target=0;target!=2;++target)for(int prev=0;prev!=2;++prev)for(int tmp=0;tmp!=2;++tmp){
            Files initial;if(target)initial[T]=OLD;if(prev)initial[P]=OLD;if(tmp)initial[W]="partial";
            visit(initial,mode,target||prev,{},m);
        }
        std::printf("%s: terminal=%ld cut/restart=%ld unavailable=%ld retry_failed=%ld false_ok=%ld\n",mode?"atomic":"two-rename",m.leaves,m.cuts,m.bad,m.retry,m.ack);
        all.bad+=m.bad;all.retry+=m.retry;all.ack+=m.ack;
    }
    return (all.bad||all.retry||all.ack)?1:0;
}
