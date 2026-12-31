#include "android_core_input.h"
#include <array>
#include <cassert>
#include <cstdio>
#include <thread>
#include <vector>

namespace {
struct Oracle {
    uint64_t active=0, pressed=0;
    void button(int id,bool down){if(down){active|=uint64_t{1}<<id;pressed|=uint64_t{1}<<id;}else active&=~(uint64_t{1}<<id);}
    void clear(int id,bool edge){active&=~(uint64_t{1}<<id);if(edge)pressed&=~(uint64_t{1}<<id);}
    uint64_t consume(uint64_t mask){uint64_t result=pressed&mask;pressed&=~mask;return result;}
    void reset(){active=pressed=0;}
};
uint64_t rng=0x2df06bda19ab55f3ULL;
uint64_t next(){rng^=rng<<13;rng^=rng>>7;rng^=rng<<17;return rng;}
}
int main()
{
    // Each legacy adapter owns a distinct instance; core remains its own third owner.
    std::array<CoreInput::ButtonMailbox,3> owners;
    std::array<Oracle,3> oracle;
    unsigned count=0;
    for(unsigned i=0;i<500000;++i){
        auto &box=owners[i%owners.size()];auto &ref=oracle[i%owners.size()];
        auto v=next();int id=v&63;uint64_t mask=next();
        switch((v>>8)%8){
        case 0:case 1: box.button(id,true);ref.button(id,true);break;
        case 2: box.button(id,false);ref.button(id,false);break;
        case 3: box.clear(id,false);ref.clear(id,false);break; // RR held only
        case 4: box.clear(id,true);ref.clear(id,true);break; // Ex held+edge
        case 5: assert(box.consumePressed(mask)==ref.consume(mask));break;
        case 6: assert(box.consumePressed()==ref.consume(~uint64_t{0}));break;
        case 7: box.reset();ref.reset();break;
        }
        for(unsigned j=0;j<owners.size();++j)assert(owners[j].held()==oracle[j].active);
        ++count;
    }
    for(unsigned i=0;i<owners.size();++i){assert(owners[i].consumePressed()==oracle[i].pressed);owners[i].reset();}
    // Explicit distinction: a short tapped/released button survives held-only clear.
    owners[0].button(63,true);owners[0].button(63,false);owners[0].clear(63,false);
    assert(!owners[0].held()&&owners[0].consumePressed()==(uint64_t{1}<<63));
    owners[1].button(63,true);owners[1].button(63,false);owners[1].clear(63,true);
    assert(!owners[1].held()&&!owners[1].consumePressed());
    // Invalid IDs never shift by an invalid amount or alter unrelated state.
    owners[2].button(2,true);for(int id:{-1,64,255}){owners[2].button(id,true);owners[2].clear(id,true);}
    assert(owners[2].held()==4&&owners[2].consumePressed()==4);owners[2].reset();
    // All thread operations are disjoint bits in the same mailbox; selective edge
    // consumption cannot steal another thread's pending tap. Each instance isolated.
    std::vector<std::thread> workers;
    for(unsigned o=0;o<owners.size();++o)for(int id=0;id<8;++id)
        workers.emplace_back([&,o,id]{auto &box=owners[o];uint64_t bit=uint64_t{1}<<id;
            for(int j=0;j<4000;++j){box.button(id,true);assert(box.held()&bit);box.button(id,false);assert(!(box.held()&bit));assert(box.consumePressed(bit)==bit);}
            box.button(id,true);});
    for(auto &t:workers)t.join();
    for(auto &box:owners){assert(box.held()==255&&box.consumePressed()==255);box.reset();assert(!box.held()&&!box.consumePressed());}
    // Core wrappers retain separate state from all local instances and masked edges.
    CoreInput::resetButtons();CoreInput::button(17,true);owners[0].button(2,true);
    assert(CoreInput::held()==(uint64_t{1}<<17)&&owners[0].held()==4);
    assert(CoreInput::consumePressed(4)==0&&CoreInput::consumePressed()==(uint64_t{1}<<17));
    assert(owners[0].consumePressed()==4);CoreInput::resetButtons();owners[0].reset();
    printf("ButtonMailbox: %u interleaved differential steps + 96000 concurrent disjoint-bit cycles PASS\n",count);
}
