[CmdletBinding()]
param()

$ErrorActionPreference = 'Stop'
$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path

$forbiddenExts = @(".cpp", ".cc", ".cxx", ".hpp", ".hh", ".hxx")
$excludedDirs = @("third_party", "build", "vcpkg_installed", ".git", ".venv", "dist", "out")

$violations = @()

Get-ChildItem -Path $repoRoot -Recurse -File -Force | ForEach-Object {
    $rel = $_.FullName.Substring($repoRoot.Length).TrimStart('\', '/')
    $norm = $rel -replace '\\', '/'
    $topDir = ($norm -split '/')[0]
    if ($excludedDirs -contains $topDir) {
        return
    }
    $ext = [System.IO.Path]::GetExtension($_.Name)
    # Reject C++ extensions case-insensitively and uppercase .C (C++ convention) case-sensitively
    if (($forbiddenExts -contains $ext.ToLowerInvariant()) -or ($ext -ceq ".C")) {
        $violations += $norm
    }
}

if ($violations.Count -gt 0) {
    Write-Error ("ERROR: Found C++ files outside third_party/:`n" + ($violations -join "`n"))
    exit 1
}

Write-Host "check-no-cpp: PASS (0 C++ files found outside third_party/)" -ForegroundColor Green
exit 0
