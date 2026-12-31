# Ordinary links consume the pinned response. SAF consumes the resulting ordinary link.
function Use-SharedCoreUnits {
    param([string] $Link, [string] $CoreLibrary, [string] $Commands, [string] $Stage, [switch] $Saf)
    if (!(Test-Path -LiteralPath $CoreLibrary -PathType Leaf)) { throw 'Build the shared Android core library first.' }
    $core = '"' + $CoreLibrary.Replace('\','/') + '"'
    $old = [regex]::Matches($Link, '"[^"\r\n]+[\\/]libeduke_core\.so"')
    if ($old.Count -ne [int]$Saf.IsPresent -or [regex]::Matches($Link, 'libeduke_core\.so').Count -ne $old.Count) { throw "Unexpected eduke_core count: $($old.Count)" }
    foreach ($unit in 'colmatch','tilepacker') {
        $localObjects = [regex]::Matches($Link, ('"[^"\r\n]+[\\/]' + $unit + '\.cpp\.o"'))
        $adapterObjects = [regex]::Matches($Link, ('"[^"\r\n]+[\\/]' + $unit + '_adapter\.cpp\.o"'))
        if ($localObjects.Count -ne [int](!$Saf) -or $adapterObjects.Count -ne [int]$Saf.IsPresent -or
            [regex]::Matches($Link, ($unit + '(?:_adapter)?\.cpp\.o')).Count -ne 1) { throw "Expected one $unit implementation" }
        $adapterPath = Join-Path (Split-Path $Commands) "CMakeFiles/eduke_${unit}_adapter.dir/${unit}_adapter.cpp.o"
        if (!(Test-Path -LiteralPath $adapterPath -PathType Leaf)) { throw "Build the $unit adapter first." }
        $priorObject = if ($Saf) { $adapterObjects[0].Value } else { $localObjects[0].Value }
        $Link = $Link.Replace($priorObject, '"' + $adapterPath.Replace('\','/') + '"')
    }
    foreach ($unit in 'crc32.cpp.o','fix16.cpp.o','lz4.c.o','xxhash.c.o','miniz.c.o','miniz_tdef.c.o','miniz_tinfl.c.o','sjson.cpp.o','opl3.cpp.o','pitch.cpp.o','mix.cpp.o','mixst.cpp.o','md4.cpp.o') {
        $pattern = [regex]::Escape($unit)
        $objects = [regex]::Matches($Link, '"[^"\r\n]+[\\/]' + $pattern + '"')
        if ($objects.Count -ne [int](!$Saf) -or [regex]::Matches($Link, $pattern).Count -ne $objects.Count) { throw "Unexpected $unit object count: $($objects.Count)" }
        if (!$Saf) { $Link = $Link.Replace($objects[0].Value, '') }
    }
    # The original font objects are separate complete filenames (textfont is
    # a suffix of smalltextfont). SAF may consume an already-upgraded ordinary
    # link or the previous ordinary baseline, but never a mixed/duplicate pair.
    $fontObjects = @()
    foreach ($unit in 'textfont.cpp.o','smalltextfont.cpp.o') {
        $pattern = [regex]::Escape($unit)
        $objects = [regex]::Matches($Link, '"[^"\r\n]+[\\/]' + $pattern + '"')
        if ($objects.Count -gt 1 -or [regex]::Matches($Link, '[\\/]' + $pattern + '"').Count -ne $objects.Count) {
            throw "Unexpected $unit object count: $($objects.Count)"
        }
        if ($objects.Count -eq 1) { $fontObjects += $objects[0].Value }
    }
    if ($fontObjects.Count -eq 1 -or (!$Saf -and $fontObjects.Count -ne 2)) {
        throw 'Expected one complete built-in bitmap font object pair'
    }
    foreach ($fontObject in $fontObjects) { $Link = $Link.Replace($fontObject, '') }
    # Retain each driver's local device and Android chunk size, without demo capture.
    $driver = [regex]::Matches($Link, '"[^"\r\n]+[\\/](driver_sdl\.cpp|legacy-driver_sdl)\.o"')
    if ($driver.Count -ne 1) { throw 'Missing or duplicate legacy SDL audio driver.' }
    $audio = Get-CurrentAdapterObject -Commands $Commands -Stage $Stage -Unit 'driver_sdl'
    $Link = $Link.Replace($driver[0].Value, '"' + $audio.Replace('\','/') + '"')
    # Keep their original mixer globals but use the current cold pan generator.
    $mixer = [regex]::Matches($Link, '"[^"\r\n]+[\\/](multivoc\.cpp|legacy-multivoc\.cpp)\.o"')
    if ($mixer.Count -ne 1) { throw 'Missing or duplicate legacy mixer.' }
    $mixObj = Get-CurrentAdapterObject -Commands $Commands -Stage $Stage -Unit 'multivoc'
    $Link = $Link.Replace($mixer[0].Value, '"' + $mixObj.Replace('\','/') + '"')
    # These two legacy clients use Duke's VoiceNode layout and local mixer globals.
    $dir = Join-Path (Split-Path $Commands) 'CMakeFiles/eduke_core.dir'
    $adapter = @(Get-ChildItem -LiteralPath $dir -Recurse -File -Filter 'pcm_adapter.cpp.o')
    if ($adapter.Count -ne 1) { throw 'Build exactly one Duke PCM adapter first.' }
    $object = '"' + $adapter[0].FullName.Replace('\','/') + '"'
    $prior = [regex]::Matches($Link, '"[^"\r\n]+[\\/]pcm_adapter\.cpp\.o"')
    if ($prior.Count -ne [int]$Saf.IsPresent -or [regex]::Matches($Link,'pcm_adapter\.cpp\.o').Count -ne $prior.Count) {
        throw 'Missing or duplicate PCM adapter'
    }
    # Ordinary links add one adapter each. SAF replaces all three in the ordinary response.
    # All three ImGui units must use the current core geometry ABI.
    $fontRoot = Join-Path (Split-Path $Commands) 'CMakeFiles/main.dir'
    foreach ($unit in 'imgui_draw.cpp.o','imgui.cpp.o','imgui_widgets.cpp.o') {
        $draw = @(Get-ChildItem -LiteralPath $fontRoot -Recurse -File -Filter $unit)
        $pattern = [regex]::Escape($unit)
        $drawPrior = [regex]::Matches($Link, ('"[^"\r\n]+[\\/]' + $pattern + '"'))
        if ($draw.Count -ne 1 -or $drawPrior.Count -ne 1 -or [regex]::Matches($Link, $pattern).Count -ne 1) {
            throw "Expected exactly one current ImGui object for $unit."
        }
        $Link = $Link.Replace($drawPrior[0].Value, '"' + $draw[0].FullName.Replace('\','/') + '"')
    }
    foreach ($adapter in 'core_miniz_adapter.c.o','core_sjson_adapter.cpp.o','core_stbtt_adapter.cpp.o','core_md4_adapter.cpp.o') {
        $matchesFound = @(Get-ChildItem -LiteralPath (Join-Path (Split-Path $Commands) 'CMakeFiles/main.dir') -Recurse -File -Filter $adapter)
        if ($matchesFound.Count -ne 1) { throw "Build exactly one $adapter first." }
        $replacement = '"' + $matchesFound[0].FullName.Replace('\','/') + '"'
        $pattern = [regex]::Escape($adapter)
        $previous = [regex]::Matches($Link, '"[^"\r\n]+[\\/]' + $pattern + '"')
        if ($previous.Count -ne [int]$Saf.IsPresent -or [regex]::Matches($Link,$pattern).Count -ne $previous.Count) {
            throw "Unexpected $adapter count: $($previous.Count)"
        }
        if ($Saf) { $Link = $Link.Replace($previous[0].Value, $replacement) }
        else { $Link += [Environment]::NewLine + $replacement }
    }
    if ($Saf) { return $Link.Replace($prior[0].Value, $object).Replace($old[0].Value, $core) }
    $Link += [Environment]::NewLine + $object
    return $Link + [Environment]::NewLine + $core
}

# Shared ARM64 renderer for the two prelinked game adapters.
function Use-CurrentPolymer {
    param([string] $Link, [string] $Commands)
    $objectRoot = Join-Path (Split-Path $Commands) 'CMakeFiles/main.dir'
    $objects = @(Get-ChildItem -LiteralPath $objectRoot -Recurse -File -Filter 'polymer.cpp.o')
    if ($objects.Count -ne 1) { throw 'Build the current Android main target before relinking.' }
    $current = '"' + $objects[0].FullName.Replace('\', '/') + '"'
    $old = [regex]::Matches($Link, '"[^"]+/(?:combined-polymer-sky\.o|polymer\.cpp\.o)"')
    if ($old.Count -ne 1) { throw 'Expected a single Polymer object in the game link response.' }
    $Link = $Link.Replace($old[0].Value, $current)
    # Prelinked adapters must use the same surface handling and cache reader.
    foreach ($unit in 'engine', 'clip', 'sdlayer', 'softsurface', 'animlib', 'pragmas', 'scriptfile', 'texcache', 'voxmodel', 'kplib', 'baselayer', 'glbuild', 'polymost', 'mdsprite', 'formats', 'driver_sf2', 'midi', 'vorbis', 'xa', 'keyboard') {
        $object = @(Get-ChildItem -LiteralPath $objectRoot -Recurse -File -Filter "$unit.cpp.o")
        $match = [regex]::Matches($Link, '"[^"]+/' + $unit + '\.cpp\.o"')
        if ($match.Count -ne 1 -or $object.Count -ne 1) { throw "Missing or ambiguous $unit object" }
        $Link = $Link.Replace($match[0].Value, '"' + $object[0].FullName.Replace('\','/') + '"')
    }
    return $Link + [Environment]::NewLine + '-lEGL'
}

# The prelinked Redneck and Exhumed engines share the Android bootstrap but
# do not implement Duke's interactive demo JNI entry points.
function Get-CurrentAdapterObject {
    param([string] $Commands, [string] $Stage, [ValidateSet('main','driver_sdl','multivoc')][string] $Unit)
    $audio = $Unit -eq 'driver_sdl'
    $mixer = $Unit -eq 'multivoc'
    $source = if ($audio) { '/source/audiolib/src/driver_sdl.cpp' } elseif ($mixer) { '/source/audiolib/src/multivoc.cpp' } else { '/android/app/jni/main.cpp' }
    $db=Get-Content -LiteralPath $Commands -Raw | ConvertFrom-Json
    $row=@($db | Where-Object { $_.file.Replace('\','/').EndsWith($source) -and $_.command -match 'CMakeFiles[\\/]main\.dir[\\/]' })
    if($row.Count -ne 1){throw "Expected one main compile command for $source"}
    $argsList=@([regex]::Matches($row[0].command, '(?:[^\s"]+|"[^"]*")+') |
        ForEach-Object { $_.Value.Replace('"','') })
    $compiler=$argsList[0]
    $flags=$argsList[1..($argsList.Count-1)]
    $out=[array]::IndexOf($flags,'-o')
    if($out -lt 0 -or $out+1 -ge $flags.Count){throw 'Missing adapter output flag.'}
    $object=Join-Path $Stage $(if ($audio) { 'legacy-driver_sdl.o' } elseif ($mixer) { 'legacy-multivoc.cpp.o' } else { 'legacy-adapter-bootstrap.o' })
    $flags[$out+1]=$object
    if ($mixer) {
        $owned = @($flags | Where-Object { $_ -match '^-DEDUKE_CORE_CLIENT(=|$)' })
        if ($owned.Count -ne 1) { throw 'Expected one shared-core client definition' }
        $flags = @($flags | Where-Object { $_ -notmatch '^-DEDUKE_CORE_CLIENT(=|$)' })
    } else {
        $flags=@('-DEDUKE_ANDROID_LEGACY_ADAPTER=1')+$flags
    }
    Push-Location -LiteralPath $row[0].directory
    try {
        & $compiler @flags | Out-Host
        if($LASTEXITCODE -ne 0 -or !(Test-Path -LiteralPath $object)){throw "Failed to compile legacy Android $source"}
    } finally { Pop-Location }
    return $object
}
