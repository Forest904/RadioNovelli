param(
    [ValidateSet('Run', 'Test')][string]$Action = 'Run',
    [string]$Distribution = 'Ubuntu-24.04'
)
& (Join-Path $PSScriptRoot '../../app/scripts/development/simulator.ps1') @PSBoundParameters
exit $LASTEXITCODE
