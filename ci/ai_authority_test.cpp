#include "../engine/cst_ai_authority.hpp"
#include <cassert>
#include <iostream>
using namespace cst_ai_authority;
int main(){
    const auto first=current();
    assert(valid(first,1250,100));
    assert(!valid(first,1250,1250)&&!valid(first,1250,1251));
    revoke();assert(!valid(first,1250,100));
    assert(valid(current(),1250,100));
    assert(valid(0,1250,100)); // historical local lab still has its time limit
    assert(!valid(0,1250,1250));
    assert(time_valid(32,0xfffffff0u));
    assert(!time_valid(32,33));
    assert(settled(0,0,0,.4f,0,0)&&!settled(0,0,0,1,0,0));
    std::cout<<"PASS revocable AI grants, deadlines, wraparound and settled position\n";
}
