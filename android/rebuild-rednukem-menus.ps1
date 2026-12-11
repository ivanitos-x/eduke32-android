param(
    [Parameter(Mandatory)]
    [string] $MigrationDirectory,
    [Parameter(Mandatory)]
    [string] $CompileCommands
)

$ErrorActionPreference = 'Stop'
$migration = (Resolve-Path -LiteralPath $MigrationDirectory).Path.Replace('\', '/')
$commands = (Resolve-Path -LiteralPath $CompileCommands).Path
$rednukemSource = "$migration/Rednukem-reference/source/rr/src"
$stageRelative = 'android/app/build/shared-menus'

Push-Location (Join-Path $PSScriptRoot '..')
try {
    New-Item -ItemType Directory -Force $stageRelative | Out-Null
    $stage = (Resolve-Path $stageRelative).Path.Replace('\', '/')
    $sources = 'menus', 'game', 'screens'
    foreach ($source in $sources) {
        $contents = [IO.File]::ReadAllText("$rednukemSource/$source.cpp").Replace("`r`n", "`n")
        [IO.File]::WriteAllText("$stage/$source.cpp", $contents)
    }
    $inputSource = [IO.File]::ReadAllText("$migration/redneck-shared-input.cpp").Replace("`r`n", "`n")
    [IO.File]::WriteAllText("$stage/in_android.cpp", $inputSource)
    Copy-Item -LiteralPath "$migration/in_android.h" -Destination "$stage/in_android.h" -Force
    $sources += 'in_android'
    foreach ($patch in 'rednukem-shared-menus.patch', 'rednukem-automap.patch', 'rednukem-death-prompt.patch') {
        git apply --ignore-space-change -p4 "--directory=$stageRelative" "android/$patch"
        if ($LASTEXITCODE -ne 0) { throw "Failed to apply $patch." }
    }

    $compileDatabase = Get-Content -LiteralPath $commands -Raw | ConvertFrom-Json
    foreach ($source in $sources) {
        $localSource = (Resolve-Path -LiteralPath "source/duke3d/src/$source.cpp").Path.Replace('\', '/')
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
    $polymer = [regex]::Match((Get-Content -LiteralPath "$migration/redneck-combined.rsp" -Raw),
        '(?m)^\s*("[^"]+/polymer\.cpp\.o")\s*$').Groups[1].Value
    if (!$polymer -or !(Test-Path -LiteralPath $polymer.Trim('"'))) { throw 'Build the Android Polymer object first.' }
    $oldPolymer = '"' + "$migration/combined-polymer-sky.o" + '"'
    if (!$link.Contains($oldPolymer)) { throw 'Missing Polymer in the Rednukem link response file.' }
    $link = $link.Replace($oldPolymer, $polymer)
    foreach ($source in $sources) {
        $oldObject = '"' + "$migration/redneck-android-objects/$source.o" + '"'
        if (!$link.Contains($oldObject)) { throw "Missing $source.o in the Rednukem link response file." }
        $link = $link.Replace($oldObject, '"' + "$stage/$source.o" + '"')
    }
    $response = "$stage/redneck.rsp"
    $library = "$stage/libredneck.so"
    [IO.File]::WriteAllText($response, $link)
    $target = $flags | Where-Object { $_ -like '--target=*' }
    & $compiler $target "@$response" '-Wl,-soname,libredneck.so' -o $library
    if ($LASTEXITCODE -ne 0) { throw 'Failed to link the Rednukem library.' }

    Copy-Item -LiteralPath $library -Destination 'android/app/src/main/jniLibs/arm64-v8a/libredneck.so' -Force
}
finally {
    Pop-Location
}
