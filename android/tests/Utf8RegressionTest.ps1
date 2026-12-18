$ErrorActionPreference = 'Stop'
$root = Join-Path $PSScriptRoot '../app/src/main'
$bad = @('\u0432\u0457','\u0432\u0452','\u0432\u2013','\u0412\u00b7','\u0413\u2014','\u00ef\u00bf\u00bd','\ufffd')
foreach ($file in Get-ChildItem $root -Recurse -File -Include *.java,*.xml) {
    $text = [IO.File]::ReadAllText($file.FullName, [Text.UTF8Encoding]::new($false, $true))
    foreach ($pattern in $bad) {
        if ($text -match $pattern) { throw "Possible mojibake in $($file.FullName): $pattern" }
    }
}
$launcher = [IO.File]::ReadAllText((Join-Path $root 'java/com/codex/eduke32/LauncherActivity.java'))
foreach ($code in @(0x2713,0x00b7,0x25b6,0x203a)) {
    if (!$launcher.Contains([string][char]$code)) { throw "Missing launcher glyph $code" }
}
Write-Output 'UTF-8 launcher/resource guard passed'
