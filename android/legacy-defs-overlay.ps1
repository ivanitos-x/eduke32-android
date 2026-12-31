# Preserve the legacy Android Build DEF parser and its original compile flags.
# Do not substitute the current main object: it contains newer SAF diagnostics.
function Get-LegacyDefsArchive([string]$Object) {
    $path=(Resolve-Path -LiteralPath $Object).Path.Replace('\','/')
    $marker='/CMakeFiles/main.dir/'
    $at=$path.IndexOf($marker,[StringComparison]::OrdinalIgnoreCase)
    if($at -lt 0 -or !$path.EndsWith('/source/build/src/defs.cpp.o')){throw "Unexpected archived DEF object: $Object"}
    $config=$path.Substring(0,$at)
    $sourceMark='/android/app/.cxx/'
    $sourceAt=$config.IndexOf($sourceMark,[StringComparison]::OrdinalIgnoreCase)
    if($sourceAt -lt 0){throw "Missing archived DEF build root: $config"}
    $source=$config.Substring(0,$sourceAt)+'/source/build/src/defs.cpp'
    $rows=@((Get-Content -LiteralPath (Join-Path $config 'compile_commands.json') -Raw | ConvertFrom-Json) | Where-Object {
        $_.file.Replace('\','/') -eq $source -and $_.command -match '-Dmain_EXPORTS'
    })
    if($rows.Count -ne 1){throw "Missing exact archived DEF compile row: $Object"}
    $args=@([regex]::Matches($rows[0].command,'(?:[^\s"]+|"[^"]*")+')|ForEach-Object{$_.Value.Replace('"','')})
    $index=[array]::IndexOf($args,'-o')
    if($index -lt 0){throw 'Archived DEF compile row has no output'}
    $output=(Resolve-Path -LiteralPath (Join-Path $rows[0].directory $args[$index+1])).Path.Replace('\','/')
    if($output -ne $path){throw "Mismatched archived DEF object: $output"}
    return [PSCustomObject]@{Source=$source;Row=$rows[0]}
}

function Get-LegacyDefsSource([string]$Source) {
    if((Get-FileHash -LiteralPath $Source -Algorithm SHA256).Hash -ne '6FF068A91D502E0DA5A229BF30390197CED44674EE075D18B35D9030C47A1FB8'){
        throw "Revalidate pinned legacy DEF parser: $Source"
    }
    $text=[IO.File]::ReadAllText($Source)
    $nl=if($text.Contains("`r`n")){"`r`n"}else{"`n"}
    $pal='                            LOG_F(ERROR, "%s:%d: palookup: shade tables must be loaded before creating additional lookups", script->filename, scriptfile_getlinum(script,cmdtokptr));'
    $high='                    kclose(fd); Xfree(highpaldata);'
    foreach($anchor in @($pal,$high)){
        if(([regex]::Matches($text,[regex]::Escape($anchor))).Count -ne 1){throw "Unexpected legacy DEF cleanup anchor"}
    }
    return $text.Replace($pal,$pal+$nl+'                            Xfree(palookupbuf);'+$nl+'                            kclose(fil);').Replace($high,$high+' Xfree(filebuf);')
}
