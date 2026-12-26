# Replace only the verified sampler object in the pinned legacy GL4ES archive.
# Never alter the external archive or the current tracked archive in place.
function Use-LegacySamplerArchive {
    param(
        [Parameter(Mandatory)][string] $Link,
        [Parameter(Mandatory)][string] $Stage,
        [Parameter(Mandatory)][string] $Compiler,
        [Parameter(Mandatory)][string] $CurrentArchive
    )
    $oldHash = 'AE4A33E5A1823CFE99656B75CF62580593D721A9451F05BB12AB2B64B315405C'
    $currentHash = '02C3956B193902CE96CFCF9E0AC20D5233E032EC450DC65E8AECB1D8E543D093'
    $memberHash = '538B0740AD8921ABDCEED266FF094C08D4C521300085A979D8C36E7AA3E7B9B3'
    $patchedHash = '41E1CADAD7F7BB62C65315C3C9D086D7558EEA05B3859EB0BDA768036FBA4811'
    $matches = [regex]::Matches($Link, '"([^"\r\n]+[\\/]libGL\.a)"', 'IgnoreCase')
    if ($matches.Count -ne 1 -or [regex]::Matches($Link, 'libGL\.a', 'IgnoreCase').Count -ne 1) {
        throw 'Expected exactly one quoted legacy libGL.a in the linker response.'
    }
    $source = (Resolve-Path -LiteralPath $matches[0].Groups[1].Value).Path
    $current = (Resolve-Path -LiteralPath $CurrentArchive).Path
    $sourceHash = (Get-FileHash -LiteralPath $source -Algorithm SHA256).Hash
    if ((Get-FileHash -LiteralPath $current -Algorithm SHA256).Hash -ne $currentHash) {
        throw 'Current libGL.a does not match the reviewed 241 archive; recover the verified archive or revalidate this recipe.'
    }
    # A response can already use the reviewed current GL4ES archive. There is
    # no legacy base to patch in that case; retain that exact input.
    if ($sourceHash -eq $currentHash) { return $Link }
    if ($sourceHash -ne $oldHash -and $sourceHash -ne $patchedHash) {
        throw 'Unrecognized legacy GL4ES archive; refusing to replace an object in an unverified input.'
    }
    $ar = Join-Path (Split-Path -Parent $Compiler) 'llvm-ar.exe'
    if (!(Test-Path -LiteralPath $ar -PathType Leaf)) { throw 'Matching NDK llvm-ar.exe is required.' }
    $stageDir = (Resolve-Path -LiteralPath $Stage).Path
    $targetDir = Join-Path $stageDir 'legacy-sampler-241'
    New-Item -ItemType Directory -Force -Path $targetDir | Out-Null
    $target = Join-Path $targetDir 'libGL.a'
    if (Test-Path -LiteralPath $target) {
        if ((Get-FileHash -LiteralPath $target -Algorithm SHA256).Hash -ne $patchedHash) {
            throw 'Existing staged legacy archive is not the reviewed 241 archive; use a fresh stage.'
        }
    } elseif ($sourceHash -eq $patchedHash) {
        Copy-Item -LiteralPath $source -Destination $target
    } else {
        # Extract the one reviewed object into our stage, never the pinned input.
        $names = @(& $ar t $current)
        if ($LASTEXITCODE -ne 0 -or @($names | Where-Object { $_ -eq 'samplers.c.o' }).Count -ne 1) {
            throw 'Missing or duplicate sampler member in current archive.'
        }
        $member = Join-Path $targetDir 'samplers.c.o'
        if (Test-Path -LiteralPath $member) {
            throw 'Unexpected staged sampler object; use a fresh stage.'
        }
        Push-Location -LiteralPath $targetDir
        try {
            & $ar x $current 'samplers.c.o' | Out-Null
            if ($LASTEXITCODE -ne 0) { throw 'Sampler extraction failed.' }
        } finally { Pop-Location }
        if ((Get-FileHash -LiteralPath $member -Algorithm SHA256).Hash -ne $memberHash) {
            throw 'Extracted sampler member hash mismatch.'
        }
        Copy-Item -LiteralPath $source -Destination $target
        & $ar rcs $target $member | Out-Null
        if ($LASTEXITCODE -ne 0) { throw 'Legacy sampler archive update failed.' }
    }
    if ((Get-FileHash -LiteralPath $target -Algorithm SHA256).Hash -ne $patchedHash) {
        throw 'Legacy archive result differs from the reviewed 241 archive.'
    }
    if ((Get-FileHash -LiteralPath $source -Algorithm SHA256).Hash -ne $sourceHash -or
        (Get-FileHash -LiteralPath $current -Algorithm SHA256).Hash -ne $currentHash) {
        throw 'An input archive unexpectedly changed.'
    }
    return $Link.Replace($matches[0].Value, '"' + $target.Replace('\','/') + '"')
}
