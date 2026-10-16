param([string]$Distribution = 'Ubuntu-24.04')
$ErrorActionPreference = 'Stop'
$RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot '../..')).Path
$LinuxRoot = & wsl.exe -d $Distribution --exec wslpath -a $RepoRoot
if ($LASTEXITCODE -ne 0) { throw "Impossibile aprire WSL ($Distribution)." }
$LinuxRoot = $LinuxRoot.Trim()
& wsl.exe -d $Distribution --exec python3 "$LinuxRoot/tools/prototype-ui/prepare-editor.py" --check
exit $LASTEXITCODE
