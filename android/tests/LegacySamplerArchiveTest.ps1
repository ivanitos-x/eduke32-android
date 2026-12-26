param(
    [Parameter(Mandatory)][string] $Compiler,
    [Parameter(Mandatory)][string] $Output,
    [Parameter(Mandatory)][string] $OrdinaryRedneckResponse,
    [Parameter(Mandatory)][string] $OrdinaryExhumedResponse,
    [Parameter(Mandatory)][string] $SafRedneckResponse,
    [Parameter(Mandatory)][string] $SafExhumedResponse
)
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot/../legacy-sampler-archive.ps1"
$archive = (Resolve-Path -LiteralPath "$PSScriptRoot/../app/jni/lib/libGL.a").Path
if (Test-Path -LiteralPath $Output) { throw 'Test output directory must be new.' }
New-Item -ItemType Directory -Path $Output | Out-Null
$outputRoot = (Resolve-Path -LiteralPath $Output).Path
function Assert-Rejected([scriptblock] $Call) {
    $rejected = $false
    try { & $Call | Out-Null } catch { $rejected = $true }
    if (!$rejected) { throw 'Expected rejection.' }
}
foreach ($entry in @(@('ordinary-redneck',$OrdinaryRedneckResponse),@('ordinary-exhumed',$OrdinaryExhumedResponse),@('saf-redneck',$SafRedneckResponse),@('saf-exhumed',$SafExhumedResponse))) {
    $stage = Join-Path $outputRoot $entry[0]
    New-Item -ItemType Directory -Path $stage | Out-Null
    $link=[IO.File]::ReadAllText((Resolve-Path -LiteralPath $entry[1]).Path)
    $old=[regex]::Match($link,'"([^"\r\n]+[\\/]libGL\.a)"','IgnoreCase')
    if (!$old.Success) { throw 'Test response missing archive.' }
    $inputHash=(Get-FileHash -LiteralPath $old.Groups[1].Value -Algorithm SHA256).Hash
    $result=Use-LegacySamplerArchive -Link $link -Stage $stage -Compiler $Compiler -CurrentArchive $archive
    $target=Join-Path $stage 'legacy-sampler-241/libGL.a'
    if ((Get-FileHash -LiteralPath $target -Algorithm SHA256).Hash -ne '41E1CADAD7F7BB62C65315C3C9D086D7558EEA05B3859EB0BDA768036FBA4811') { throw 'Unexpected patched hash.' }
    $expected=$link.Replace($old.Value,'"'+$target.Replace('\','/')+'"')
    if ($result -cne $expected) { throw 'Link response differs beyond exact archive path.' }
    if ((Use-LegacySamplerArchive -Link $link -Stage $stage -Compiler $Compiler -CurrentArchive $archive) -cne $result) { throw 'Repeated invocation not idempotent.' }
    if ((Get-FileHash -LiteralPath $old.Groups[1].Value -Algorithm SHA256).Hash -ne $inputHash) { throw 'Original archive changed.' }
    [IO.File]::WriteAllText((Join-Path $stage 'link.rsp'),$result)
    # SAF consumes the already-patched ordinary response; stage a distinct
    # copy without applying the replacement twice.
    $next=Join-Path $stage 'from-patched'
    New-Item -ItemType Directory -Path $next | Out-Null
    $patched=Use-LegacySamplerArchive -Link $result -Stage $next -Compiler $Compiler -CurrentArchive $archive
    $nextTarget=Join-Path $next 'legacy-sampler-241/libGL.a'
    if ((Get-FileHash -LiteralPath $nextTarget -Algorithm SHA256).Hash -ne (Get-FileHash -LiteralPath $target -Algorithm SHA256).Hash) { throw 'Patched input roundtrip mismatch.' }
    Assert-Rejected { Use-LegacySamplerArchive -Link ($link + "`n" + $old.Value) -Stage $stage -Compiler $Compiler -CurrentArchive $archive }
    Assert-Rejected { Use-LegacySamplerArchive -Link '-llog' -Stage $stage -Compiler $Compiler -CurrentArchive $archive }
    $badDir=Join-Path $stage 'invalid'
    New-Item -ItemType Directory -Path $badDir | Out-Null
    $bad=Join-Path $badDir 'libGL.a'
    [IO.File]::WriteAllBytes($bad,[byte[]](1,2,3,4))
    Assert-Rejected { Use-LegacySamplerArchive -Link ($link.Replace($old.Value,'"'+$bad.Replace('\','/')+'"')) -Stage $stage -Compiler $Compiler -CurrentArchive $archive }
    Assert-Rejected { Use-LegacySamplerArchive -Link $link -Stage $stage -Compiler $Compiler -CurrentArchive $bad }
    Write-Output "$($entry[0]) archive, one-path response, repeat, SAF copy, refusal checks PASS"
}
