#pragma once
namespace cst_hud_lifecycle {
class Lifetime {
    bool level_open_=false;
public:
    void begin_level(){level_open_=true;}
    void end_level(){level_open_=false;}
    bool allows_frame(bool ready)const{return level_open_&&ready;}
};
inline Lifetime level;
}
