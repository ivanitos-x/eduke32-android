param(
    [Parameter(Mandatory)]
    [string] $MigrationDirectory,
    [Parameter(Mandatory)]
    [string] $CompileCommands
)

$ErrorActionPreference = 'Stop'
. "$PSScriptRoot/use-current-polymer.ps1"
. "$PSScriptRoot/legacy-sampler-archive.ps1"
. "$PSScriptRoot/tile-inspector-legacy.ps1"
$migration = (Resolve-Path -LiteralPath $MigrationDirectory).Path.Replace('\', '/')
$commands = (Resolve-Path -LiteralPath $CompileCommands).Path
if ((Get-Content -LiteralPath (Join-Path (Split-Path $commands) 'CMakeCache.txt') -Raw) -match '(?m)^EDUKE_SHARED_GL4ES:BOOL=ON\r?$') {
    throw 'Use a regular full-access configuration for the ordinary legacy adapter, not shared SAF GL4ES.'
}
$exhumedSource = "$migration/Rednukem-reference/source/exhumed/src"
$stageRelative = 'android/app/build/exhumed-menu'

Push-Location (Join-Path $PSScriptRoot '..')
try {
    New-Item -ItemType Directory -Force $stageRelative | Out-Null
    $stage = (Resolve-Path $stageRelative).Path.Replace('\', '/')
    $sources = 'player.cpp', 'menu.cpp', 'exhumed.cpp', 'cd.cpp', 'map.cpp', 'gun.cpp'
    foreach ($source in $sources) {
        $contents = [IO.File]::ReadAllText("$exhumedSource/$source").Replace("`r`n", "`n")
        [IO.File]::WriteAllText("$stage/$source", $contents)
    }
    foreach ($patch in 'exhumed-menu-runtime.patch', 'exhumed-polymer-reset-fps.patch', 'exhumed-mp3.patch', 'exhumed-android-options.patch', 'exhumed-demo-hud.patch', 'exhumed-fps-layout.patch', 'exhumed-live-video.patch', 'exhumed-runtime-settings.patch', 'exhumed-music-toggle.patch', 'exhumed-world-tap.patch', 'exhumed-player-shadow.patch', 'exhumed-launch-map.patch', 'exhumed-map-gestures.patch', 'exhumed-selection.patch', 'exhumed-cheats.patch', 'exhumed-save-name.patch', 'exhumed-touch-settings.patch', 'exhumed-game-setup-runtime.patch', 'exhumed-renderer-menu-341.patch') {
        git apply --ignore-space-change -p4 "--directory=$stageRelative" "android/$patch"
        if ($LASTEXITCODE -ne 0) { throw "Failed to apply $patch." }
    }
    [IO.File]::WriteAllText("$stage/view.cpp",(Add-LegacyTileInspector -Game exhumed -Source ([IO.File]::ReadAllText("$exhumedSource/view.cpp"))))
    $sources += 'view.cpp'
    Copy-Item -LiteralPath "$migration/exhumed-android-input.cpp" -Destination "$stage/android-input.cpp" -Force

    $compileDatabase = Get-Content -LiteralPath $commands -Raw | ConvertFrom-Json
    $dukeSource = (Resolve-Path -LiteralPath 'source/duke3d/src/menus.cpp').Path.Replace('\', '/')
    $command = @($compileDatabase | Where-Object { $_.file.Replace('\', '/') -eq $dukeSource })
    if ($command.Count -ne 1) { throw 'Expected one EDuke32 menus.cpp compile command.' }
    $tokens = @([regex]::Matches($command[0].command, '(?:[^\s"]+|"[^"]*")+') |
        ForEach-Object { $_.Value.Replace('"', '') })
    $compiler = $tokens[0]
    $flags = @('-iquote', $exhumedSource) + @($tokens[1..($tokens.Count - 1)] |
        Where-Object { $_ -notmatch '^-I.*[/\\]source[/\\]duke3d[/\\]src$' })
    # Use the same current Polymer object as the main Android and Rednukem builds.
    $link = Get-Content -LiteralPath "$migration/exhumed-combined.rsp" -Raw
    $link = Use-CurrentPolymer -Link $link -Commands $commands
    $bootstrap = Get-CurrentAdapterObject -Unit main -Commands $commands -Stage $stage
    $link = $link.Replace('"' + "$migration/combined-bootstrap.o" + '"',
                           '"' + $bootstrap.Replace('\', '/') + '"')
    $outputIndex = [array]::IndexOf($flags, '-o')
    $sourceIndex = [array]::IndexOf($flags, '-c')
    if ($outputIndex -lt 0 -or $sourceIndex -lt 0) { throw 'Unexpected CMake compile command format.' }
    foreach ($source in $sources) {
        $flags[$outputIndex + 1] = "$stage/$source.o"
        $flags[$sourceIndex + 1] = "$stage/$source"
        & $compiler @flags
        if ($LASTEXITCODE -ne 0) { throw "Failed to compile Exhumed $source." }
        $oldObject = '"' + "$migration/exhumed-android-objects/$source.o" + '"'
        if (!$link.Contains($oldObject)) { throw "Missing $source.o in the Exhumed link response file." }
        $link = $link.Replace($oldObject, '"' + "$stage/$source.o" + '"')
    }
    $flags[$outputIndex + 1] = "$stage/android-input.cpp.o"
    $flags[$sourceIndex + 1] = "$stage/android-input.cpp"
    & $compiler @flags
    if ($LASTEXITCODE -ne 0) { throw 'Failed to compile the Exhumed Android input bridge.' }
    $link += [Environment]::NewLine + '"' + "$stage/android-input.cpp.o" + '"'

    $mixer = [regex]::Match($link, '(?m)^\s*"([^"]+)/fx_man\.cpp\.o"\s*$').Groups[1].Value
    $mp3Object = "$mixer/mp3.cpp.o"
    if (!$mixer -or !(Test-Path -LiteralPath $mp3Object)) { throw 'Build the Android MP3 object first.' }
    $link += [Environment]::NewLine + '"' + $mp3Object.Replace('\', '/') + '"'

    $cache = Get-Content -LiteralPath (Join-Path (Split-Path $commands) 'CMakeCache.txt') -Raw
    $libraryOutput = [regex]::Match($cache, '(?m)^CMAKE_LIBRARY_OUTPUT_DIRECTORY:[^=]+=(.+)\r?$').Groups[1].Value.Trim()
    if (!$libraryOutput) { throw 'CMake library output directory is missing.' }
    $menuLibrary = Join-Path $libraryOutput 'libeduke_menu.so'
    if (!(Test-Path -LiteralPath $menuLibrary)) { throw 'Build the shared Android menu library first.' }
    $link += [Environment]::NewLine + '"' + $menuLibrary.Replace('\', '/') + '"'
    $coreLibrary = Join-Path $libraryOutput 'libeduke_core.so'
    $link = Use-SharedCoreUnits -Stage $stage -Commands $commands -Link $link -CoreLibrary $coreLibrary
    $response = "$stage/exhumed.rsp"
    $link = Use-LegacySamplerArchive -Link $link -Stage $stage -Compiler $compiler -CurrentArchive "$PSScriptRoot/app/jni/lib/libGL.a"
    [IO.File]::WriteAllText($response, $link)
    $target = $flags | Where-Object { $_ -like '--target=*' }
    & $compiler $target "@$response" '-Wl,-soname,libexhumed.so' -o "$stage/libexhumed.so"
    if ($LASTEXITCODE -ne 0) { throw 'Failed to link the Exhumed library.' }
    Copy-Item -LiteralPath "$stage/libexhumed.so" -Destination 'android/app/src/main/jniLibs/arm64-v8a/libexhumed.so' -Force
}
finally {
    Pop-Location
}
