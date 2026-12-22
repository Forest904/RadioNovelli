param([string]$Distribution = 'Ubuntu-24.04')
$ErrorActionPreference = 'Stop'
$RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot '../../..')).Path
$UiRoot = Join-Path $RepoRoot 'firmware/ui-prototype'
$DepsRoot = Join-Path $UiRoot 'deps'
$FontTools = Join-Path $UiRoot 'font-tools'
New-Item -ItemType Directory -Force $DepsRoot, $FontTools | Out-Null
function Verify-Hash([string]$Path, [string]$Expected) {
    if ((Get-FileHash -Algorithm SHA256 -LiteralPath $Path).Hash.ToLowerInvariant() -ne $Expected) {
        throw "Dependency hash mismatch: $Path"
    }
}
$Archives = @(
    @('lvgl-9.3.0.tar.gz', 'https://codeload.github.com/lvgl/lvgl/tar.gz/refs/tags/v9.3.0', '4933becfd3603b29158a5d04138139582836ef2bc17beb6c39dccda9cb0d32e7'),
    @('SDL2-2.30.0.tar.gz', 'https://www.libsdl.org/release/SDL2-2.30.0.tar.gz', '36e2e41557e0fa4a1519315c0f5958a87ccb27e25c51776beb6f1239526447b0')
)
foreach ($Archive in $Archives) {
    $Destination = Join-Path $DepsRoot $Archive[0]
    if (-not (Test-Path -LiteralPath $Destination)) {
        Invoke-WebRequest -UseBasicParsing -Uri $Archive[1] -OutFile $Destination
    }
    Verify-Hash $Destination $Archive[2]
}
$LinuxDeps = & wsl -d $Distribution --exec /usr/bin/wslpath -a $DepsRoot
if ($LASTEXITCODE -ne 0) { throw 'Cannot resolve WSL dependency path' }
$LinuxDeps = $LinuxDeps.Trim()
if (-not (Test-Path (Join-Path $DepsRoot 'DejaVuSans.ttf'))) {
    & wsl -d $Distribution --exec /usr/bin/cp /usr/share/fonts/truetype/dejavu/DejaVuSans.ttf "$LinuxDeps/DejaVuSans.ttf"
    if ($LASTEXITCODE -ne 0) { throw 'Requires fonts-dejavu-core 2.37-8 in WSL' }
}
Verify-Hash (Join-Path $DepsRoot 'DejaVuSans.ttf') 'ae7b7855e115a5966d8b1b3f80f254ccc117ec86f9965e202ee2940453837280'
& wsl -d $Distribution --exec /usr/bin/cp /usr/share/doc/fonts-dejavu-core/copyright "$LinuxDeps/DejaVu-LICENSE.txt"
if ($LASTEXITCODE -ne 0) { throw 'Missing font licence' }
Copy-Item -LiteralPath (Join-Path $PSScriptRoot '../../resources/resources/font-tools/package.json'), (Join-Path $PSScriptRoot '../../resources/resources/font-tools/package-lock.json') -Destination $FontTools
& npm.cmd ci --ignore-scripts --no-audit --no-fund --prefix $FontTools
if ($LASTEXITCODE -ne 0) { throw 'Font tool installation failed' }
Push-Location $DepsRoot
try {
    $FontHashes = @{
        18 = 'aa0b21826de5a7296ee3d678189d622b3abb81aeeb335cbe7910d7a8f0f0ebfd'
        21 = '9633f9acb3ba509b33b035c0a75d6e3d93946c777912dc846b6363aa81273cfa'
        28 = '648fda11c8c113c18a482e8011533a828f37f619d2e9c1dd6d9128f51c39628e'
    }
    foreach ($Size in @(18,21,28)) {
        & node (Join-Path $FontTools 'node_modules/lv_font_conv/lv_font_conv.js') --font DejaVuSans.ttf --range '0x20-0x7e,0xa0-0xff,0x2022,0x2026,0x2039,0x203a,0x2302,0x25a0,0x25c9,0x266b,0x2699' --size $Size --bpp 4 --no-compress --no-prefilter --format lvgl --lv-font-name "radio_font_$Size" --output "radio_font_$Size.c"
        if ($LASTEXITCODE -ne 0) { throw "Font generation failed: $Size" }
        Verify-Hash "radio_font_$Size.c" $FontHashes[$Size]
    }
} finally { Pop-Location }
Write-Output "Verified dependencies and generated fonts: $DepsRoot"
