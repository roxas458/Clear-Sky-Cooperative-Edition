#ifndef CST_FINITE_REPLAY_HPP_INCLUDED
#define CST_FINITE_REPLAY_HPP_INCLUDED
#include <string>
namespace cst_rest_animation {
inline constexpr unsigned unknown_phase=1000;
// A single regressed phase is not proof of a new finite occurrence.
// Calls must come from distinct accepted host observations.
class FiniteReplay {
    std::string name_;
    unsigned phase_=unknown_phase, pending_=unknown_phase;
    bool complete_=false;
public:
    void clear(){name_.clear();phase_=pending_=unknown_phase;complete_=false;}
    bool observe(const std::string& name,unsigned phase,bool finite){
        if(!finite){clear();return false;}
        if(phase>=unknown_phase)return false;
        if(name_!=name){
            name_=name;phase_=phase;pending_=unknown_phase;complete_=false;
            return true;
        }
        if(phase_>=750&&phase_<unknown_phase&&phase<=250){
            if(pending_<unknown_phase&&phase>pending_){
                phase_=phase;pending_=unknown_phase;complete_=false;
                return true;
            }
            pending_=phase;return false;
        }
        // A return to the previous phase range cancels the tentative wrap.
        pending_=unknown_phase;
        if(phase_==unknown_phase||phase>phase_)phase_=phase;
        return false;
    }
    void finish(){if(!name_.empty())complete_=true;}
    bool blocked()const{return complete_;}
};
}
#endif
