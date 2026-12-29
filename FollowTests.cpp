#include "Follow.h"
#include <cassert>
#include <cstdio>
int main(){
    using C=follow::Cycle;
    C c;
    for(int i=0;i<10;i++)assert(c.step(0,true)==C::Wait);
    assert(c.step(1,true)==C::Wait);
    assert(c.step(1,false)==C::Wait);
    assert(c.step(0,false)==C::Wait);
    assert(c.step(0,false)==C::Wait);
    assert(c.step(1,false)==C::Launch);
    for(int i=0;i<100;i++)assert(c.step(1,true)==C::Wait);
    assert(c.step(0,true)==C::Wait);
    assert(c.step(-1,true)==C::Wait);
    assert(c.step(0,true)==C::Wait);
    assert(c.step(1,true)==C::Wait);
    assert(c.step(0,true)==C::Wait);
    assert(c.step(0,true)==C::Close);
    assert(c.step(1,false)==C::Launch);
    puts("follow tests passed");
}
