# Rebuild only pinned legacy scan consumers in a caller-owned stage.
function Get-KeyboardSourceSha([string] $Path) {
    $hash=[Security.Cryptography.SHA256]::Create()
    try { return [BitConverter]::ToString($hash.ComputeHash([IO.File]::ReadAllBytes($Path))).Replace('-','').ToLowerInvariant() }
    finally { $hash.Dispose() }
}
function Get-LegacyKeyboardSource {
    param([string] $Reference, [ValidateSet('redneck','exhumed')][string] $Game,
          [ValidateSet('config','osdcmds')][string] $Unit)
    $folder = if ($Game -eq 'redneck') { 'rr' } else { 'exhumed' }
    $header = Join-Path $Reference 'mact/include/keyboard.h'
    if ((Get-KeyboardSourceSha $header) -ne '4e2a4e6669314fa8694d65ffda02d8751ee6ba5d895490c9652ed95cf0e826a7') {
        throw 'Revalidate legacy keyboard header before sharing scan codes'
    }
    $file = Join-Path $Reference "$folder/src/$Unit.cpp"
    $pins=@{
        'redneck-config'='1b1ed4a9d364449bef59852d16b46162b1d1912648f8ce314a587780aaa0a1a2'
        'redneck-osdcmds'='7a8005e89de8f2097dda08a4f4c8d2627f6319467e932fbf3d34892fabbb3476'
        'exhumed-config'='e57ee3be880655a0ff470c9c6ad2d0c5e80b4cdeb589cc9cd60d4f5154368e12'
        'exhumed-osdcmds'='a073a7a874ef399c513fe737314a8377aab92eeec58eb954aa4fa78e554b367e'
    }
    if ((Get-KeyboardSourceSha $file) -ne $pins["$Game-$Unit"]) {
        throw "Revalidate legacy $Game $Unit before sharing scan codes"
    }
    $s=[IO.File]::ReadAllText($file)
    if ($Unit -eq 'config') {
        $s=$s.Replace('for (; sctokeylut[match].key; match++)','for (; match < ARRAY_SSIZE(sctokeylut); ++match)')
        $s=$s.Replace('sctokeylut[match].key ? sctokeylut[match].key : "<?>"','match < ARRAY_SSIZE(sctokeylut) ? sctokeylut[match].key : "<?>"')
    } elseif ($Game -eq 'redneck') {
        $s=$s.Replace('for (int i=0; sctokeylut[i].key; i++)','for (int i=0; i < ARRAY_SSIZE(sctokeylut); i++)')
    }
    return $s
}
