"""Verify one OPL3/Pitch DSP owner in each packaged APK (not VoiceNode/mixer ABI).
Run with BASELINE_APK CANDIDATE_APK NDK_BIN, independently for Debug and SAF.
Use --baseline-only to characterize the pre-extraction APK.
"""
from argparse import ArgumentParser
from pathlib import Path
from CodecElfOwnershipTest import CORE, CLIENTS, inspect, require

DSP = {
    'OPL3_Generate', 'OPL3_GenerateResampled', 'OPL3_GenerateStream',
    'OPL3_Reset', 'OPL3_WriteReg', 'OPL3_WriteRegBuffered',
    '_Z10PITCH_Initv', '_Z14PITCH_GetScalei',
}
def audio_dsp(symbol):
    return symbol.startswith('OPL3_') or symbol in DSP

def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('baseline', type=Path)
    parser.add_argument('candidate', type=Path)
    parser.add_argument('ndk_tools', type=Path)
    parser.add_argument('--baseline-only', action='store_true')
    args = parser.parse_args()
    old = inspect(args.baseline, args.ndk_tools, audio_dsp)
    require(old[CORE][1] == DSP, 'Baseline core DSP exports changed')
    for client in CLIENTS:
        expected = set() if client in ('main', 'voidsw') else DSP
        require(old[client][1] == expected, f'{client}: unexpected baseline DSP ownership')
    print('Baseline: eight shared DSP exports, three clients still own duplicates')
    if args.baseline_only:
        return
    new = inspect(args.candidate, args.ndk_tools, audio_dsp)
    require(new[CORE][1] == DSP, 'Shared DSP export set changed')
    for client in CLIENTS:
        needed, defined, imported = new[client]
        require('libeduke_core.so' in needed, f'{client}: no shared DSP link')
        require(not defined, f'{client}: duplicate DSP symbols {sorted(defined)}')
        require(imported and imported <= DSP, f'{client}: DSP import set missing or unresolved')
        print(f'{client}: {len(imported)} DSP imports, zero local definitions')
    print('PASS: OPL3 and Pitch belong to the shared core for every game')

if __name__ == '__main__':
    main()
