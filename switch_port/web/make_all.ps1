# Both recipes (English, Italian), then the two-language payload twice: with the logo
# icons (web-dist) and with the gem icon (web-dist-nologo).
# Needs: dist-BPEI, dist-BPEE and their -nologo copies, the Italian build tree saved as
# build\upstream-BPEI and the English one as the current build\upstream.
$ErrorActionPreference = 'Stop'
$R = (Resolve-Path "$PSScriptRoot\..\..").Path
$S = "$R\switch_port"; $W = "$S\web-work"; $H = "$S\web"
$py = "$env:LOCALAPPDATA\Programs\Python\Python313\python.exe"
$version = '0.6.1-NX2-r1-hotfix'
function Say($m) { "{0:HH:mm} {1}" -f (Get-Date), $m }

function Invoke-Recipe($code, $rom) {
    Say "ricetta $code"
    powershell -NoProfile -ExecutionPolicy Bypass -File "$H\make_payload.ps1" -Rom $rom -Code $code -Version $version -NoPack
    if ($LASTEXITCODE) { throw "ricetta $code fallita" }
}

# make_payload reads build\upstream: swap the Italian tree in, and always swap it back.
if (-not (Test-Path "$R\build\upstream-BPEI")) { throw 'manca build\upstream-BPEI' }
Rename-Item "$R\build\upstream" 'upstream-BPEE'
try {
    Rename-Item "$R\build\upstream-BPEI" 'upstream'
    try { Invoke-Recipe 'it' 'C:\dev\roms\Pokemon - Versione Smeraldo (Italy).gba' }
    finally { Rename-Item "$R\build\upstream" 'upstream-BPEI' }
} finally { Rename-Item "$R\build\upstream-BPEE" 'upstream' }

Invoke-Recipe 'en' 'C:\dev\roms\Pokemon - Emerald Version (USA, Europe).gba'

foreach ($v in @(@{dist = ''; out = 'web-dist'}, @{dist = '-nologo'; out = 'web-dist-nologo'})) {
    Say "pacchetto $($v.out)"
    $en = "$S\dist-BPEE$($v.dist)\switch\emerald-nx2"
    $it = "$S\dist-BPEI$($v.dist)\switch\emerald-nx2"
    New-Item -ItemType Directory -Force "$S\$($v.out)" | Out-Null
    & $py "$H\build_switch_payload.py" --lang "en|$W\emerald3ds-en.recipe|$en\emerald-game.nro" `
        --lang "it|$W\emerald3ds-it.recipe|$it\emerald-game.nro" --loader-nro "$en\emerald-nx2.nro" `
        --voxelgen "$W\voxelgen" --defaults $en --version $version --out "$S\$($v.out)"
    if ($LASTEXITCODE) { throw "pacchetto $($v.out) fallito" }
}
Say 'FINITO'
