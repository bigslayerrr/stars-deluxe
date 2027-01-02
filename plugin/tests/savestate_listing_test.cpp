#include "savestate_atomic.h"
#include <array>
#include <cstdio>
#include <string>
#include <vector>
#include <algorithm>
using namespace Core;
using std::string;
// Four coherent namespace snapshots for a two-rename replacement:
//    0 target=old; 1 prev=old; 2 target=new,prev=old; 3 target=new.
// A read observes monotonically advancing phases; repeated probes may be in one phase.
static bool present(const string& key,int p){
    return key=="s" ? p!=1 : key=="s.prev"&&(p==1||p==2);
}
struct Counts {int complete=0,false_empty=0,expired=0,invalid=0;};
struct More {};
void run(std::vector<int> prefix,Counts& n){
    size_t at=0;
    auto phase=[&](){if(at==prefix.size()) throw More{};return prefix.at(at++);};
    SaveStateFileOps ops{};
    ops.exists=[&](const string& k){return present(k,phase());};
    try {
        const string path=ResolveSaveStateReadPath("s",ops);
        const int p=phase(); // hypothetical open, can follow a later rename
        ++n.complete;
        if(path.empty())++n.false_empty;
        else if(path!="s" && path!="s.prev")++n.invalid;
        else if(!present(path,p))++n.expired;
    } catch(More){
        for(int i=(prefix.empty()?0:prefix.back());i<4;i++){auto next=prefix;next.push_back(i);run(next,n);}
    }
}
int main(){
    Counts n;run({},n);
    std::printf("schedules=%d false_empty=%d path_expired_before_open=%d invalid_paths=%d\n",n.complete,n.false_empty,n.expired,n.invalid);
    SaveStateFileOps missing; missing.exists=[](const string&){return false;};
    return n.false_empty||n.invalid||!ResolveSaveStateReadPath("s",missing).empty();
}
