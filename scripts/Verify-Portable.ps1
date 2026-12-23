param(
    [Parameter(Mandatory)]
    [string] $BuildDirectory,
    [string] $Configuration = "Release",
    [ValidateSet("MD", "MT")]
    [string] $MsvcRuntime = "MD",
    [switch] $SoundFont
)

$ErrorActionPreference = 'Stop'
$metadata = Get-Content -LiteralPath (Join-Path $BuildDirectory "SimpleDAW-$Configuration.json") -Raw | ConvertFrom-Json
$source = (Resolve-Path -LiteralPath $metadata.executable).Path
$exeName = Split-Path -Leaf $source
$expectedName = $metadata.artifactName -replace '-Windows-x64$', '.exe'
if ($exeName -cne $expectedName) {
    throw "Executable name is $exeName, expected $expectedName."
}

$versionInfo = (Get-Item -LiteralPath $source).VersionInfo
if ($versionInfo.FileVersion -cne $metadata.version -or $versionInfo.ProductVersion -cne $metadata.version) {
    throw "Expected FileVersion and ProductVersion $($metadata.version), found $($versionInfo.FileVersion) and $($versionInfo.ProductVersion)."
}
$expectedVersion = [version] $metadata.version
$fixedVersion = [version]::new($versionInfo.FileMajorPart, $versionInfo.FileMinorPart, $versionInfo.FileBuildPart, $versionInfo.FilePrivatePart)
$normalizedVersion = [version]::new($expectedVersion.Major, $expectedVersion.Minor, [Math]::Max(0, $expectedVersion.Build), [Math]::Max(0, $expectedVersion.Revision))
if ($fixedVersion -ne $normalizedVersion) {
    throw "Expected numeric file version $normalizedVersion, found $fixedVersion."
}
Write-Host "Verified $exeName file and product version $($metadata.version)."

$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$vs = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) {
    throw 'Visual Studio with x64 C++ tools is required for dependency inspection.'
}
$dumpbin = Get-ChildItem (Join-Path $vs 'VC\Tools\MSVC\*\bin\Hostx64\x64\dumpbin.exe') |
    Sort-Object { [version] $_.Directory.Parent.Parent.Parent.Name } -Descending |
    Select-Object -First 1
if (!$dumpbin) {
    throw 'Could not locate dumpbin.exe.'
}

$report = & $dumpbin.FullName /dependents $source
if ($LASTEXITCODE -ne 0) {
    throw 'dumpbin /dependents failed.'
}
$dlls = @($report | ForEach-Object {
    if ($_ -match '^\s+([a-zA-Z0-9_.-]+\.dll)\s*$') { $Matches[1] }
} | Sort-Object -Unique)
if (!$dlls.Count) {
    throw 'No DLL imports were found in the dependency report.'
}

$systemDirectory = Join-Path $env:SystemRoot 'System32'
Write-Host ('PE imports (including delay imports listed by dumpbin) ' + ($dlls -join ', '))
$vcRuntimePattern = '^(vcruntime|msvcp|msvcr|vcomp|concrt|vcamp|mfc|atl)\d.*\.dll$'
$vcRuntimeImports = @($dlls | Where-Object { $_ -match $vcRuntimePattern })
if ($MsvcRuntime -eq 'MT' -and $vcRuntimeImports.Count) {
    throw ('Unexpected Visual C++ redistributable dependencies ' + ($vcRuntimeImports -join ', '))
}
if ($MsvcRuntime -eq 'MD' -and !$vcRuntimeImports.Count) {
    throw 'The /MD build is missing the expected Visual C++ runtime imports.'
}
foreach ($dll in $vcRuntimeImports) {
    $installed = Get-Item -LiteralPath (Join-Path $systemDirectory $dll)
    Write-Host ("Installed Visual C++ runtime {0} ({1})" -f $dll, $installed.VersionInfo.FileVersion)
}
$localDlls = @()
if ($SoundFont) {
    if ('fluidsynth-3.dll' -notin $dlls) { throw 'Missing shared FluidSynth import' }
    $localDlls = @(Get-ChildItem -LiteralPath (Split-Path -Parent $source) -Filter '*.dll' -File)
    if ('fluidsynth-3.dll' -notin $localDlls.Name) { throw 'Missing local FluidSynth DLL' }
    foreach ($library in $localDlls) {
        $imports = & $dumpbin.FullName /dependents $library.FullName
        if ($LASTEXITCODE -ne 0) { throw "Cannot inspect $($library.Name)" }
        $dependencies = @($imports | ForEach-Object {
            if ($_ -match '^\s+([a-zA-Z0-9_.-]+\.dll)\s*$') { $Matches[1] }
        })
        Write-Host "$($library.Name) imports $($dependencies -join ', ')"
        $dlls += $dependencies
    }
}
foreach ($dll in $dlls) {
    if ($dll -notmatch '^(api|ext)-ms-win-' -and $dll -notin $localDlls.Name -and
        !(Test-Path -LiteralPath (Join-Path $systemDirectory $dll) -PathType Leaf)) {
        throw "DLL dependency missing from System32: $dll"
    }
}

$root = Join-Path ([System.IO.Path]::GetTempPath()) ('SimpleDAW-portable-' + [guid]::NewGuid())
$exeDirectory = Join-Path $root 'Standalone executable'
$workingDirectory = Join-Path $root 'Different working directory'
$originalPath = $env:PATH
$originalAcl = $null
$process = $null
try {
    New-Item -ItemType Directory -Path $exeDirectory, $workingDirectory | Out-Null
    $standalone = Join-Path $exeDirectory $exeName
    Copy-Item -LiteralPath $source -Destination $standalone
    foreach ($library in $localDlls) {
        Copy-Item -LiteralPath $library.FullName -Destination $exeDirectory
    }
    $originalAcl = Get-Acl -LiteralPath $exeDirectory
    $restrictedAcl = Get-Acl -LiteralPath $exeDirectory
    $identity = [System.Security.Principal.WindowsIdentity]::GetCurrent().User
    $denyWrite = [System.Security.AccessControl.FileSystemAccessRule]::new(
        $identity, 'Write', 'ContainerInherit, ObjectInherit', 'None', 'Deny')
    $restrictedAcl.AddAccessRule($denyWrite)
    Set-Acl -LiteralPath $exeDirectory -AclObject $restrictedAcl

    $probe = Join-Path $exeDirectory 'write-probe'
    try {
        [System.IO.File]::WriteAllText($probe, 'probe')
        throw 'The standalone executable directory is writable.'
    }
    catch [System.UnauthorizedAccessException] {
        Write-Host 'Confirmed write access is denied in the executable directory.'
    }

    $env:PATH = $systemDirectory
    $process = Start-Process -FilePath $standalone -ArgumentList '--smoke-test' -WorkingDirectory $workingDirectory -PassThru
    if (!$process.WaitForExit(60000) -or $process.ExitCode -ne 0) {
        throw 'The isolated project round-trip smoke test failed or timed out.'
    }
    Write-Host 'Standalone smoke test passed from an unrelated working directory.'

    $process = Start-Process -FilePath $standalone -WorkingDirectory $workingDirectory -PassThru
    $deadline = [DateTime]::UtcNow.AddSeconds(30)
    do {
        $process.Refresh()
        if ($process.HasExited) {
            throw "Normal startup exited before creating a window (exit code $($process.ExitCode))."
        }
        if ($process.MainWindowTitle -ceq $metadata.windowTitle) {
            break
        }
        Start-Sleep -Milliseconds 200
    } while ([DateTime]::UtcNow -lt $deadline)
    if ($process.MainWindowTitle -cne $metadata.windowTitle) {
        throw "Expected window title $($metadata.windowTitle), found $($process.MainWindowTitle)."
    }
    if (!$process.CloseMainWindow() -or !$process.WaitForExit(10000) -or $process.ExitCode -ne 0) {
        throw 'The standalone window did not close cleanly.'
    }
    Write-Host 'Normal startup displayed the SimpleDAW window and closed cleanly.'
}
finally {
    $env:PATH = $originalPath
    if ($process -and !$process.HasExited) {
        $process.Kill()
        $process.WaitForExit()
    }
    if ($originalAcl) {
        Set-Acl -LiteralPath $exeDirectory -AclObject $originalAcl
    }
    if (Test-Path -LiteralPath $root) {
        Remove-Item -LiteralPath $root -Recurse -Force
    }
}
