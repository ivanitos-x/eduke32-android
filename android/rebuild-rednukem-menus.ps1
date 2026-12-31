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
$rednukemSource = "$migration/Rednukem-reference/source/rr/src"
$stageRelative = 'android/app/build/shared-menus'

Push-Location (Join-Path $PSScriptRoot '..')
try {
    New-Item -ItemType Directory -Force $stageRelative | Out-Null
    $stage = (Resolve-Path $stageRelative).Path.Replace('\', '/')
    $sources = 'sector', 'menus', 'game', 'screens', 'screentext', 'sounds', 'savegame', 'playmve', 'premap', 'demo'
    foreach ($source in $sources) {
        $contents = [IO.File]::ReadAllText("$rednukemSource/$source.cpp").Replace("`r`n", "`n")
        [IO.File]::WriteAllText("$stage/$source.cpp", $contents)
    }
    $inputSource = [IO.File]::ReadAllText("$migration/redneck-shared-input.cpp").Replace("`r`n", "`n")
    [IO.File]::WriteAllText("$stage/in_android.cpp", $inputSource)
    Copy-Item -LiteralPath "$migration/in_android.h" -Destination "$stage/in_android.h" -Force
    $sources += 'in_android'
    foreach ($patch in 'rednukem-shared-menus.patch', 'rednukem-automap.patch', 'rednukem-death-prompt.patch', 'rednukem-death-camera.patch', 'rednukem-menu-navigation.patch', 'rednukem-menu-runtime.patch', 'rednukem-menu-video.patch', 'rednukem-menu-controls.patch', 'rednukem-menu-refresh.patch', 'rednukem-menu-inline.patch', 'rednukem-menu-video-settings.patch', 'rednukem-menu-fps.patch', 'rednukem-polymer-reset.patch', 'rednukem-mp3.patch', 'rednukem-mve.patch', 'rednukem-load-trace.patch', 'rednukem-android-options.patch', 'rednukem-demo-hud.patch', 'rednukem-live-video.patch', 'rednukem-load-phases.patch', 'rednukem-runtime-settings.patch', 'rednukem-music-toggle.patch', 'rednukem-world-tap.patch', 'rednukem-player-shadow.patch', 'rednukem-explicit-demo.patch', 'rednukem-demo-music.patch', 'rednukem-cheats-menu.patch', 'rednukem-save-name.patch', 'rednukem-mouse-sensitivity.patch', 'rednukem-touch-settings-menu.patch', 'rednukem-selection.patch') {
        git apply --ignore-space-change -p4 "--directory=$stageRelative" "android/$patch"
        if ($LASTEXITCODE -ne 0) { throw "Failed to apply $patch." }
    }

    $inspectorSource="$stage/game.cpp"
    [IO.File]::WriteAllText($inspectorSource,(Add-LegacyTileInspector -Game redneck -Source ([IO.File]::ReadAllText($inspectorSource))))
    $compileDatabase = Get-Content -LiteralPath $commands -Raw | ConvertFrom-Json
    foreach ($source in $sources) {
        $dukeSource = switch ($source) {
            'screentext' { 'text' }
            'playmve' { 'screens' }
            default { $source }
        }
        $localSource = (Resolve-Path -LiteralPath "source/duke3d/src/$dukeSource.cpp").Path.Replace('\', '/')
        $command = @($compileDatabase | Where-Object { $_.file.Replace('\', '/') -eq $localSource })
        if ($command.Count -ne 1) { throw "Expected one Android EDuke32 compile command for $source.cpp." }
        $tokens = @([regex]::Matches($command[0].command, '(?:[^\s"]+|"[^"]*")+') |
            ForEach-Object { $_.Value.Replace('"', '') })
        $compiler = $tokens[0]
        $flags = $tokens[1..($tokens.Count - 1)]
        for ($i = 0; $i -lt $flags.Count; $i++) {
            if ($flags[$i] -match '^-I.*[/\\]source[/\\]duke3d[/\\]src$') {
                $flags[$i] = "-I$rednukemSource"
            }
        }
        $outputIndex = [array]::IndexOf($flags, '-o')
        $sourceIndex = [array]::IndexOf($flags, '-c')
        if ($outputIndex -lt 0 -or $sourceIndex -lt 0) { throw 'Unexpected CMake compile command format.' }
        $flags[$outputIndex + 1] = "$stage/$source.o"
        $flags[$sourceIndex + 1] = "$stage/$source.cpp"
        & $compiler @flags
        if ($LASTEXITCODE -ne 0) { throw "Failed to compile Rednukem $source.cpp." }
    }

    # Reuse the existing game objects and the Polymer object from the current Android build.
    $link = Get-Content -LiteralPath "$migration/redneck-polymer-sky.rsp" -Raw
    $bootstrap = Get-CurrentAdapterObject -Unit main -Commands $commands -Stage $stage
    $link = $link.Replace('"' + "$migration/combined-bootstrap.o" + '"',
                           '"' + $bootstrap.Replace('\', '/') + '"')
    $link = Use-CurrentPolymer -Link $link -Commands $commands
    foreach ($source in $sources) {
        $oldObject = '"' + "$migration/redneck-android-objects/$source.o" + '"'
        if (!$link.Contains($oldObject)) { throw "Missing $source.o in the Rednukem link response file." }
        $link = $link.Replace($oldObject, '"' + "$stage/$source.o" + '"')
    }
    $mixer = [regex]::Match($link, '(?m)^\s*"([^"]+)/fx_man\.cpp\.o"\s*$').Groups[1].Value
    $mp3Object = "$mixer/mp3.cpp.o"
    if (!$mixer -or !(Test-Path -LiteralPath $mp3Object)) { throw 'Build the Android MP3 object first.' }
    $link += [Environment]::NewLine + '"' + $mp3Object.Replace('\', '/') + '"'
    $response = "$stage/redneck.rsp"
    $library = "$stage/libredneck.so"
    $cache = Get-Content -LiteralPath (Join-Path (Split-Path $commands) 'CMakeCache.txt') -Raw
    $libraryOutput = [regex]::Match($cache, '(?m)^CMAKE_LIBRARY_OUTPUT_DIRECTORY:[^=]+=(.+)\r?$').Groups[1].Value.Trim()
    if (!$libraryOutput) { throw 'CMake library output directory is missing.' }
    $menuLibrary = Join-Path $libraryOutput 'libeduke_menu.so'
    if (!(Test-Path -LiteralPath $menuLibrary)) { throw 'Build the shared Android menu library first.' }
    $link += [Environment]::NewLine + '"' + $menuLibrary.Replace('\', '/') + '"'
    $coreLibrary = Join-Path $libraryOutput 'libeduke_core.so'
    $link = Use-SharedCoreUnits -Stage $stage -Commands $commands -Link $link -CoreLibrary $coreLibrary
    $link = Use-LegacySamplerArchive -Link $link -Stage $stage -Compiler $compiler -CurrentArchive "$PSScriptRoot/app/jni/lib/libGL.a"
    [IO.File]::WriteAllText($response, $link)
    $target = $flags | Where-Object { $_ -like '--target=*' }
    & $compiler $target "@$response" '-Wl,-soname,libredneck.so' -o $library
    if ($LASTEXITCODE -ne 0) { throw 'Failed to link the Rednukem library.' }

    Copy-Item -LiteralPath $library -Destination 'android/app/src/main/jniLibs/arm64-v8a/libredneck.so' -Force
}
finally {
    Pop-Location
}
