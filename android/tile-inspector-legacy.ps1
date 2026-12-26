# Reuse one common Build inspector; legacy gameplay units supply only their
# primary camera. Never patch the pinned source or old baseline object files.
function Add-LegacyTileInspector {
    param([Parameter(Mandatory)][string] $Source,
          [Parameter(Mandatory)][ValidateSet('redneck','exhumed')][string] $Game)

    $Source = $Source.Replace([string][char]13,'')
    if ($Source.Contains('AndroidTileInspector::sample(')) { return $Source }
    function Replace-InspectorAnchor([string] $Text,[string] $Old,[string] $New) {
        $Old = $Old.Replace([string][char]13,'')
        $New = $New.Replace([string][char]13,'')
        if (!$Text.Contains($Old) -or $Text.IndexOf($Old) -ne $Text.LastIndexOf($Old)) {
            throw "Missing or ambiguous $Game inspector hook: $Old"
        }
        return $Text.Replace($Old,$New)
    }

    $prefix = @'
#if defined(__ANDROID__) && DIAGNOSTICS
#include "android_tile_inspector.h"
#include "android_probe.h"
#endif
'@
    $Source = $prefix + [Environment]::NewLine + $Source
    if ($Game -eq 'redneck') {
        $Source = Replace-InspectorAnchor $Source @'
void G_DrawRooms(int32_t playerNum, int32_t smoothRatio)
{
    DukePlayer_t *const pPlayer = g_player[playerNum].ps;
'@ @'
void G_DrawRooms(int32_t playerNum, int32_t smoothRatio)
{
    DukePlayer_t *const pPlayer = g_player[playerNum].ps;
#if defined(__ANDROID__) && DIAGNOSTICS
    bool const inspectTile = AndroidProbeEnabled() && (pPlayer->gm & MODE_GAME) &&
        !(pPlayer->gm & (MODE_MENU|MODE_DEMO|MODE_EOL|MODE_TYPE|MODE_RESTART)) &&
        !ud.overhead_on && !ud.show_help && !g_screenCapture && ud.camerasprite < 0 &&
        pPlayer->newowner < 0 && !pPlayer->over_shoulder_on && !ud.pause_on &&
        pPlayer->cursectnum >= 0;
    if (!inspectTile) AndroidTileInspector::clear();
#endif
'@
        $Source = Replace-InspectorAnchor $Source @'
        CAMERA(q16horiz) = fix16_clamp(CAMERA(q16horiz), F16(HORIZ_MIN), F16(HORIZ_MAX));
'@ @'
        CAMERA(q16horiz) = fix16_clamp(CAMERA(q16horiz), F16(HORIZ_MIN), F16(HORIZ_MAX));
#if defined(__ANDROID__) && DIAGNOSTICS
        if (inspectTile && (unsigned)CAMERA(sect) < (unsigned)numsectors)
            AndroidTileInspector::sample(timerGetTicks(), pPlayer->i,
                CAMERA(pos.x), CAMERA(pos.y), CAMERA(pos.z), CAMERA(sect),
                fix16_to_int(CAMERA(q16ang)), fix16_to_float(CAMERA(q16horiz)), 100.f,
                [](int i) {
                    auto const &s = sprite[i];
                    return s.statnum != STAT_EFFECTOR && s.statnum != STAT_LOCATOR &&
                           s.statnum != STAT_ACTIVATOR && s.statnum != STAT_TRANSPORT &&
                           s.statnum != STAT_LIGHT && s.statnum != STAT_DUMMYPLAYER &&
                           s.statnum != STAT_NETALLOC;
                });
        else AndroidTileInspector::clear();
#endif
'@
    } else {
        # Preserve the pinned Exhumed palette shim normally force-included for the original view object.
        $Source = Replace-InspectorAnchor $Source '#include "runlist.h"' ('#include "runlist.h"'+[char]10+'#include "android_palette_compat.h"')
        $Source = Replace-InspectorAnchor $Source @'
void DrawView(int smoothRatio)
{
'@ @'
void DrawView(int smoothRatio)
{
#if defined(__ANDROID__) && DIAGNOSTICS
    extern short bPause;
    bool const inspectTile = AndroidProbeEnabled() && !bInDemo && !bCamera &&
        nSnakeCam < 0 && !nFreeze && nMapMode == 0 && !bPause;
    if (!inspectTile) AndroidTileInspector::clear();
#endif
'@
        $Source = Replace-InspectorAnchor $Source @'
        renderDrawRoomsQ16(nCamerax, nCameray, viewz, nCameraa, nCamerapan, nSector);
'@ @'
#if defined(__ANDROID__) && DIAGNOSTICS
        if (inspectTile && (unsigned)nSector < (unsigned)numsectors)
            AndroidTileInspector::sample(timerGetTicks(), nPlayerSprite,
                nCamerax, nCameray, viewz, nSector, fix16_to_int(nCameraa),
                fix16_to_float(nCamerapan), 100.f,
                [](int i) { return i != nDoppleSprite[nLocalPlayer]; });
        else AndroidTileInspector::clear();
#endif
        renderDrawRoomsQ16(nCamerax, nCameray, viewz, nCameraa, nCamerapan, nSector);
'@
    }
    return $Source
}
