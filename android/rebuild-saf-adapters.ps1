param(
 [Parameter(Mandatory)][string] $CompileCommands,
 [Parameter(Mandatory)][string] $MigrationDirectory,
 [Parameter(Mandatory)][string] $ExistingAdapterBuildDirectory
)
$ErrorActionPreference='Stop'
. "$PSScriptRoot/use-current-polymer.ps1"
. "$PSScriptRoot/legacy-sampler-archive.ps1"
. "$PSScriptRoot/tile-inspector-legacy.ps1"
Push-Location (Join-Path $PSScriptRoot '..')
try {
 $commands=(Resolve-Path -LiteralPath $CompileCommands).Path
 $migration=(Resolve-Path -LiteralPath $MigrationDirectory).Path.Replace('\','/')
 $oldBuild=(Resolve-Path -LiteralPath $ExistingAdapterBuildDirectory).Path.Replace('\','/')
 $stage=(Join-Path (Get-Location) 'android/build/saf-adapters')
 New-Item -ItemType Directory -Force (Join-Path $stage 'arm64-v8a') | Out-Null
 $db=Get-Content -LiteralPath $commands -Raw | ConvertFrom-Json
 function Compile-AdapterUnit($row,$output,$source,$includeDir,$legacy,$quoteIncludes=$false){
  $tokens=@([regex]::Matches($row.command,'(?:[^\s"]+|"[^"]*")+')|ForEach-Object{$_.Value.Replace('"','')})
  $compiler=$tokens[0];$flags=$tokens[1..($tokens.Count-1)]
  if($includeDir){
   if($quoteIncludes){$flags=@('-iquote',$includeDir)+@($flags|Where-Object {$_ -notmatch '^-I.*[\\/]duke3d[\\/]src$'})}
   else{$flags=@($flags|ForEach-Object {if($_ -match '^-I.*[\\/]duke3d[\\/]src$'){"-I$includeDir"}else{$_}})}
  }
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
 $libraryOutput=[regex]::Match($cache,'(?m)^CMAKE_LIBRARY_OUTPUT_DIRECTORY:[^=]+=(.+)\r?$').Groups[1].Value.Trim()
 foreach($spec in @(@('redneck','rr','grpscan.o','shared-menus/redneck.rsp'),@('exhumed','exhumed','grpscan.cpp.o','exhumed-menu/exhumed.rsp'))){
  $name=$spec[0];$src="$migration/Rednukem-reference/source/$($spec[1])/src"
  $scanFile=Join-Path $stage "$name-grpscan.cpp";$scanObj=Join-Path $stage "$name-grpscan.o"
  [IO.File]::WriteAllText($scanFile,[IO.File]::ReadAllText("$src/grpscan.cpp").Replace('    LoadGroupsCache();',"    if(!getenv(""EDUKE32_SAF_READ_TREE""))LoadGroupsCache();"))
  $null=Compile-AdapterUnit $scan[0] $scanObj $scanFile $src $false
  $link=[IO.File]::ReadAllText("$oldBuild/$($spec[3])")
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
  $link=Use-LegacySamplerArchive -Link $link -Stage $stage -Compiler $compiler -CurrentArchive "$PSScriptRoot/app/jni/lib/libGL.a"
  $rsp=Join-Path $stage "$name.rsp";[IO.File]::WriteAllText($rsp,$link)
  & $compiler '--target=aarch64-none-linux-android24' "@$rsp" "-Wl,-soname,lib$name.so" -o (Join-Path $stage "arm64-v8a/lib$name.so")
  if($LASTEXITCODE -ne 0){throw "Link failed: $name"}
 }
}finally{Pop-Location}
