#pragma once
// Private experiment: one engine, owner thread and real-context generation
// per disposable game process. Same-context surface replacement is permitted.
#include <stdint.h>
using GLProc = void (*)();
using GetProc = void *(*)(const char *);
using LoadGlad = int (*)(GetProc);
struct Binding {
    void *sdl, *egl, *display;
    uint64_t thread, epoch;
    bool valid() const { return sdl && egl && display && thread && epoch; }
    bool operator==(Binding b) const {
        return sdl==b.sdl && egl==b.egl && display==b.display && thread==b.thread && epoch==b.epoch;
    }
};
struct Lease {
    enum Phase { Cold, Loading, Ready, Retired };
    Phase phase=Cold;
    const void *owner=nullptr;
    Binding bound{};
    template<class Platform>
    bool canUse(Platform &p,const void *id) {
        return phase==Ready && owner==id && p.current()==bound;
    }
    template<class Platform>
    bool open(Platform &p,const void *id,LoadGlad load) {
        auto now=p.current();
        if (!id || !load || !now.valid() || phase==Loading || phase==Retired) return false;
        bool first=phase==Cold;
        if (!first && (owner!=id || !(bound==now))) return false;
        if (first && !p.arm(now.epoch)) return false;
        phase=Loading; owner=id; bound=now;
        if (first) p.start();
        if (!(p.current()==bound) || !load(p.resolve()) || !(p.current()==bound)) {
            retire(p);
            return false;
        }
        phase=Ready;
        return true;
    }
    template<class Platform>
    bool close(Platform &p,const void *id) {
        if (phase!=Ready || owner!=id || bound.thread!=p.current().thread) return false;
        retire(p);
        return true;
    }
    template<class Platform> void retire(Platform &p) {
        phase=Retired;
        // A valid, exact owner generation only; never issue GL deletion in a
        // replacement or unbound context.
        if (p.current()==bound) p.stop();
        p.detach();
        if (!p.markRetired(bound.epoch)) p.end("private lease retirement rejected");
        owner=nullptr; bound={};
    }
};
