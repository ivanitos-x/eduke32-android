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
