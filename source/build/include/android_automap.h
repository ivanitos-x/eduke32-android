#pragma once

extern "C" void AndroidApplyMapZoom(uint16_t *zoom);
extern "C" void AndroidApplyMapNavigation(int32_t *x, int32_t *y, int32_t *angle, uint16_t zoom);

namespace AndroidAutomap
{
template <typename UserState, typename Player>
void toggle(UserState &state, Player const &player)
{
    state.overhead_on = state.overhead_on ? 0 : 2;
    state.last_overhead = state.overhead_on;
    state.scrollmode = state.overhead_on != 0;
    if (state.scrollmode)
    {
        state.folx = player.opos.x;
        state.foly = player.opos.y;
        state.fola = fix16_to_int(player.oq16ang);
    }
}

template <typename UserState>
void applyNavigation(UserState &state, uint16_t &zoom)
{
    AndroidApplyMapZoom(&zoom);
    AndroidApplyMapNavigation(&state.folx, &state.foly, &state.fola, zoom);
}
}
