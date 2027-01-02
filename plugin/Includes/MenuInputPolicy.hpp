#pragma once
#include <cstdint>
namespace OneScreen {
class MenuStickGate {
    int direction=0;bool wait=false;
    static constexpr int Enter=55,Leave=40;
    static bool neutral(int x,int y){return x>=-Leave&&x<=Leave&&y>=-Leave&&y<=Leave;}
public:
    // Direction across the UI: 1 up, 2 down, 3 left, 4 right; 0 is neutral.
    // Suppress a drift at 30% of an approximately 156-unit stick.
    void Begin(int x,int y){direction=0;wait=!neutral(x,y);}
    int Step(int x,int y,bool dpad){
        if(wait){if(neutral(x,y))wait=false;return direction=0;}
        if(dpad)return direction=0;
        if((direction==1&&y>Leave)||(direction==2&&y< -Leave)||
           (direction==3&&x< -Leave)||(direction==4&&x>Leave))return direction;
        int ax=x<0?-x:x,ay=y<0?-y:y;
        if(ax<Enter&&ay<Enter)return direction=0;
        if(ay>=ax)return direction=y>0?1:2;
        return direction=x<0?3:4;
    }
};
class MenuEntryKeys {
    uint32_t blocked=0;
public:
    void Begin(uint32_t held,uint32_t pressed){blocked=held|pressed;}
    uint32_t Filter(uint32_t held,uint32_t pressed){
        blocked&=(held|pressed);
        return pressed&~blocked;
    }
};
}
