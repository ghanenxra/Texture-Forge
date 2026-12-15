[CmdletBinding()]
param(
    [string]$CommitMessage = ""
)

$ErrorActionPreference = 'Stop'
$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
Set-Location $repoRoot

$env:PATH = "$env:LOCALAPPDATA\Programs\MinGit\cmd;$env:LOCALAPPDATA\Programs\gh\bin;$env:PATH"

powershell -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot "build.ps1") -Preset windows-tests -CheckFormat
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

git status -sb
git diff --stat

if ($CommitMessage) {
    git add -A
    git commit -m $CommitMessage
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    $branch = (git rev-parse --abbrev-ref HEAD).Trim()
    git push origin $branch --follow-tags
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}
