#include "../src/csce_profile_consumers.hpp"
#include <cassert>
#include <iostream>

using namespace csce_consumers;
int main(){
    const std::string normal="C:\\Game\\normal\\savedgames\\";
    const std::string host="C:\\Game\\cst_profiles\\lan_host\\savedgames\\";
    const std::string guest="C:\\Game\\cst_profiles\\lan_guest\\savedgames\\";
    SaveOwner save;
    std::string last="common_save";
    assert(save.reconcile(normal,last)&&last.empty());
    last="common_save";
    assert(save.remember(normal));
    assert(save.reconcile("c:/game/normal/savedgames",last)&&last=="common_save");
    // Same filename in another profile must not be interpreted as Continue.
    assert(save.reconcile(host,last)&&last.empty());
    last="common_save";
    assert(save.remember(host)&&save.matches(host));
    assert(save.reconcile(guest,last)&&last.empty());
    assert(save.reconcile(normal,last)&&last.empty());
    last="another";
    assert(save.remember(normal));
    assert(!save.reconcile("",last)&&last.empty()&&!save.matches(normal));
    SettingsOwner settings;
    assert(!settings.captured()&&!settings.matches(normal));
    assert(settings.capture(normal)&&settings.captured());
    assert(settings.matches("c:/game/normal/savedgames"));
    assert(!settings.capture(host)&&!settings.matches(host)&&settings.matches(normal));
    SettingsOwner failed;
    assert(!failed.capture("")&&failed.captured());
    assert(!failed.capture(normal));
    assert(log_matches("C:\\Game\\normal\\logs\\","c:/game/normal/logs/xray.log"));
    assert(!log_matches("C:\\Game\\normal\\logs\\","c:/game/normal/logs_old/xray.log"));
    assert(!log_matches("C:\\Game\\normal\\logs\\","c:/game/normal/logs/sub/xray.log"));
    assert(!log_matches("","xray.log"));
    std::cout<<"PASS profile consumers: save identity, settings ownership and log path comparison\n";
}
