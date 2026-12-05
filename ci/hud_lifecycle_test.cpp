#include "../upstream/src/xrGame/cst_hud_lifecycle.hpp"
#include <iostream>
int main(){
    using cst_hud_lifecycle::Lifetime;
    Lifetime level;
    if(level.allows_frame(true))return 1;
    level.begin_level();
    if(!level.allows_frame(true)||level.allows_frame(false))return 2;
    level.end_level();
    for(int i=0;i<100;++i)
        if(level.allows_frame(true)||level.allows_frame(false))return 3;
    level.end_level();
    level.begin_level();
    if(!level.allows_frame(true)||level.allows_frame(false))return 4;
    std::cout<<"PASS HUD lifetime, stale frames and explicit next level\n";
}
