param(
    [ValidateSet("windows-debug", "windows-release", "windows-relwithdebinfo", "windows-asan", "windows-tests")]
    [string]$Preset = "windows-tests",
    [switch]$Package,
    [switch]$SkipTests
)

$ErrorActionPreference = "Stop"

# Ensure MSVC x64 Developer environment and toolchain tools are on PATH
function Import-MsvcEnv {
    if (Get-Command cl.exe -ErrorAction SilentlyContinue) { return }
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    if (-not (Test-Path $vswhere)) {
        throw "Visual Studio / Build Tools not found. Install VS 2022 Build Tools with C++ workload."
    }
    $vsPath = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    $vcvars = Join-Path $vsPath "VC\Auxiliary\Build\vcvars64.bat"
    if (-not (Test-Path $vcvars)) {
        throw "vcvars64.bat not found under $vsPath"
    }
    $envLines = cmd.exe /s /c "call `"$vcvars`" >nul 2>&1 && set"
    foreach ($line in $envLines) {
        if ($line -match "^([^=]+)=(.*)$") {
            Set-Item -Path "Env:$($matches[1])" -Value $matches[2]
        }
    }
}

Import-MsvcEnv

$extraPaths = @(
    "C:\Program Files\CMake\bin",
    (Join-Path $env:LOCALAPPDATA "Programs\MinGit\cmd"),
    (Join-Path $env:LOCALAPPDATA "Programs\gh\bin"),
    (Split-Path (Get-ChildItem "$env:LOCALAPPDATA\Microsoft\WinGet\Packages" -Filter "ninja.exe" -Recurse -ErrorAction SilentlyContinue | Select-Object -First 1 -ExpandProperty FullName) -ErrorAction SilentlyContinue),
    (Split-Path (Get-ChildItem "C:\Program Files (x86)\Windows Kits\10\bin" -Filter "dxc.exe" -Recurse -ErrorAction SilentlyContinue | Where-Object { $_.FullName -match "\\x64\\dxc\.exe$" } | Select-Object -First 1 -ExpandProperty FullName) -ErrorAction SilentlyContinue),
    "E:\vcpkg"
)
foreach ($p in $extraPaths) {
    if ($p -and (Test-Path $p) -and ($env:PATH -notlike "*$p*")) {
        $env:PATH = "$p;$env:PATH"
    }
}
if (-not $env:VCPKG_ROOT -and (Test-Path "E:\vcpkg")) {
    $env:VCPKG_ROOT = "E:\vcpkg"
}

Write-Host "==> Configuring preset: $Preset"
cmake --preset $Preset
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host "==> Building preset: $Preset"
cmake --build --preset $Preset
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

if (-not $SkipTests -and ($Preset -ne "windows-release")) {
    Write-Host "==> Running tests for preset: $Preset"
    ctest --preset $Preset --output-on-failure
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}

if ($Package) {
    Write-Host "==> Packaging via CPack"
    $buildDir = Join-Path (Get-Location) "build\$Preset"
    cpack --config "$buildDir\CPackConfig.cmake" -B "$buildDir\package"
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}

Write-Host "==> Build complete ($Preset)"
