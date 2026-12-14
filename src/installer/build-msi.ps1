[CmdletBinding()]
param(
    [string]$ArtifactsDir = '..\..\build',
    [string]$OutDir       = 'publish'
)

$ErrorActionPreference = 'Stop'

# Resolve relative paths against the script location
if (-not [System.IO.Path]::IsPathRooted($ArtifactsDir)) {
    $ArtifactsDir = Join-Path $PSScriptRoot $ArtifactsDir
}
if (-not [System.IO.Path]::IsPathRooted($OutDir)) {
    $OutDir = Join-Path $PSScriptRoot $OutDir
}

function Test-Command {
    param([string]$Name)
    $cmd = Get-Command $Name -ErrorAction SilentlyContinue
    if ($cmd) { return $cmd }
    return $null
}

function Find-DotNet {
    $dotnet = Test-Command 'dotnet'
    if ($dotnet) { return $dotnet.Source }

    $stdPath = 'C:\Program Files\dotnet\dotnet.exe'
    if (Test-Path $stdPath -PathType Leaf) { return $stdPath }

    return $null
}

function Install-Wix {
    $dotnetPath = Find-DotNet
    if (-not $dotnetPath) {
        Write-Warning ".NET SDK not found. Install it from https://dotnet.microsoft.com/download or via 'winget install Microsoft.DotNet.SDK.8'."
        return $false
    }

    Write-Host "Found dotnet: $dotnetPath"
    $list = & $dotnetPath tool list -g 2>&1
    if ($list -match '^wix\s') {
        Write-Host "WiX is already installed as a dotnet global tool."
        return $true
    }

    Write-Host "Installing WiX v4 as a dotnet global tool..."
    & $dotnetPath tool install -g wix --version 4.0.6
    if ($LASTEXITCODE -ne 0) {
        Write-Warning "dotnet tool install -g wix failed with exit code $LASTEXITCODE."
        return $false
    }
    return $true
}

# Resolve paths relative to this script
$ArtifactsDir = (Resolve-Path $ArtifactsDir).Path
$DocsDir = Split-Path $ArtifactsDir -Parent
$SettingsDir = [System.IO.Path]::Combine($DocsDir, 'src', 'settings', 'CopySAB.Settings', 'bin', 'Release', 'net8.0-windows')

$requiredFiles = @(
    [System.IO.Path]::Combine($ArtifactsDir, 'src', 'core', 'Release', 'CopySAB.dll'),
    [System.IO.Path]::Combine($ArtifactsDir, 'src', 'loader', 'Release', 'copysab-loader.exe'),
    [System.IO.Path]::Combine($DocsDir, 'README.md'),
    [System.IO.Path]::Combine($DocsDir, 'LICENSE')
)

foreach ($file in $requiredFiles) {
    if (-not (Test-Path $file -PathType Leaf)) {
        throw "Required file not found: $file"
    }
}

$wixArgs = @(
    'build',
    (Join-Path $PSScriptRoot 'Product.wxs'),
    '-arch', 'x64',
    '-d', "ArtifactsDir=$ArtifactsDir",
    '-d', "DocsDir=$DocsDir"
)

$settingsExe = [System.IO.Path]::Combine($SettingsDir, 'CopySAB.Settings.exe')
if (Test-Path $settingsExe -PathType Leaf) {
    Write-Host "Including WPF settings GUI: $settingsExe"
    $wixArgs += '-d'
    $wixArgs += "IncludeSettings=1"
    $wixArgs += '-d'
    $wixArgs += "SettingsDir=$SettingsDir"
} else {
    Write-Warning "CopySAB.Settings.exe not found at $settingsExe. The WPF GUI component will be omitted from this package."
}

New-Item -ItemType Directory -Force -Path $OutDir | Out-Null
$msiPath = Join-Path $OutDir 'CopySAB-0.1.0-x64.msi'

$wixArgs += '-out'
$wixArgs += $msiPath

# Locate or install WiX (dotnet global tools land in ~/.dotnet/tools,
# which is not always on PATH in fresh shells)
$wix = Test-Command 'wix'
if (-not $wix) {
    $wixToolPath = Join-Path (Join-Path (Join-Path $env:USERPROFILE '.dotnet') 'tools') 'wix.exe'
    if (Test-Path $wixToolPath -PathType Leaf) { $wix = $wixToolPath }
}
if (-not $wix) {
    if (Install-Wix) {
        $wix = Test-Command 'wix'
        if (-not $wix -and (Test-Path $wixToolPath -PathType Leaf)) { $wix = $wixToolPath }
    }
}
if (-not $wix) {
    throw "WiX command-line tool (wix) is not available and could not be installed. Install .NET SDK and run 'dotnet tool install -g wix'."
}

Write-Host "Running: $wix $($wixArgs -join ' ')"
& $wix @wixArgs
if ($LASTEXITCODE -ne 0) {
    throw "wix build failed with exit code $LASTEXITCODE"
}

Write-Host "SUCCESS: $msiPath"
