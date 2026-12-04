#include "../upstream/src/xrGame/cst_zone_mailbox.hpp"
#include <iostream>

int main(){
    using namespace cst_zone;
    Mailbox box;
    Snapshot snap;
    snap.owner=1;snap.revision=7;snap.census.scope="marsh";
    const auto now=Clock::now();
    const auto before=now-std::chrono::seconds(1);
    const auto future=now+std::chrono::minutes(1);
    // An expired mutating request is never issued.
    box.configure(1,"marsh",true,snap,true,before);
    if(box.request().role)return 1;
    // A read-only capture does not require a live mutation deadline.
    box.configure(1,"marsh",false,snap,false,before);
    auto read=box.request();
    if(read.role!=1||read.reconcile||!box.still_current(read))return 2;
    box.configure(1,"marsh",true,snap,true,future);
    auto r=box.request();
    if(r.role!=1||!r.reconcile||!r.entities||!box.still_current(r))return 3;
    // Deterministically represent an expired in-flight request without sleep.
    auto expired=r;expired.authority_deadline=before;
    box.configure(1,"marsh",true,snap,true,future);
    if(box.still_current(expired)||!box.still_current(r))return 4;
    // A newer census, map or authority invalidates prior work.
    ++snap.revision;box.configure(1,"marsh",true,snap,true,future);
    if(box.still_current(r))return 5;
    box.reset();
    if(box.still_current(r)||box.request().role)return 6;
    std::cout<<"PASS A-Life mailbox deadline, read-only capture and revision invalidation\n";
}
