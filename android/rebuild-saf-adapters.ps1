param(
 [Parameter(Mandatory)][string] $CompileCommands,
 [Parameter(Mandatory)][string] $MigrationDirectory,
 [Parameter(Mandatory)][string] $ExistingAdapterBuildDirectory
)
$ErrorActionPreference='Stop'
. "$PSScriptRoot/use-current-polymer.ps1"
# Relink legacy SAF clients against the same translator and SDL owner as main.
# Fail closed on missing or ambiguous object/library paths.
function Use-SharedSafGl4es {
    param([string] $Link, [string] $Commands, [string] $LibraryOutput)
    $root = Join-Path (Split-Path $Commands) 'CMakeFiles/main.dir'
    $imgui = @(Get-ChildItem -LiteralPath $root -Recurse -File -Filter 'imgui_impl_opengl3.cpp.o')
    if ($imgui.Count -ne 1) { throw 'Build exactly one shared-GL4ES ImGui object first.' }
    $oldImGui = [regex]::Matches($Link, '"[^"]+[\\/]imgui_impl_opengl3\.cpp\.o"')
    if ($oldImGui.Count -ne 1) { throw 'Expected a single ImGui GL renderer object.' }
    $Link = $Link.Replace($oldImGui[0].Value, '"' + $imgui[0].FullName.Replace('\','/') + '"')
    $archive = [regex]::Matches($Link, '"([^"]+[\\/](?:legacy-)?libGL\.a)"')
    $sdl = [regex]::Matches($Link, '"[^"]+[\\/]libSDL2\.so"|[A-Za-z]:[^\s"]*libSDL2\.so')
    if ($archive.Count -ne 1 -or $sdl.Count -ne 1 -or $Link.Contains('libeduke_gl4es.so')) {
        throw 'Expected one static GL archive and one prior SDL2 library.'
    }
    $verifiedArchiveHashes = @(
        'AE4A33E5A1823CFE99656B75CF62580593D721A9451F05BB12AB2B64B315405C',
        '02C3956B193902CE96CFCF9E0AC20D5233E032EC450DC65E8AECB1D8E543D093',
        '41E1CADAD7F7BB62C65315C3C9D086D7558EEA05B3859EB0BDA768036FBA4811'
    )
    if((Get-FileHash -LiteralPath $archive[0].Groups[1].Value -Algorithm SHA256).Hash -notin $verifiedArchiveHashes) {
        throw 'Unrecognized pinned legacy GL4ES archive; revalidate the legacy adapter inputs.'
    }
    foreach ($library in 'libeduke_gl4es.so','libSDL2.so') {
        if (!(Test-Path -LiteralPath (Join-Path $LibraryOutput $library) -PathType Leaf)) { throw "Build $library first." }
    }
    $Link = $Link.Replace($archive[0].Value, '"' + (Join-Path $LibraryOutput 'libeduke_gl4es.so').Replace('\','/') + '"')
    return $Link.Replace($sdl[0].Value, '"' + (Join-Path $LibraryOutput 'libSDL2.so').Replace('\','/') + '"')
}
. "$PSScriptRoot/tile-inspector-legacy.ps1"
. "$PSScriptRoot/legacy-keyboard-overlay.ps1"
. "$PSScriptRoot/legacy-defs-overlay.ps1"
Push-Location (Join-Path $PSScriptRoot '..')
try {
 $commands=(Resolve-Path -LiteralPath $CompileCommands).Path
 $migration=(Resolve-Path -LiteralPath $MigrationDirectory).Path.Replace('\','/')
 $oldBuild=(Resolve-Path -LiteralPath $ExistingAdapterBuildDirectory).Path.Replace('\','/')
 $stage=(Join-Path (Get-Location) 'android/build/saf-adapters')
 New-Item -ItemType Directory -Force (Join-Path $stage 'arm64-v8a') | Out-Null
 $db=Get-Content -LiteralPath $commands -Raw | ConvertFrom-Json
 function Compile-AdapterUnit($row,$output,$source,$includeDir,$legacy,$quoteIncludes=$false,$originalSourceDir=$null){
  $tokens=@([regex]::Matches($row.command,'(?:[^\s"]+|"[^"]*")+')|ForEach-Object{$_.Value.Replace('"','')})
  $compiler=$tokens[0];$flags=$tokens[1..($tokens.Count-1)]
  if($includeDir){
   if($quoteIncludes){$flags=@('-iquote',$includeDir)+@($flags|Where-Object {$_ -notmatch '^-I.*[\\/]duke3d[\\/]src$'})}
   else{$flags=@($flags|ForEach-Object {if($_ -match '^-I.*[\\/]duke3d[\\/]src$'){"-I$includeDir"}else{$_}})}
  }
  if($originalSourceDir){$flags=@('-iquote',$originalSourceDir)+$flags}
  $flags[[array]::IndexOf($flags,'-o')+1]=$output
  if($source){$flags[[array]::IndexOf($flags,'-c')+1]=$source}
  if($legacy){$flags=@('-DEDUKE_ANDROID_LEGACY_ADAPTER=1')+$flags}
  Push-Location $row.directory
  try{& $compiler @flags | Out-Host;if($LASTEXITCODE -ne 0){throw "Compile failed: $source"}}finally{Pop-Location}
  return $compiler
 }
 $boot=@($db|Where-Object {$_.file -match 'jni[\\/]main\.cpp$' -and $_.command -notmatch 'EDUKE_ANDROID_VOIDSW'})
 $scan=@($db|Where-Object {$_.file -match 'duke3d[\\/]src[\\/]grpscan\.cpp$' -and $_.command -notmatch 'EDUKE_ANDROID_VOIDSW'})
 if($boot.Count -ne 1 -or $scan.Count -ne 1){throw 'Missing main compile commands'}
 $compiler=Compile-AdapterUnit $boot[0] (Join-Path $stage 'bootstrap.o') $null $null $true
 $objectRoot=Join-Path (Split-Path $commands) 'CMakeFiles/main.dir'
 $cache=Get-Content (Join-Path (Split-Path $commands) 'CMakeCache.txt') -Raw
 if($cache -notmatch '(?m)^EDUKE_SHARED_GL4ES:BOOL=ON\r?$'){throw 'Build the standard SAF configuration with EDUKE_SHARED_GL4ES=ON first.'}
 $libraryOutput=[regex]::Match($cache,'(?m)^CMAKE_LIBRARY_OUTPUT_DIRECTORY:[^=]+=(.+)\r?$').Groups[1].Value.Trim()
 foreach($spec in @(@('redneck','rr','grpscan.o','shared-menus/redneck.rsp'),@('exhumed','exhumed','grpscan.cpp.o','exhumed-menu/exhumed.rsp'))){
  $name=$spec[0];$src="$migration/Rednukem-reference/source/$($spec[1])/src"
  $scanFile=Join-Path $stage "$name-grpscan.cpp";$scanObj=Join-Path $stage "$name-grpscan.o"
  $scanOriginal="$src/grpscan.cpp"
  $scanPin=if($name -eq 'redneck'){'F489D4DBA2202B95B70E65AABD68650EE908BE67CF507FE19472448F9147FCBC'}else{'D3C7518573BCB5249786207C90E4B7ABEB1830C51D0276F904D55983357562E9'}
  if((Get-FileHash -LiteralPath $scanOriginal -Algorithm SHA256).Hash -ne $scanPin){throw "Revalidate $name group scanner"}
  $scanCode=[IO.File]::ReadAllText($scanOriginal)
  $cacheLine='    LoadGroupsCache();'
  $statLine='            if (Bfstat(fh, &st)) continue;'
  if(([regex]::Matches($scanCode,[regex]::Escape($cacheLine))).Count -ne 1 -or ([regex]::Matches($scanCode,[regex]::Escape($statLine))).Count -ne 1){throw "Unexpected scanner anchors: $name"}
  $scanCode=$scanCode.Replace($cacheLine,'    if(!getenv("EDUKE32_SAF_READ_TREE"))LoadGroupsCache();').Replace($statLine,'            if (Bfstat(fh, &st)) { close(fh); continue; }')
  [IO.File]::WriteAllText($scanFile,$scanCode)
  $null=Compile-AdapterUnit $scan[0] $scanObj $scanFile $src $false
  $link=[IO.File]::ReadAllText("$oldBuild/$($spec[3])")
  # Regenerate the exact legacy object, keeping its private compile configuration.
  $defsmatch=@([regex]::Matches($link,'"[^"]+[\\/]CMakeFiles[\\/]main\.dir[\\/][^"]+[\\/]source[\\/]build[\\/]src[\\/]defs\.cpp\.o"'))
  if($defsmatch.Count -ne 1){throw "Missing or ambiguous archived DEF object for $name"}
  $archive=Get-LegacyDefsArchive ($defsmatch[0].Value.Trim('"'))
  $defsDir=Join-Path $stage 'defs-cleanup'
  New-Item -ItemType Directory -Force -Path $defsDir | Out-Null
  $defsSource=Join-Path $defsDir "$name-defs.cpp"
  $defsObject=Join-Path $defsDir "$name-defs.o"
  [IO.File]::WriteAllText($defsSource,(Get-LegacyDefsSource $archive.Source),[Text.UTF8Encoding]::new($false))
  $null=Compile-AdapterUnit $archive.Row $defsObject $defsSource $null $false $false (Split-Path -Parent $archive.Source)
  $link=$link.Replace($defsmatch[0].Value,'"'+$defsObject.Replace('\','/')+'"')
  # Stage game-camera hooks; neither ordinary adapter nor original game
  # checkout is modified. The common implementation is in current engine.o.
  $inspectDir=Join-Path $stage 'tile-inspector'
  New-Item -ItemType Directory -Force -Path $inspectDir | Out-Null
  if($name -eq 'redneck'){
   $inspectSource=Join-Path $inspectDir 'redneck-game.cpp'
   $inspectObject=Join-Path $inspectDir 'redneck-game.o'
   $inspectOriginal="$oldBuild/shared-menus/game.cpp"
   $unit='game'
   $oldPattern='"[^"]+[\\/](?:shared-menus[\\/]game\.o|redneck-android-objects[\\/]game\.o)"'
  }else{
   $inspectSource=Join-Path $inspectDir 'exhumed-view.cpp'
   $inspectObject=Join-Path $inspectDir 'exhumed-view.o'
   $inspectOriginal="$src/view.cpp"
   $unit='menus'
   $oldPattern='"[^"]+[\\/](?:exhumed-menu[\\/]view\.cpp\.o|exhumed-android-objects[\\/]view\.cpp\.o)"'
  }
  if(!(Test-Path -LiteralPath $inspectOriginal)){throw "Missing inspector base source $inspectOriginal"}
  $inspectCode=Add-LegacyTileInspector -Game $name -Source ([IO.File]::ReadAllText($inspectOriginal))
  [IO.File]::WriteAllText($inspectSource,$inspectCode)
  $row=@($db|Where-Object {$_.file -match "duke3d[\\/]src[\\/]$unit\.cpp$" -and $_.command -notmatch 'EDUKE_ANDROID_VOIDSW'})
  if($row.Count -ne 1){throw "Missing compile command for $name inspector"}
  $null=Compile-AdapterUnit $row[0] $inspectObject $inspectSource $src $false ($name -eq 'exhumed')
  $match=@([regex]::Matches($link,$oldPattern))
  if($match.Count -ne 1){throw "Missing or ambiguous $name inspector object"}
  $link=$link.Replace($match[0].Value,'"'+$inspectObject.Replace('\','/')+'"')
  # Rebuild the actual shared-menu input object from its current adapter source.
  # Reapply only the input hunks from the existing native death-screen patches.
  if($name -eq 'redneck'){
   $inputRelative='android/build/saf-adapters/redneck-input'
   $inputDir=Join-Path (Get-Location) $inputRelative
   New-Item -ItemType Directory -Force -Path $inputDir | Out-Null
   [IO.File]::WriteAllText((Join-Path $inputDir 'in_android.cpp'),[IO.File]::ReadAllText('android/migration-0.12/redneck-shared-input.cpp').Replace([string][char]13,''))
   Copy-Item -LiteralPath 'android/migration-0.12/in_android.h' -Destination (Join-Path $inputDir 'in_android.h') -Force
   foreach($patch in 'rednukem-death-prompt.patch','rednukem-death-camera.patch'){
    $patchArgs=@('--ignore-space-change','-p4',"--directory=$inputRelative","--include=$inputRelative/in_android.cpp","android/$patch")
    git apply --check @patchArgs
    if($LASTEXITCODE -ne 0){throw "Redneck input patch check failed: $patch"}
    git apply @patchArgs
    if($LASTEXITCODE -ne 0){throw "Redneck input patch failed: $patch"}
   }
   $row=@($db|Where-Object {$_.file -match 'duke3d[\\/]src[\\/]in_android\.cpp$' -and $_.command -notmatch 'EDUKE_ANDROID_VOIDSW'})
   if($row.Count -ne 1){throw 'Missing Redneck input compile command'}
   $out=Join-Path $inputDir 'in_android.o'
   $null=Compile-AdapterUnit $row[0] $out (Join-Path $inputDir 'in_android.cpp') $src $false
   $match=@([regex]::Matches($link,'"[^"]+[\\/](?:shared-menus|redneck-input)[\\/]in_android\.o"'))
   if($match.Count -ne 1){throw 'Missing or ambiguous Redneck input object'}
   $link=$link.Replace($match[0].Value,'"'+$out.Replace('\','/')+'"')
  }
  # Rebuild the SAF-local Redneck menu music units; keep the ordinary
  # adapter's source and object files unchanged.
  if($name -eq 'redneck'){
   $musicRelative='android/build/saf-adapters/menu-music'
   $musicDir=Join-Path (Get-Location) $musicRelative
   New-Item -ItemType Directory -Force -Path $musicDir | Out-Null
   foreach($unit in 'sounds','demo'){
    $from="$oldBuild/shared-menus/$unit.cpp"
    if(!(Test-Path -LiteralPath $from)){throw "Missing legacy menu source $from"}
    [IO.File]::WriteAllText((Join-Path $musicDir "$unit.cpp"),[IO.File]::ReadAllText($from).Replace([string][char]13,''))
   }
   $patch='android/rednukem-menu-music.patch'
   git apply --check --ignore-space-change -p4 "--directory=$musicRelative" $patch
   if($LASTEXITCODE -ne 0){throw 'Redneck menu music patch does not match legacy sources'}
   git apply --ignore-space-change -p4 "--directory=$musicRelative" $patch
   if($LASTEXITCODE -ne 0){throw 'Redneck menu music source patch failed'}
   foreach($unit in 'sounds','demo'){
    $row=@($db|Where-Object {$_.file -match "duke3d[\\/]src[\\/]$unit\.cpp$" -and $_.command -notmatch 'EDUKE_ANDROID_VOIDSW'})
    if($row.Count -ne 1){throw "Missing compile command for $unit"}
    $out=Join-Path $musicDir "$unit.o"
    $null=Compile-AdapterUnit $row[0] $out (Join-Path $musicDir "$unit.cpp") $src $false
    $match=@([regex]::Matches($link,'"[^"]+[\\/]shared-menus[\\/]'+$unit+'\.o"'))
    if($match.Count -ne 1){throw "Missing or ambiguous old $unit object"}
    $link=$link.Replace($match[0].Value,'"'+$out.Replace('\','/')+'"')
   }
  }
  # Rebuild Exhumed's native map and selection consumers and the shared touch-gesture adapter.
  if($name -eq 'exhumed'){
   $mapRelative='android/build/saf-adapters/exhumed-map'
   $mapDir=Join-Path (Get-Location) $mapRelative
   New-Item -ItemType Directory -Force -Path $mapDir | Out-Null
   foreach($unit in 'map','gun'){
    $patch=if($unit -eq 'map'){'android/exhumed-map-gestures.patch'}else{'android/exhumed-selection.patch'}
    [IO.File]::WriteAllText((Join-Path $mapDir "$unit.cpp"),[IO.File]::ReadAllText("$src/$unit.cpp").Replace([string][char]13,''))
    git apply --check --ignore-space-change -p4 "--directory=$mapRelative" $patch
    if($LASTEXITCODE -ne 0){throw "Exhumed $unit patch does not match legacy source"}
    git apply --ignore-space-change -p4 "--directory=$mapRelative" $patch
    if($LASTEXITCODE -ne 0){throw "Exhumed $unit patch failed"}
   }
   $row=@($db|Where-Object {$_.file -match 'duke3d[\\/]src[\\/]menus\.cpp$' -and $_.command -match 'CMakeFiles[\\/]main\.dir[\\/]'})
   if($row.Count -ne 1){throw 'Missing legacy Exhumed map compile command'}
   foreach($unit in 'map','gun','android-input'){
    $source=if($unit -ne 'android-input'){Join-Path $mapDir "$unit.cpp"}else{Join-Path (Get-Location) 'android/migration-0.12/exhumed-android-input.cpp'}
    $out=Join-Path $mapDir "$unit.o"
    $null=Compile-AdapterUnit $row[0] $out $source $src $false $true
    $prior=@([regex]::Matches($link,'"[^"]+[\\/](?:exhumed-menu|exhumed-android-objects)[\\/]'+$unit+'(?:\.cpp)?\.o"'))
    if($prior.Count -ne 1){throw "Missing or ambiguous legacy Exhumed $unit object"}
    $link=$link.Replace($prior[0].Value,'"'+$out.Replace('\','/')+'"')
   }
  }
  # Recompile the two legacy game-local keyboard consumers with the current
  # immutable table. Only the staging tree is written.
  $keyDir=Join-Path $stage 'keyboard'
  New-Item -ItemType Directory -Force -Path $keyDir | Out-Null
  foreach($unit in 'config','osdcmds'){
   $keySrc=Join-Path $keyDir "$name-$unit.cpp"
   $keyObj=Join-Path $keyDir "$name-$unit.o"
   [IO.File]::WriteAllText($keySrc,(Get-LegacyKeyboardSource -Reference "$migration/Rednukem-reference/source" -Game $name -Unit $unit))
   $row=@($db|Where-Object {$_.file -match "duke3d[\\/]src[\\/]$unit\.cpp$" -and $_.command -match 'CMakeFiles[\\/]main\.dir[\\/]'})
   if($row.Count -ne 1){throw "Missing compile command for $name $unit"}
   $null=Compile-AdapterUnit $row[0] $keyObj $keySrc $src $false ($name -eq 'exhumed')
   $pattern='"[^"]+[\\/]'+$name+'-android-objects[\\/]'+$unit+'(?:\.cpp)?\.o"'
   $prior=@([regex]::Matches($link,$pattern))
   if($prior.Count -ne 1){throw "Missing or ambiguous $name $unit object"}
   $link=$link.Replace($prior[0].Value,'"'+$keyObj.Replace('\','/')+'"')
  }
  foreach($unit in 'vfs','kplib','common'){
   $obj=@(Get-ChildItem -LiteralPath $objectRoot -Recurse -File -Filter "$unit.cpp.o"|Where-Object {$_.FullName -match 'source[\\/]build[\\/]src'})
   $match=@([regex]::Matches($link,'"[^"]+/CMakeFiles/main\.dir/[^"]+/source/build/src/'+$unit+'\.cpp\.o"'))
   if($obj.Count -ne 1 -or $match.Count -ne 1){throw "Missing or ambiguous $unit for $name"}
   $link=$link.Replace($match[0].Value,'"'+$obj[0].FullName.Replace('\','/')+'"')
  }
  $old='"'+$migration+'/'+$name+'-android-objects/'+$spec[2]+'"'
  if(!$link.Contains($old)){throw "Missing old scan: $old"}
  $link=$link.Replace($old,'"'+$scanObj.Replace('\','/')+'"')
  $link=[regex]::Replace($link,'"[^"]+/legacy-adapter-bootstrap\.o"','"'+(Join-Path $stage 'bootstrap.o').Replace('\','/')+'"')
  $menu=(Join-Path $libraryOutput 'libeduke_menu.so').Replace('\','/')
  $core=(Join-Path $libraryOutput 'libeduke_core.so').Replace('\','/')
  $link=[regex]::Replace($link,'"[^"]+/libeduke_menu\.so"','"'+$menu+'"')
  $link=Use-SharedCoreUnits -Stage $stage -Commands $commands -Link $link -CoreLibrary $core -Saf
  $link=Use-CurrentPolymer -Link $link -Commands $commands
  $link=Use-SharedSafGl4es -Link $link -Commands $commands -LibraryOutput $libraryOutput
  $rsp=Join-Path $stage "$name.rsp";[IO.File]::WriteAllText($rsp,$link)
  & $compiler '--target=aarch64-none-linux-android24' "@$rsp" "-Wl,-soname,lib$name.so" -o (Join-Path $stage "arm64-v8a/lib$name.so")
  if($LASTEXITCODE -ne 0){throw "Link failed: $name"}
 }
}finally{Pop-Location}
