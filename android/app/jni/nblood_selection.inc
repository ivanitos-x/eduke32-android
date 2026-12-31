    // Each table maps a native ID to its successor. The entry points for
    // kWeaponNone and kWeaponBeast are not inverse permutations.
    auto const *order = bDir ? OrderNext : OrderPrev;
    int weapon = selection_cycle::find(pPlayer->curWeapon, kWeaponMax,
        [order](int id) { return order[id]; },
        [pPlayer](int id) {
            if (!weaponModes[id].at0 || !pPlayer->hasWeapon[id]) return false;
            int const ammo = weaponModes[id].at4;
            return (id == kWeaponLifeLeech ? CheckAmmo(pPlayer, ammo, 1)
                                           : checkAmmo2(pPlayer, ammo, 1)) != 0;
        });
    if (weapon == selection_cycle::none) weapon = pPlayer->curWeapon;
