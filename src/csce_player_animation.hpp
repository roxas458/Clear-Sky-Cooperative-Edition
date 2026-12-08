#pragma once
#include <array>
#include <cmath>
namespace csce_player_anim {
enum class Gait { idle, walk, run, sprint, crouch_idle, crouch_walk };
// Classify the rendered path, not packet arrival or unbuffered coordinates.
// A short hold prevents tiny duplicate samples from restarting locomotion.
class Movement {
    bool initialized_=false, moving_=false;
    double time_=0, last_progress_=0;
    float x_=0,z_=0;
    Gait last_=Gait::idle;
public:
    void clear(){*this=Movement{};}
    Gait update(unsigned motion,float x,float z,double now){
        if(!std::isfinite(x)||!std::isfinite(z)||!std::isfinite(now))return last_;
        if(initialized_&&now<=time_)return last_;
        if(!initialized_||now-time_>.35){
            initialized_=true;moving_=motion>=1&&motion<=3;
            x_=x;z_=z;last_progress_=now;
        }else{
            const float dx=x-x_,dz=z-z_;
            const float d2=dx*dx+dz*dz;
            if(d2>25.f){ // discontinuity: do not infer a running stride
                moving_=motion>=1&&motion<=3;last_progress_=now;x_=x;z_=z;
            }else if(d2>=.000004f){
                moving_=true;last_progress_=now;x_=x;z_=z;
            }else if(now-last_progress_>=.18){moving_=false;x_=x;z_=z;}
        }
        time_=now;
        if(motion==4)last_=moving_?Gait::crouch_walk:Gait::crouch_idle;
        else if(!moving_)last_=Gait::idle;
        else if(motion==3)last_=Gait::sprint;
        else if(motion==2)last_=Gait::run;
        else if(motion==1)last_=Gait::walk;
        else if(last_!=Gait::walk&&last_!=Gait::run&&last_!=Gait::sprint)last_=Gait::walk;
        return last_;
    }
};
enum class Cycle { idle, walk, run, sprint, crouch_idle, crouch_walk, jump, air, landing, climb_idle, climb_move };
inline Cycle select(Gait gait,unsigned grounding,unsigned motion){
    switch(grounding){
        case 2:return Cycle::jump;
        case 3:case 6:return Cycle::air;
        case 4:return Cycle::landing;
        case 5:return motion?Cycle::climb_move:Cycle::climb_idle;
        default:break;
    }
    switch(gait){
        case Gait::walk:return Cycle::walk;
        case Gait::run:return Cycle::run;
        case Gait::sprint:return Cycle::sprint;
        case Gait::crouch_idle:return Cycle::crouch_idle;
        case Gait::crouch_walk:return Cycle::crouch_walk;
        default:return Cycle::idle;
    }
}
using Names=std::array<const char*,4>;
inline Names candidates(Cycle c){
    switch(c){
        case Cycle::walk:return {"norm_walk_fwd_0","norm_run_fwd_0",nullptr,nullptr};
        case Cycle::run:return {"norm_run_fwd_0","norm_walk_fwd_0",nullptr,nullptr};
        case Cycle::sprint:return {"norm_escape_00","norm_run_fwd_0","norm_walk_fwd_0",nullptr};
        case Cycle::crouch_idle:return {"cr_idle_0","cr_idle_1",nullptr,nullptr};
        case Cycle::crouch_walk:return {"cr_walk_fwd_0","cr_run_fwd_0","cr_fwd_0","cr_idle_0"};
        case Cycle::jump:return {"norm_jump_begin","norm_jump_idle",nullptr,nullptr};
        case Cycle::air:return {"norm_jump_idle",nullptr,nullptr,nullptr};
        case Cycle::landing:return {"norm_jump_end",nullptr,nullptr,nullptr};
        case Cycle::climb_idle:return {"cl_idle_1","cl_idle_0",nullptr,nullptr};
        case Cycle::climb_move:return {"cl_run_fwd_0","cl_walk_fwd_0","cl_idle_1",nullptr};
        default:return {"norm_idle_0","norm_idle_1",nullptr,nullptr};
    }
}
}
