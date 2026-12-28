[CmdletBinding()]
param(
    [switch]$SkipCodeAnalysis,
    [switch]$SkipCppcheck,
    [switch]$SkipSmoke,
    [ValidateSet("Default", "EnterpriseStaticAnalysis")]
    [string]$Profile = "Default",
    [string]$VisualStudioPath = "",
    [string]$PlatformToolset = "",
    [ValidateSet("x86", "x64", "arm64")]
    [string]$VsArch = "x86",
    [ValidateSet("x86", "x64", "arm64")]
    [string]$VsHostArch = "x64"
)

$ErrorActionPreference = "Stop"

function Invoke-Step {
    param(
        [Parameter(Mandatory = $true)][string]$Name,
        [Parameter(Mandatory = $true)][scriptblock]$Action
    )

    Write-Host "=== $Name ===" -ForegroundColor Cyan
    & $Action
}

function Get-VswherePath {
    $command = Get-Command vswhere.exe -ErrorAction SilentlyContinue
    if ($command) { return $command.Source }

    $candidate = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
    if (Test-Path -LiteralPath $candidate) { return $candidate }

    $candidate = Join-Path ${env:ProgramFiles} "Microsoft Visual Studio\Installer\vswhere.exe"
    if (Test-Path -LiteralPath $candidate) { return $candidate }

    throw "vswhere.exe was not found. Run from a Visual Studio Developer PowerShell prompt or install Visual Studio Installer."
}

function Import-VsDevCmdEnvironment {
    param(
        [Parameter(Mandatory = $true)][string]$InstallationPath,
        [Parameter(Mandatory = $true)][string]$Arch,
        [Parameter(Mandatory = $true)][string]$HostArch
    )

    $vsDevCmd = Join-Path $InstallationPath "Common7\Tools\VsDevCmd.bat"
    if (-not (Test-Path -LiteralPath $vsDevCmd)) {
        throw "VsDevCmd.bat was not found: $vsDevCmd"
    }

    $command = "`"$vsDevCmd`" -no_logo -arch=$Arch -host_arch=$HostArch && set"
    $lines = & $env:ComSpec /d /s /c $command
    if ($LASTEXITCODE -ne 0) { throw "VsDevCmd.bat failed with exit code $LASTEXITCODE" }

    foreach ($line in $lines) {
        if ($line -match "^(.*?)=(.*)$" -and $matches[1].Length -gt 0) {
            [Environment]::SetEnvironmentVariable($matches[1], $matches[2], "Process")
        }
    }
}

function Test-BuildEnvironment {
    return [bool](Get-Command msbuild.exe -ErrorAction SilentlyContinue) -and
        [bool](Get-Command cl.exe -ErrorAction SilentlyContinue)
}

function Get-PlatformToolsetArgs {
    param([string]$RequestedPlatformToolset)

    if (-not [string]::IsNullOrWhiteSpace($RequestedPlatformToolset)) {
        return @("/p:PlatformToolset=$RequestedPlatformToolset")
    }

    $projectToolset = ""
    $projectPath = Join-Path $repoRoot "locknote.vcxproj"
    if (Test-Path -LiteralPath $projectPath) {
        $projectText = Get-Content -LiteralPath $projectPath -Raw
        if ($projectText -match "<PlatformToolset>([^<]+)</PlatformToolset>") {
            $projectToolset = $matches[1]
        }
    }
    if ([string]::IsNullOrWhiteSpace($projectToolset)) {
        return @()
    }

    $vsInstallDir = [Environment]::GetEnvironmentVariable("VSINSTALLDIR", "Process")
    if ([string]::IsNullOrWhiteSpace($vsInstallDir)) {
        return @()
    }

    $vcMsbuildRoot = Join-Path $vsInstallDir "MSBuild\Microsoft\VC"
    $platformToolsetsPaths = @()
    if (Test-Path -LiteralPath $vcMsbuildRoot) {
        $platformToolsetsPaths = @(Get-ChildItem -LiteralPath $vcMsbuildRoot -Directory -ErrorAction SilentlyContinue |
            Where-Object { $_.Name -match '^v\d+$' } |
            ForEach-Object { Join-Path $_.FullName "Platforms\Win32\PlatformToolsets" } |
            Where-Object { Test-Path -LiteralPath $_ })
    }

    foreach ($platformToolsetsPath in $platformToolsetsPaths) {
        $projectToolsetPath = Join-Path $platformToolsetsPath $projectToolset
        if (Test-Path -LiteralPath $projectToolsetPath) {
            return @()
        }
    }

    if ($platformToolsetsPaths.Count -eq 0) {
        return @()
    }

    $fallbackToolset = $platformToolsetsPaths |
        ForEach-Object { Get-ChildItem -LiteralPath $_ -Directory -ErrorAction SilentlyContinue } |
        Where-Object { $_.Name -match '^v\d+$' } |
        Sort-Object Name -Descending |
        Select-Object -First 1 -ExpandProperty Name
    if ([string]::IsNullOrWhiteSpace($fallbackToolset)) {
        return @()
    }

    Write-Host "Using PlatformToolset=$fallbackToolset because $projectToolset is not installed in $vsInstallDir" -ForegroundColor Yellow
    return @("/p:PlatformToolset=$fallbackToolset")
}

$repoRoot = Split-Path -Parent $PSScriptRoot
Push-Location $repoRoot
try {
    $requestedVcpkg = $env:VCPKG_ROOT
    $shouldImportVs = -not (Test-BuildEnvironment) -or
        $Profile -eq "EnterpriseStaticAnalysis" -or
        -not [string]::IsNullOrWhiteSpace($VisualStudioPath)

    if ($shouldImportVs) {
        $vsPath = $VisualStudioPath
        if ([string]::IsNullOrWhiteSpace($vsPath)) {
            $product = if ($Profile -eq "EnterpriseStaticAnalysis") { "Microsoft.VisualStudio.Product.Enterprise" } else { "*" }
            $vswhere = Get-VswherePath
            $vsPath = & $vswhere -latest -products $product -requires Microsoft.Component.MSBuild Microsoft.VisualStudio.Component.VC.Tools.x86.x64 Microsoft.VisualStudio.Component.VC.ATL -property installationPath | Select-Object -First 1
        }
        if ([string]::IsNullOrWhiteSpace($vsPath)) {
            throw "Install Visual Studio with Desktop development with C++, MSVC x86/x64, ATL and the Windows SDK."
        }
        Import-VsDevCmdEnvironment -InstallationPath $vsPath -Arch $VsArch -HostArch $VsHostArch
    }

    if (-not (Test-BuildEnvironment)) {
        throw "msbuild.exe and cl.exe were not found. Run from a Visual Studio Developer PowerShell prompt or let this script import Visual Studio via vswhere."
    }
    $platformToolsetArgs = @(Get-PlatformToolsetArgs -RequestedPlatformToolset $PlatformToolset)
    # VsDevCmd may replace a user-supplied vcpkg with its bundled copy.
    $vcpkg = if ($requestedVcpkg) { $requestedVcpkg } elseif ($env:VCPKG_ROOT) { $env:VCPKG_ROOT }
        else { Join-Path $env:VSINSTALLDIR 'VC\vcpkg' }
    $integration = Join-Path $vcpkg 'scripts\buildsystems\msbuild\vcpkg'
    foreach ($path in @((Join-Path $vcpkg 'vcpkg.exe'), "$integration.props", "$integration.targets")) {
        if (-not (Test-Path -LiteralPath $path -PathType Leaf)) {
            throw "Missing $path. Install the Visual Studio vcpkg component or set VCPKG_ROOT to a bootstrapped checkout."
        }
    }
    $env:VCPKG_ROOT = (Resolve-Path -LiteralPath $vcpkg).Path
    $platformToolsetArgs += "/p:VcpkgRoot=$env:VCPKG_ROOT", "/p:VCLibPackagePath=$integration"

    Invoke-Step -Name "Resource text sanity" -Action {
        & "$PSScriptRoot\check-resource-text.ps1"
    }

    Invoke-Step -Name "Build Debug|Win32" -Action {
        & msbuild ".\locknote2.sln" "/m" "/t:Restore,Build" "/p:Configuration=Debug;Platform=Win32;VcpkgEnableManifest=true" $platformToolsetArgs "/verbosity:minimal"
        if ($LASTEXITCODE -ne 0) { throw "Debug build failed with exit code $LASTEXITCODE" }
    }

    Invoke-Step -Name "Build Release|Win32" -Action {
        & msbuild ".\locknote2.sln" "/m" "/t:Restore,Build" "/p:Configuration=Release;Platform=Win32;VcpkgEnableManifest=true" $platformToolsetArgs "/verbosity:minimal"
        if ($LASTEXITCODE -ne 0) { throw "Release build failed with exit code $LASTEXITCODE" }
    }

    Invoke-Step -Name "Build Release|x64" -Action {
        & msbuild ".\locknote2.sln" "/m" "/t:Restore,Build" "/p:Configuration=Release;Platform=x64;VcpkgEnableManifest=true" $platformToolsetArgs "/verbosity:minimal"
        if ($LASTEXITCODE -ne 0) { throw "x64 Release build failed with exit code $LASTEXITCODE" }
    }

    Invoke-Step -Name "Compiled resource sanity" -Action {
        & "$PSScriptRoot\check-compiled-resources.ps1" -ExePath "Release\LockNote2.exe"
    }

    Invoke-Step -Name "Compiled resource sanity (x64)" -Action {
        & "$PSScriptRoot\check-compiled-resources.ps1" -ExePath "x64\Release\LockNote2.exe"
    }

    $analysisPlatforms = if ($Profile -eq "EnterpriseStaticAnalysis") { @("Win32", "x64") } else { @("Win32") }
    if (-not $SkipCodeAnalysis) {
        foreach ($platform in $analysisPlatforms) {
            Invoke-Step -Name "MSVC Code Analysis (Release|$platform)" -Action {
                & msbuild ".\locknote.vcxproj" "/m" "/t:Rebuild" "/p:Configuration=Release;Platform=$platform;RunCodeAnalysis=true;EnableMicrosoftCodeAnalysis=true;VcpkgEnableManifest=true" $platformToolsetArgs "/verbosity:minimal"
                if ($LASTEXITCODE -ne 0) { throw "Code analysis failed with exit code $LASTEXITCODE" }
            }
        }
    }

    if (-not $SkipCppcheck -and (Get-Command cppcheck -ErrorAction SilentlyContinue)) {
        Invoke-Step -Name "cppcheck" -Action {
            & cppcheck "--std=c++20" "--language=c++" "--platform=win32W" "--enable=warning,style,performance,portability" "--force" "--inline-suppr" "--suppress=missingIncludeSystem" "--quiet" "locknote.cpp" "aeslayer.cpp" "src/LockNote.Core/LockNoteCore.cpp"
            if ($LASTEXITCODE -ne 0) { throw "cppcheck reported issues (exit $LASTEXITCODE)" }
        }
    }

    if (-not $SkipSmoke) {
        foreach ($target in @("Win32", "x64")) {
            Invoke-Step -Name "AES and document contracts ($target)" -Action {
                & ".\$target\Release\LockNote.Tests.exe"
                if ($LASTEXITCODE -ne 0) { throw "$target contracts failed with exit code $LASTEXITCODE" }
            }
            Invoke-Step -Name "Functional UI smoke ($target)" -Action {
                & "$PSScriptRoot\ui-smoke-functional.ps1" -SkipBuild -Platform $target -OutputDir "artifacts\screens\qa-$target"
                if ($LASTEXITCODE -ne 0) { throw "$target functional UI smoke failed with exit code $LASTEXITCODE" }
            }
        }
    }

    Write-Host "QA pipeline completed." -ForegroundColor Green
}
finally {
    Pop-Location
}
