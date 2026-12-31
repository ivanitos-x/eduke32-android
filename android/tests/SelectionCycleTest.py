"""Generate a C++17 differential test from the real Debug323 and staged sources.

Pass upstream weapon.cpp, CMake's nblood-weapon.cpp, pinned gun.cpp and patched
gun.cpp, in that order. Compile stdout with source/build/include on the path.
"""
from pathlib import Path
import subprocess
import sys

root = Path(__file__).resolve().parents[2]
duke = "source/duke3d/src/sector.cpp"
baseline = "0e2e6668eb565ebb0c5603225e233a35bee72d69"
original = subprocess.check_output(["git", "show", baseline + ":" + duke], cwd=root, text=True)
blood, staged, gun, patched = [Path(f).read_text() for f in sys.argv[1:]]
inc = (root/"android/app/jni/nblood_selection.inc").read_text()


def span(src, start, end):
    a = src.index(start)
    return src[a:src.index(end, a)]


print("""
#include <cassert>
#include <initializer_list>
#include <vector>
#include "selection_cycle.h"
std::vector<int> calls;
enum { KNEE_WEAPON, PISTOL_WEAPON, SHOTGUN_WEAPON, CHAINGUN_WEAPON, RPG_WEAPON,
       HANDBOMB_WEAPON, SHRINKER_WEAPON, DEVISTATOR_WEAPON, TRIPBOMB_WEAPON,
       FREEZE_WEAPON, HANDREMOTE_WEAPON, GROW_WEAPON, FLAMETHROWER_WEAPON };
struct DukePlayer_t { int curr_weapon, gotweapon, ammo_amount[13]; };
bool PLUTOPAK, WORLDTOUR, remote;
bool P_CheckDetonatorSpecialCase(DukePlayer_t*, int w) {
    calls.push_back(w);
    return remote && w == HANDBOMB_WEAPON;
}
enum { kWeaponNone, kWeaponPitchfork, kWeaponFlare, kWeaponShotgun, kWeaponTommy,
       kWeaponNapalm, kWeaponTNT, kWeaponSprayCan, kWeaponTesla, kWeaponLifeLeech,
       kWeaponVoodoo, kWeaponProxyTNT, kWeaponRemoteTNT, kWeaponBeast, kWeaponMax };
struct PLAYER { int curWeapon, hasWeapon[14]; };
struct Mode { int at0, at4; } weaponModes[14];
int ammo;
bool CheckAmmo(PLAYER*, int id, int) { calls.push_back(id); return ammo & (1<<id); }
bool checkAmmo2(PLAYER*, int id, int) { calls.push_back(20+id); return ammo & (1<<(id+1)); }
enum { kWeaponSword, kWeaponPistol, kWeaponM60, kWeaponFlamer, kWeaponGrenade,
       kWeaponStaff, kWeaponRing, kWeaponMummified };
struct Local { int bIsFiring, nCurrentWeapon, nAmmo[7]; } PlayerList[1];
struct Info { int bUsesAmmo, nAmmoType; } WeaponInfo[7];
int nLocalPlayer;
unsigned short nPlayerWeapons[1];
void StopFiringWeapon(int) { calls.push_back(-1); }
void SetNewWeapon(int, int id) { calls.push_back(id); }
""")
for name, d, b, g in (("before", original, blood, gun),
                      ("after", (root/duke).read_text(), staged, patched)):
    print("namespace " + name + " {")
    print(span(d, "static int P_CycleWeapon(", "void P_HandleSharedKeys"))
    fn = span(b, "int OrderNext[]", "char WeaponFindLoaded(")
    for line in fn.splitlines():
        print(inc if line.endswith('/nblood_selection.inc"') else line)
    start = "void SelectNextWeapon()" if name == "before" else "static void CycleLocalWeapon("
    # Model the AArch64 register shift for -1 and -3 on the reference path.
    print(span(g, start, "void SelectNewWeapon(").replace("nBits >> nCurrentWeapon", "nBits >> (nCurrentWeapon & 31)"))
    print("}")

print("""
int main() {
    for (int dir : {-1,1}) {
        for (int id=-1; id<=13; ++id)
        for (int flags=0; flags<8; ++flags)
        for (int mask=0; mask<4096; ++mask) {
            PLUTOPAK = flags&1; WORLDTOUR = flags&2; remote = flags&4;
            DukePlayer_t p{id, (mask&1023)|((mask&3072)<<1)};
            for (int j=0; j<13; ++j) p.ammo_amount[j] = (j+flags)%4;
            calls.clear();
            int expected=before::P_CycleWeapon(&p,dir);
            auto trace=calls; calls.clear();
            int actual=after::P_CycleWeapon(&p,dir);
            assert(expected==actual && calls==trace);
        }
        for (int id=0; id<14; ++id)
        for (int mask=0; mask<16384; ++mask) {
            PLAYER p{id};
            ammo=(mask*73)&32767;
            for (int j=0; j<14; ++j) {
                p.hasWeapon[j]=(mask>>j)&1;
                weaponModes[j]={(mask+j)%5,j};
            }
            // The 0 and Beast entry points have no return edge. Ensure a match.
            if (id==0 || id==13) {
                p.hasWeapon[6]=weaponModes[6].at0=1;
                ammo |= 128;
            }
            calls.clear();
            int mode=-1, newMode=-1;
            int expected=before::WeaponFindNext(&p,&mode,dir>0);
            auto trace=calls; calls.clear();
            int actual=after::WeaponFindNext(&p,&newMode,dir>0);
            assert(expected==actual && calls==trace && mode==0 && newMode==0);
        }
        for (int id=-2; id<=7; ++id)
        for (int firing=0; firing<2; ++firing)
        for (int mask=0; mask<256; ++mask)
        for (int a=0; a<128; ++a) {
            PlayerList[0]={firing,id};
            nPlayerWeapons[0]=mask;
            for (int j=0; j<7; ++j) {
                WeaponInfo[j]={j,(j+1)%7};
                PlayerList[0].nAmmo[j]=(a>>j)&1;
            }
            if (id<0 && !(mask&1)) continue; // no return edge without a usable slot
            calls.clear();
            (dir>0 ? before::SelectNextWeapon : before::SelectPreviousWeapon)();
            auto trace=calls; calls.clear();
            (dir>0 ? after::SelectNextWeapon : after::SelectPreviousWeapon)();
            assert(calls==trace);
        }
        // Only the bounded version can finish these no-match entry states.
        PLAYER p{};
        ammo=0;
        for (int id : {0,13}) {
            p.curWeapon=id;
            assert(after::WeaponFindNext(&p,nullptr,dir>0)==kWeaponPitchfork);
        }
        PlayerList[0]={0,-2};
        nPlayerWeapons[0]=0;
        calls.clear();
        (dir>0 ? after::SelectNextWeapon : after::SelectPreviousWeapon)();
        assert(calls.empty());
    }
}
""")
