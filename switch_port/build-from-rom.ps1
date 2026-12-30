<#
.SYNOPSIS
  Builds Emerald NX2 (Switch 2) from your own Pokemon Emerald ROM.

.DESCRIPTION
  Nothing from the game is downloaded or shipped: the ROM you give is read
  locally, its language is detected from the GBA header, and the loader, the
  game (emerald-game.nro) and the data pack (emerald3ds.pak) are all built on
  this PC. The result is switch_port\dist\switch\ (+ emerald-nx.zip), to copy
  to the root of the SD card. Do not share those files: they contain game data.

  Supported ROMs (header game code): BPEE (USA/English), BPES (Spanish),
  BPEF (French), BPEI (Italian), BPED (German), BPEJ (Japanese).

.EXAMPLE
  .\switch_port\build-from-rom.ps1 -Rom "C:\roms\Smeraldo.gba"
  .\switch_port\build-from-rom.ps1 -Rom "C:\roms\Emerald.gba" -CheckOnly
#>
param(
    [Parameter(Mandatory = $true)][string]$Rom,
    [string]$DevkitPro = $(if ($env:DEVKITPRO -and (Test-Path $env:DEVKITPRO)) { $env:DEVKITPRO } else { 'C:\devkitPro' }),
    [int]$Jobs = 4,
    # Output folder. Default: switch_port\dist-<game code> (one per language, so builds do not overwrite each other).
    [string]$Out = '',
    [switch]$Clean,
    # Skip the download of the HGSS follower sprites (the follower option then shows nothing).
    [switch]$NoFollowers,
    [switch]$CheckOnly
)

$ErrorActionPreference = 'Stop'
$Root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path

function Fail($msg) { Write-Host "ERRORE: $msg" -ForegroundColor Red; exit 1 }
function ShortPath($p) {
    # Short 8.3 form: the build passes these paths through make, which dislikes spaces.
    $fso = New-Object -ComObject Scripting.FileSystemObject
    if (Test-Path -LiteralPath $p -PathType Container) { return $fso.GetFolder($p).ShortPath }
    return $fso.GetFile($p).ShortPath
}
function ToMsys($p) { return '/' + $p.Substring(0, 1).ToLower() + $p.Substring(2).Replace('\', '/') }

# ---- 1. The ROM ------------------------------------------------------------
if (-not (Test-Path -LiteralPath $Rom -PathType Leaf)) { Fail "ROM non trovata: $Rom" }
$Rom = (Resolve-Path -LiteralPath $Rom).Path
$info = Get-Item -LiteralPath $Rom
if ($info.Length -ne 16777216) {
    Fail ("la ROM deve essere di 16 MiB (16777216 byte), questa e' di {0}. Serve una ROM pulita e non modificata." -f $info.Length)
}
$fs = [IO.File]::OpenRead($Rom)
try {
    $head = New-Object byte[] 0xB0
    [void]$fs.Read($head, 0, $head.Length)
} finally { $fs.Dispose() }
$title = [Text.Encoding]::ASCII.GetString($head, 0xA0, 12).TrimEnd([char]0)
$code = [Text.Encoding]::ASCII.GetString($head, 0xAC, 4)

$flags = @{ 'BPEE' = ''; 'BPES' = '--spanish-rom'; 'BPEF' = '--french-rom';
            'BPEI' = '--italian-rom'; 'BPED' = '--german-rom'; 'BPEJ' = '--japanese-rom' }
$names = @{ 'BPEE' = 'English (USA)'; 'BPES' = 'Spanish'; 'BPEF' = 'French';
            'BPEI' = 'Italian'; 'BPED' = 'German'; 'BPEJ' = 'Japanese' }
if (-not $flags.ContainsKey($code)) {
    Fail ("codice gioco '$code' (titolo '$title') non supportato. ROM accettate: " + ($flags.Keys -join ', ') +
          '. Pokemon Smeraldo/Emerald/Emeraude/Esmeralda/Smaragd, versione pulita.')
}
Write-Host ("ROM: {0} - {1} ({2})" -f $info.Name, $names[$code], $code) -ForegroundColor Green
$OutDir = if ($Out) { if ([IO.Path]::IsPathRooted($Out)) { [IO.Path]::GetFullPath($Out) } else { [IO.Path]::GetFullPath((Join-Path (Get-Location).Path $Out)) } } else { Join-Path $Root "switch_port\dist-$code" }
$ZipName = "emerald-nx2-$code.zip"
Write-Host "Output: $OutDir" -ForegroundColor Green

# ---- 2. Tools --------------------------------------------------------------
$missing = @()
if (-not (Test-Path "$DevkitPro\devkitA64\bin\aarch64-none-elf-gcc.exe")) { $missing += "devkitA64 in $DevkitPro (devkitPro: devkitA64, libnx, switch-tools)" }
if (-not (Test-Path "$DevkitPro\devkitARM\bin")) { $missing += "devkitARM in $DevkitPro" }
if (-not (Test-Path "$DevkitPro\libounce\switch2_rules")) { $missing += "ounce-devkit (libounce, libkaihen, OunceVK) in $DevkitPro" }

$bash = @('C:\msys64\usr\bin\bash.exe', "$DevkitPro\msys2\usr\bin\bash.exe") | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $bash) { $missing += 'MSYS2 (bash, make, zip, mingw-w64 gcc)' }
$msysRoot = if ($bash) { Split-Path (Split-Path (Split-Path $bash)) } else { $null }  # ...\usr\bin\bash.exe -> MSYS2 root
if ($msysRoot -and -not (Test-Path "$msysRoot\mingw64\bin\gcc.exe")) { $missing += 'MSYS2 mingw-w64-x86_64-gcc (pacman -S mingw-w64-x86_64-gcc make zip)' }

$py = @("$env:LOCALAPPDATA\Programs\Python\Python313\python.exe") + @(
    (Get-Command python.exe -ErrorAction SilentlyContinue | ForEach-Object { $_.Source })) |
    Where-Object { $_ -and (Test-Path $_) -and ($_ -notmatch 'WindowsApps') } | Select-Object -First 1
if (-not $py) { $missing += 'Python 3.13' }
elseif ((& $py -c "import PIL; print('ok')" 2>$null) -ne 'ok') { $missing += "Pillow (`"$py`" -m pip install pillow)" }

# Prefer Git for Windows over the git inside an MSYS2 tree: that directory also holds
# bash, make and the MSYS runtime, which must not shadow the ones the build uses.
$gits = @(Get-Command git.exe -All -ErrorAction SilentlyContinue)
$git = ($gits | Where-Object { $_.Source -notmatch '\\msys' } | Select-Object -First 1)
if (-not $git) { $git = $gits | Select-Object -First 1 }
if (-not $git) { $missing += 'Git for Windows' }

if ($missing.Count -gt 0) {
    Write-Host 'Mancano questi prerequisiti:' -ForegroundColor Yellow
    $missing | ForEach-Object { Write-Host "  - $_" }
    Write-Host 'Puoi installarli con:  .\switch_port\setup-prereqs.ps1' -ForegroundColor Yellow
    exit 1
}
Write-Host "Strumenti ok (devkitPro: $DevkitPro, Python: $py)" -ForegroundColor Green
if ($CheckOnly) { Write-Host 'Controllo finito, nessuna build lanciata (-CheckOnly).'; exit 0 }

# ---- 3. Build --------------------------------------------------------------
New-Item -ItemType Directory -Path $OutDir -Force | Out-Null
$distM = ToMsys (ShortPath $OutDir)
$dkp = ToMsys (ShortPath $DevkitPro)
$rootM = ToMsys (ShortPath $Root)
$pyM = ToMsys (ShortPath $py)
$romM = ToMsys (ShortPath $Rom)
$gitM = ToMsys (ShortPath (Split-Path $git.Source))
$romArg = if ($flags[$code]) { "$($flags[$code]) '$romM'" } else { '' }
$cleanArg = if ($Clean) { '--clean' } else { '' }

$script = @"
set -e
export MSYSTEM=MINGW64
export DEVKITPRO=$dkp DEVKITARM=$dkp/devkitARM DEVKITA64=$dkp/devkitA64
export PATH=/mingw64/bin:$dkp/devkitARM/bin:$dkp/devkitA64/bin:$dkp/tools/bin:`$PATH:${gitM}
cd '$rootM'
echo '== bootstrap =='
'$pyM' tools/bootstrap.py $cleanArg $romArg -j$Jobs --python '$pyM'
echo '== build =='
DIST_DIR='$distM' ZIP_NAME='$ZipName' PYTHON='$pyM' JOBS=$Jobs bash switch_port/build_switch.sh
"@
$log = Join-Path $Root 'switch_port\build-from-rom.log'
Write-Host "Build in corso (circa 10-15 minuti la prima volta). Log: $log"
$tmp = Join-Path $env:TEMP 'emerald-nx2-build.sh'
[IO.File]::WriteAllText($tmp, ($script -replace "`r`n", "`n"), (New-Object Text.UTF8Encoding($false)))
# Run through cmd so that stderr (make warnings, for one) is merged before PowerShell
# sees it: with $ErrorActionPreference='Stop', a native command's stderr would abort the script.
$oldEnc = [Console]::OutputEncoding
[Console]::OutputEncoding = New-Object Text.UTF8Encoding($false)
$ErrorActionPreference = 'Continue'
& $env:ComSpec /c ('""{0}" -l "{1}" 2>&1"' -f (ShortPath $bash), (ToMsys (ShortPath $tmp))) | Tee-Object -FilePath $log
$buildExit = $LASTEXITCODE
$ErrorActionPreference = 'Stop'
[Console]::OutputEncoding = $oldEnc
if ($buildExit -ne 0) { Fail "build fallita (codice $buildExit). Vedi $log" }

$zip = Join-Path $OutDir $ZipName

# ---- 4. Follower sprites (optional) ----------------------------------------
# HeartGold/SoulSilver sprites and messages: downloaded here, checked by SHA-256, converted,
# and only the text of the ROM's language is kept. Without them there is no follower.
if (-not $NoFollowers) {
    $lang = @{ 'BPEE' = 'en'; 'BPES' = 'es'; 'BPEF' = 'fr'; 'BPEI' = 'it'; 'BPED' = 'de'; 'BPEJ' = 'en' }[$code]
    $work = Join-Path $env:TEMP 'emerald-nx2-followers'
    Remove-Item -LiteralPath $work -Recurse -Force -ErrorAction SilentlyContinue
    New-Item -ItemType Directory -Path $work -Force | Out-Null
    Write-Host "Scarico gli sprite del follower (circa 15 MB, testi: $lang)..."
    & $py (Join-Path $Root 'builder\emerald3ds_builder\followers.py') --out $work
    if ($LASTEXITCODE -ne 0 -or -not (Test-Path "$work\followers\text\$lang.bin")) {
        Write-Host 'Follower non scaricati (offline?): il gioco funziona, ma senza compagno. Riprova con la rete attiva.' -ForegroundColor Yellow
    } else {
        $fdst = Join-Path $OutDir 'switch\emerald-nx2\followers'
        Remove-Item -LiteralPath $fdst -Recurse -Force -ErrorAction SilentlyContinue
        New-Item -ItemType Directory -Path "$fdst\text" -Force | Out-Null
        Copy-Item "$work\followers\mon" "$fdst\mon" -Recurse
        Copy-Item "$work\followers\text\$lang.bin" "$fdst\text\$lang.bin"
        Copy-Item "$work\followers\sources.txt" "$fdst\sources.txt"
        # Add them to the zip too (forward-slash entry names, as the SD card layout).
        if (Test-Path $zip) {
            $pyAdd = "import sys,zipfile,os`nz=zipfile.ZipFile(sys.argv[1],'a',zipfile.ZIP_DEFLATED)`nb=sys.argv[2]`nn=set(z.namelist())`nfor d,_,fs in os.walk(os.path.join(b,'switch','emerald-nx2','followers')):`n for f in fs:`n  p=os.path.join(d,f); a=os.path.relpath(p,b).replace(os.sep,'/')`n  if a not in n: z.write(p,a)`nz.close()"
            & $py -I -c $pyAdd $zip $OutDir
        }
        Write-Host "Follower ($lang) aggiunti in switch\emerald-nx2\followers" -ForegroundColor Green
    }
    Remove-Item -LiteralPath $work -Recurse -Force -ErrorAction SilentlyContinue
}

Write-Host ''
Write-Host 'Fatto.' -ForegroundColor Green
Write-Host "Copia la cartella 'switch' di $OutDir nella root della SD (oppure usa $zip)."
Write-Host 'Questi file contengono dati del gioco: usali solo per te, non ridistribuirli.' -ForegroundColor Yellow
