param(
    [ValidateSet('Run', 'Test')][string]$Action = 'Run',
    [string]$Distribution = 'Ubuntu-24.04'
)
$ErrorActionPreference = 'Stop'
$RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot '../../..')).Path
$LinuxRoot = & wsl.exe -d $Distribution --exec wslpath -a $RepoRoot
if ($LASTEXITCODE -ne 0) { throw "Impossibile aprire WSL ($Distribution)." }
$LinuxRoot = $LinuxRoot.Trim()
# Pass paths as arguments, never interpolate them into shell code.
& wsl.exe -d $Distribution --exec bash "$LinuxRoot/app/scripts/development/simulator-task.sh" $LinuxRoot $Action
exit $LASTEXITCODE
