"""Replay exact existing Redneck/Exhumed music sources before common header rebuilds."""
from pathlib import Path
import hashlib
from legacy_menu_source import replay_patches,normalized,patch_order

PINS={
 'redneck':('rr','sounds.cpp','rebuild-rednukem-menus.ps1',
            'fbd5d4842ba809098266caf0ea899822b30344bd7f8915eeef47a48d1f77812e',
            '049c816a7d235d08d72e32ccb593bb5ab3ee4715ab1a23dbf3c738a05c23a11d'),
 'exhumed':('exhumed','cd.cpp','rebuild-exhumed-menu.ps1',
            'd1b75fadcdb5635ea087fbe1076ceb361ca05a410fcc1e68dbbf8d290ca79398',
            '47fe63b5ba45c5246639fa50520adb7bc6a213b89456e66532bd39620e182d95'),
}
sha=lambda b:hashlib.sha256(b).hexdigest()
def legacy_music_source(reference,game,android=None):
    folder,name,script,origin,expected=PINS[game]
    android=Path(android) if android is not None else Path(__file__).resolve().parent
    contents=normalized((Path(reference)/folder/'src'/name).read_bytes())
    if sha(contents)!=origin:raise ValueError('Revalidate pinned '+game+' music origin')
    patches=patch_order(android,script)
    if game=='redneck':patches+=['rednukem-menu-music.patch']
    result=replay_patches(contents,folder,name,android,patches)
    if sha(result)!=expected:raise ValueError('Revalidate exact '+game+' archived music source')
    return result
