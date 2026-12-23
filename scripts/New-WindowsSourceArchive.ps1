param(
    [Parameter(Mandatory)] [string] $BinaryBuildDirectory,
    [Parameter(Mandatory)] [string] $OutputDirectory,
    [Parameter(Mandatory)] [string] $LameSourceDirectory
)

$ErrorActionPreference = 'Stop'
$project = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path
$build = (Resolve-Path -LiteralPath $BinaryBuildDirectory).Path
$output = (New-Item -Path $OutputDirectory -ItemType Directory -Force).FullName
$lameSource = (Resolve-Path -LiteralPath $LameSourceDirectory).Path
$stage = Join-Path $output 'stage'
$archive = Join-Path $output 'SimpleDAW-Windows-x64-source.tar.gz'
New-Item -Path $stage -ItemType Directory | Out-Null

$sources = [ordered] @{
    SimpleDAW = $project
    JUCE = Join-Path $build '_deps/juce-src'
    Tracktion = Join-Path $build '_deps/tracktion-src'
}

$revisions = foreach ($name in $sources.Keys) {
    $source = $sources[$name]
    $commit = git -C $source rev-parse HEAD
    if ($LASTEXITCODE -ne 0) { throw "Could not resolve the $name revision." }

    $member = Join-Path $output "$name.tar"
    git -C $source archive --format=tar --prefix="$name/" --output=$member $commit
    if ($LASTEXITCODE -ne 0) { throw "Could not archive $name." }
    tar.exe -xf $member -C $stage
    if ($LASTEXITCODE -ne 0) { throw "Could not stage $name." }
    Remove-Item -LiteralPath $member
    "$name @ $commit"
}
$lameTarget = Join-Path $stage 'LAME-3.100'
Copy-Item -LiteralPath $lameSource -Destination $lameTarget -Recurse -Force
$revisions += 'LAME 3.100 @ ddfe36cab873794038ae2c1210557ad34857a4b6bdc515785d1da9e175b1da1e'

Remove-Item -LiteralPath (Join-Path $stage 'SimpleDAW/tests/fixtures/SimpleDAW_Test.sf2') -ErrorAction Stop
$revisions | Set-Content -LiteralPath (Join-Path $stage 'SOURCE-REVISIONS.txt')
python (Join-Path $stage 'SimpleDAW/scripts/windows/soundfont.py') prepare $stage (Join-Path $output 'downloads')
if ($LASTEXITCODE -ne 0) { throw 'Could not verify and stage SoundFont sources.' }
Copy-Item -LiteralPath (Join-Path $stage 'SimpleDAW/docs/corresponding-source.md') -Destination (Join-Path $stage 'BUILD.md')
Get-Content -LiteralPath (Join-Path $stage 'SimpleDAW/scripts/windows/SoundFont.txt') |
    Add-Content -LiteralPath (Join-Path $stage 'BUILD.md')
python -X utf8 (Join-Path $stage 'SimpleDAW/scripts/windows/source_archive.py') $stage $archive
if ($LASTEXITCODE -ne 0) {
    throw "Source archive creation or verification failed (exit $LASTEXITCODE). Archive: $archive. Staging retained: $stage"
}
Remove-Item -LiteralPath $stage -Recurse -Force
$revisions | Write-Output
Write-Output ('Source archive SHA256 ' + (Get-FileHash -LiteralPath $archive).Hash)
