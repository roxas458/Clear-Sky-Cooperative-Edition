#include "../src/csce_profile_switch.hpp"
#include <cassert>
#include <iostream>
#include <stdexcept>

using namespace csce_profile;
struct Fixture {
    Paths paths;
    bool quiet=true,locks=true,enabled=true,refresh_ok=true,restore_ok=true;
    int fail=-1,writes=0,restores=0;
    int throw_on=-1;
    bool throw_refresh=false,throw_restore=false;
    bool quiescent()const{return quiet;}
    bool owns_both()const{return locks;}
    bool supported()const{return enabled;}
    Paths snapshot()const{return paths;}
    bool assign(Alias alias,const std::string& path){
        ++writes;
        paths[static_cast<std::size_t>(alias)]=path;
        if(static_cast<int>(alias)==throw_on)throw std::runtime_error("assign");
        return static_cast<int>(alias)!=fail;
    }
    bool refresh(){if(throw_refresh)throw std::runtime_error("refresh");return refresh_ok;}
    bool restore(const Paths& source){
        ++restores;if(throw_restore)throw std::runtime_error("restore");if(!restore_ok)return false;
        paths=source;return true;
    }
};
int main(){
    const auto normal=expected("c:/game/normal");
    const auto host=expected("c:/game/cst_profiles/lan_host");
    const auto guest=expected("c:/game/cst_profiles/lan_guest");
    Fixture io{normal};
    assert(transition(io,normal,host)==Result::Switched&&io.paths==host&&io.writes==4);
    assert(transition(io,host,guest)==Result::Switched&&io.paths==guest);
    assert(transition(io,guest,normal)==Result::Switched&&io.paths==normal);
    assert(transition(io,normal,normal)==Result::AlreadyCurrent);
    const auto before=io.writes;
    io.quiet=false;
    assert(transition(io,normal,host)==Result::Busy);
    io.quiet=true;io.locks=false;
    assert(transition(io,normal,host)==Result::Busy);
    io.locks=true;io.enabled=false;
    assert(transition(io,normal,host)==Result::Unsupported&&io.writes==before);
    io.enabled=true;
    assert(transition(io,normal,expected(normal[0]+"/child"))==Result::Invalid);
    auto wrong=host;wrong[1]=normal[1];
    assert(transition(io,normal,wrong)==Result::Invalid);
    for(int failure=0;failure<4;++failure){
        io.fail=failure;
        assert(transition(io,normal,host)==Result::ApplyFailed&&io.paths==normal);
    }
    io.fail=-1;io.refresh_ok=false;
    assert(transition(io,normal,host)==Result::ApplyFailed&&io.paths==normal);
    io.restore_ok=false;
    assert(transition(io,normal,host)==Result::RollbackFailed);

    Fixture thrown{normal};
    for(int failure=0;failure<4;++failure){
        thrown.throw_on=failure;
        assert(transition(thrown,normal,host)==Result::ApplyFailed&&thrown.paths==normal);
    }
    thrown.throw_on=-1;thrown.throw_refresh=true;
    assert(transition(thrown,normal,host)==Result::ApplyFailed&&thrown.paths==normal);
    thrown.throw_restore=true;
    assert(transition(thrown,normal,host)==Result::RollbackFailed);

    TransitionReadiness readiness{true,true,true,true,true,true,true,true};
    SessionTransition session;
    Fixture session_io{normal};
    for(int missing=0;missing<8;++missing){
        auto blocked=readiness;
        bool* flags[]={&blocked.no_level,&blocked.main_thread,&blocked.both_locks,&blocked.file_jobs_idle,
            &blocked.save_cache_ready,&blocked.settings_ready,&blocked.log_ready,&blocked.network_idle};
        *flags[missing]=false;
        assert(session.run(session_io,normal,host,blocked)==Result::Busy&&session_io.writes==0);
    }
    assert(session.run(session_io,normal,host,readiness)==Result::Switched);
    assert(session.run(session_io,host,guest,readiness)==Result::Switched);
    assert(session.run(session_io,guest,normal,readiness)==Result::Switched);
    session_io.fail=2;
    assert(session.run(session_io,normal,host,readiness)==Result::ApplyFailed&&!session.recovery_required());
    assert(session_io.paths==normal);
    session_io.restore_ok=false;
    assert(session.run(session_io,normal,host,readiness)==Result::RollbackFailed&&session.recovery_required());
    const auto failed_writes=session_io.writes;
    assert(session.run(session_io,normal,guest,readiness)==Result::RecoveryRequired&&session_io.writes==failed_writes);

    const std::string root="$app_data_root$ = true| false| $fs_root$| cst_profiles\\lan_host\\\r\n";
    const std::string saves="$game_saves$ = true| false| $app_data_root$| savedgames\\\r\n";
    const std::string logs="$logs$ = true| false| $app_data_root$| logs\\\r\n";
    const std::string shots="$screenshots$ = true| false| $app_data_root$| screenshots\\\r\n";
    const auto ltx=root+saves+logs+shots;
    assert(isolated_ltx(ltx,Role::LanHost));
    assert(!isolated_ltx(ltx,Role::LanGuest));
    assert(!isolated_ltx(ltx,Role::Normal));
    assert(!isolated_ltx(ltx+saves,Role::LanHost));
    assert(!isolated_ltx(root+logs+shots,Role::LanHost));
    assert(!isolated_ltx(saves+root+logs+shots,Role::LanHost));
    assert(!isolated_ltx(root+"$game_saves$ = true| false| $fs_root$| original\\savedgames\\\n"+logs+shots,Role::LanHost));
    assert(!isolated_ltx(root+"$game_saves$ = true| false| $app_data_root$| ../savedgames\\\n"+logs+shots,Role::LanHost));
    std::cout<<"PASS profile alias contract, transaction rollback and layout validation\n";
}
