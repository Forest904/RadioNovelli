param([string]$Distribution = 'Ubuntu-24.04')
& (Join-Path $PSScriptRoot '../../app/scripts/development/editor.ps1') @PSBoundParameters
exit $LASTEXITCODE
