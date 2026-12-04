#include "../src/cst_story.hpp"
#include "../src/cst_quest_progress.hpp"
#include <cassert>
#include <iostream>

int main(){
    using namespace cst_story;
    Store store;
    auto submit=[&](unsigned id,const char* data){
        std::istringstream input(data);
        return store.submit(id,1,"marsh",input);
    };
    assert(submit(1,"marsh 1 - 2 completed 0 0 22 side 1 0 2")=="OK STORYSCAN");
    assert(submit(2,"marsh 1 - 1 completed 0 0 21")=="OK STORYSCAN");
    Snapshot view;
    assert(parse(store.view(1,2),view));
    auto report=cst_quest::summarize(view);
    assert(report.completed==1&&report.shared_completed==0&&report.rows.size()==1);
    assert(report.rows[0].different==1&&report.rows[0].matched==1);
    assert(submit(2,"marsh 1 - 1 completed 0 0 22")=="OK STORYSCAN");
    assert(parse(store.view(1,2),view));
    assert(cst_quest::summarize(view).shared_completed==1);
    store.remove(2);
    assert(parse(store.view(1,2),view));
    report=cst_quest::summarize(view);
    assert(report.shared_completed==0&&report.rows[0].unavailable==1);
    assert(submit(2,"marsh 0 - 1 completed 0 0 22")=="OK STORYSCAN");
    assert(parse(store.view(1,2),view));
    assert(cst_quest::summarize(view).shared_completed==0);
    std::cout<<"PASS real journal serialization and shared quest convergence\n";
}
