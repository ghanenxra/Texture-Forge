[CmdletBinding()]
param(
    [ValidateSet("windows-debug", "windows-release", "windows-relwithdebinfo", "windows-asan", "windows-clangcl", "windows-tests")]
    [string]$Preset = "windows-tests",
    [switch]$Package,
    [switch]$Analyze,
    [switch]$CheckFormat,
    [switch]$SkipConfigure
)

$ErrorActionPreference = 'Stop'
$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
Set-Location $repoRoot

$env:PATH = "$env:LOCALAPPDATA\Microsoft\WinGet\Packages\Ninja-build.Ninja_Microsoft.Winget.Source_8wekyb3d8bbwe;C:\Program Files\CMake\bin;$env:LOCALAPPDATA\Programs\MinGit\cmd;$env:LOCALAPPDATA\Programs\gh\bin;$env:PATH"

$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
if (-not (Test-Path $vswhere)) {
    throw "vswhere.exe not found; Visual Studio 2022 Build Tools / Desktop C++ required."
}
$vcRoot = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vcRoot) {
    throw "Visual Studio C/C++ x64 toolchain not found."
}

$env:PATH = "$vcRoot\VC\Tools\Llvm\x64\bin;$env:PATH"
if (-not $env:VCPKG_ROOT -and (Test-Path "E:\vcpkg\vcpkg.exe")) {
    $env:VCPKG_ROOT = "E:\vcpkg"
}

Write-Host "==> Checking pure-C17 repository boundary" -ForegroundColor Cyan
& (Join-Path $PSScriptRoot "check-no-cpp.ps1")
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

if ($CheckFormat) {
    Write-Host "==> Checking clang-format across src/, tools/, tests/, shaders/" -ForegroundColor Cyan
    $fmtFiles = Get-ChildItem -Path "src", "tools", "tests", "shaders" -Recurse -File -Include *.c,*.h,*.hlsl,*.hlsli | Select-Object -ExpandProperty FullName
    if ($fmtFiles) {
        clang-format --dry-run --Werror $fmtFiles
        if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    }
}

$extraCfg = ""
if ($Analyze) {
    $extraCfg = " -DTF_ENABLE_ANALYZE=ON"
}

$vcvars = Join-Path $vcRoot "VC\Auxiliary\Build\vcvars64.bat"
$cfgCmd = if ($SkipConfigure) { "rem skip configure" } else { "cmake --preset $Preset$extraCfg" }
$buildCmd = "cmake --build --preset $Preset"

Write-Host "==> Configuring & Building preset: $Preset" -ForegroundColor Cyan
$fullCmd = "call `"$vcvars`" >nul && $cfgCmd && $buildCmd"
cmd /c $fullCmd
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

$buildDir = Join-Path $repoRoot "build\$Preset"
if ($Preset -in @("windows-tests", "windows-debug", "windows-asan", "windows-clangcl")) {
    Write-Host "==> Running CTest (headless D3D12 WARP + C17 suites) for $Preset" -ForegroundColor Cyan
    cmd /c "call `"$vcvars`" >nul && ctest --preset $Preset --output-on-failure"
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}

if ($Package -and $Preset -eq "windows-release") {
    Write-Host "==> Packaging via CPack" -ForegroundColor Cyan
    Push-Location $buildDir
    try {
        cpack -C Release
        if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    } finally {
        Pop-Location
    }
}

Write-Host "==> Build complete ($Preset)" -ForegroundColor Green
