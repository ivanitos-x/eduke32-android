# Ordinary links consume the pinned response. SAF consumes the resulting ordinary link.
function Use-SharedCoreUnits {
    param([string] $Link, [string] $CoreLibrary, [switch] $Saf)
    if (!(Test-Path -LiteralPath $CoreLibrary -PathType Leaf)) { throw 'Build the shared Android core library first.' }
    $core = '"' + $CoreLibrary.Replace('\','/') + '"'
    $old = [regex]::Matches($Link, '"[^"\r\n]+[\\/]libeduke_core\.so"')
    if ($old.Count -ne [int]$Saf.IsPresent -or [regex]::Matches($Link, 'libeduke_core\.so').Count -ne $old.Count) { throw "Unexpected eduke_core count: $($old.Count)" }
    foreach ($unit in 'lz4.c.o','xxhash.c.o','opl3.cpp.o','pitch.cpp.o') {
        $pattern = [regex]::Escape($unit)
        $objects = [regex]::Matches($Link, '"[^"\r\n]+[\\/]' + $pattern + '"')
        if ($objects.Count -ne [int](!$Saf) -or [regex]::Matches($Link, $pattern).Count -ne $objects.Count) { throw "Unexpected $unit object count: $($objects.Count)" }
        if (!$Saf) { $Link = $Link.Replace($objects[0].Value, '') }
    }
    if ($Saf) { return $Link.Replace($old[0].Value, $core) }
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
    foreach ($unit in 'engine', 'sdlayer', 'texcache', 'baselayer', 'polymost', 'mdsprite', 'driver_sf2') {
        $object = @(Get-ChildItem -LiteralPath $objectRoot -Recurse -File -Filter "$unit.cpp.o")
        $match = [regex]::Matches($Link, '"[^"]+/' + $unit + '\.cpp\.o"')
        if ($match.Count -ne 1 -or $object.Count -ne 1) { throw "Missing or ambiguous $unit object" }
        $Link = $Link.Replace($match[0].Value, '"' + $object[0].FullName.Replace('\','/') + '"')
    }
    return $Link + [Environment]::NewLine + '-lEGL'
}

# The prelinked Redneck and Exhumed engines share the Android bootstrap but
# do not implement Duke's interactive demo JNI entry points.
function Get-CurrentAdapterBootstrap {
    param([string] $Commands, [string] $Stage)
    $db=Get-Content -LiteralPath $Commands -Raw | ConvertFrom-Json
    $row=@($db | Where-Object { $_.file.Replace('\','/') -match '/android/app/jni/main\.cpp$' -and $_.command -match 'CMakeFiles[\\/]main\.dir[\\/]' })
    if($row.Count -ne 1){throw 'Expected a unique Android bootstrap command.'}
    $argsList=@([regex]::Matches($row[0].command, '(?:[^\s"]+|"[^"]*")+') |
        ForEach-Object { $_.Value.Replace('"','') })
    $compiler=$argsList[0]
    $flags=$argsList[1..($argsList.Count-1)]
    $out=[array]::IndexOf($flags,'-o')
    if($out -lt 0 -or $out+1 -ge $flags.Count){throw 'Missing bootstrap output flag.'}
    $object=Join-Path $Stage 'legacy-adapter-bootstrap.o'
    $flags[$out+1]=$object
    $flags=@('-DEDUKE_ANDROID_LEGACY_ADAPTER=1')+$flags
    Push-Location -LiteralPath $row[0].directory
    try {
        & $compiler @flags | Out-Host
        if($LASTEXITCODE -ne 0 -or !(Test-Path -LiteralPath $object)){throw 'Failed to compile legacy Android adapter bootstrap.'}
    } finally { Pop-Location }
    return $object
}
