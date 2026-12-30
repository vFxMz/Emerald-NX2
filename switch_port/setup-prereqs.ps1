<#
.SYNOPSIS
  Installs what build-from-rom.ps1 needs to build Emerald NX2 on Windows.

.DESCRIPTION
  Checks each tool and installs only what is missing:
    - Git, Python 3.13 and MSYS2           (winget)
    - Pillow                               (pip)
    - mingw-w64 gcc, make, zip             (MSYS2 pacman)
    - devkitPro (devkitA64, libnx, switch-tools, devkitARM)
                                           (devkitPro's own installer, by hand)
    - ounce-devkit (libounce, OunceVK, libkaihen)
                                           (its install.sh, from the ouncebrew repository)
  Nothing here touches your ROM or any game data.

.PARAMETER DryRun
  Only report what is missing and what would be done.
.PARAMETER Yes
  Do not ask before each install.

.EXAMPLE
  .\switch_port\setup-prereqs.ps1 -DryRun
  .\switch_port\setup-prereqs.ps1
#>
param(
    [string]$DevkitPro = 'C:\devkitPro',
    [switch]$DryRun,
    [switch]$Yes
)

$ErrorActionPreference = 'Stop'
$todo = New-Object System.Collections.Generic.List[string]

function Say($m, $c = 'Gray') { Write-Host $m -ForegroundColor $c }
function Ok($m) { Say "  ok      $m" 'Green' }
function Need($m) { Say "  manca   $m" 'Yellow'; $todo.Add($m) }
function Ask($q) {
    if ($DryRun) { return $false }
    if ($Yes) { return $true }
    return ((Read-Host "$q [s/N]") -match '^(s|si|y|yes)$')
}
function HasWinget { return [bool](Get-Command winget -ErrorAction SilentlyContinue) }
function WingetInstall($id, $label) {
    if (-not (HasWinget)) { Say "  winget non disponibile: installa $label a mano." 'Red'; return }
    if (Ask "Installo $label con winget ($id)?") {
        winget install --id $id -e --accept-package-agreements --accept-source-agreements
    }
}
function FindPython {
    $c = @("$env:LOCALAPPDATA\Programs\Python\Python313\python.exe", 'C:\Program Files\Python313\python.exe') +
         @(Get-Command python.exe -ErrorAction SilentlyContinue | ForEach-Object { $_.Source })
    return $c | Where-Object { $_ -and (Test-Path $_) -and ($_ -notmatch 'WindowsApps') } | Select-Object -First 1
}

Say 'Controllo prerequisiti per Emerald NX2' 'Cyan'

# ---- Git ------------------------------------------------------------------
if (Get-Command git.exe -ErrorAction SilentlyContinue) { Ok 'Git' }
else { Need 'Git'; WingetInstall 'Git.Git' 'Git' }

# ---- Python 3.13 + Pillow -------------------------------------------------
$py = FindPython
if ($py) { Ok "Python ($py)" }
else {
    Need 'Python 3.13'; WingetInstall 'Python.Python.3.13' 'Python 3.13'
    $py = FindPython
}
if ($py) {
    if ((& $py -c "import PIL; print('ok')" 2>$null) -eq 'ok') { Ok 'Pillow' }
    else {
        Need 'Pillow'
        if (Ask 'Installo Pillow con pip?') { & $py -m pip install --user pillow }
    }
}

# ---- MSYS2 + mingw gcc / make / zip ----------------------------------------
$msys = @('C:\msys64', "$DevkitPro\msys2") | Where-Object { Test-Path "$_\usr\bin\bash.exe" } | Select-Object -First 1
if (-not $msys) {
    Need 'MSYS2'; WingetInstall 'MSYS2.MSYS2' 'MSYS2'
    $msys = @('C:\msys64', "$DevkitPro\msys2") | Where-Object { Test-Path "$_\usr\bin\bash.exe" } | Select-Object -First 1
}
if ($msys) {
    Ok "MSYS2 ($msys)"
    $haveGcc = Test-Path "$msys\mingw64\bin\gcc.exe"
    $haveMake = (Test-Path "$msys\usr\bin\make.exe") -or (Test-Path "$msys\mingw64\bin\make.exe")
    $haveZip = Test-Path "$msys\usr\bin\zip.exe"
    if ($haveGcc -and $haveMake -and $haveZip) { Ok 'gcc, make, zip (MSYS2)' }
    else {
        Need 'MSYS2: mingw-w64-x86_64-gcc, make, zip'
        if (Ask 'Installo gcc, make e zip in MSYS2 con pacman?') {
            & "$msys\usr\bin\bash.exe" -lc 'pacman -Sy --noconfirm --needed mingw-w64-x86_64-gcc make zip'
        }
    }
}

# ---- devkitPro -------------------------------------------------------------
$haveDkp = Test-Path "$DevkitPro\devkitA64\bin\aarch64-none-elf-gcc.exe"
$dkpBash = "$DevkitPro\msys2\usr\bin\bash.exe"
if (-not (Test-Path $dkpBash)) {
    Need "devkitPro in $DevkitPro (installer ufficiale)"
    Say '  Scarica ed esegui l''installer da https://github.com/devkitPro/installer/releases' 'Yellow'
    Say '  (devkitProUpdater-*.exe). Lascia il percorso C:\devkitPro; scegli almeno Switch Development.' 'Yellow'
    Say '  Poi rilancia questo script: aggiungera'' i pacchetti mancanti.' 'Yellow'
}
else {
    Ok "devkitPro ($DevkitPro)"
    if ($haveDkp -and (Test-Path "$DevkitPro\devkitARM\bin") -and (Test-Path "$DevkitPro\libnx\include\switch.h")) {
        Ok 'devkitA64, devkitARM, libnx'
    }
    else {
        Need 'devkitPro: switch-dev (devkitA64, libnx, switch-tools) e devkitARM'
        if (Ask 'Installo switch-dev e devkitARM con il pacman di devkitPro?') {
            & $dkpBash -lc 'pacman -Sy --noconfirm; pacman -S --noconfirm --needed switch-dev devkitARM'
        }
    }

    # ---- ounce-devkit --------------------------------------------------------
    if (Test-Path "$DevkitPro\libounce\switch2_rules") { Ok 'ounce-devkit (libounce)' }
    else {
        Need 'ounce-devkit (libounce, OunceVK, libkaihen)'
        $url = 'https://github.com/ouncebrew/ounce-devkit/archive/refs/heads/main.zip'
        Say "  Scarichero' $url ed eseguiro' il suo install.sh in MSYS2 di devkitPro." 'Yellow'
        Say '  L''install.sh aggiunge al pacman il repository https://pkg.ouncebrew.org e la sua chiave di firma.' 'Yellow'
        if (Ask 'Installo ounce-devkit?') {
            $tmp = Join-Path $env:TEMP 'ounce-devkit-setup'
            Remove-Item $tmp -Recurse -Force -ErrorAction SilentlyContinue
            New-Item -ItemType Directory -Path $tmp | Out-Null
            $zip = Join-Path $tmp 'ounce-devkit.zip'
            Invoke-WebRequest $url -OutFile $zip -UseBasicParsing
            Expand-Archive $zip -DestinationPath $tmp -Force
            $dir = Get-ChildItem $tmp -Directory | Where-Object { Test-Path "$($_.FullName)\install.sh" } | Select-Object -First 1
            if (-not $dir) { throw 'install.sh non trovato nello zip di ounce-devkit' }
            $fso = New-Object -ComObject Scripting.FileSystemObject
            $short = $fso.GetFolder($dir.FullName).ShortPath
            $unix = '/' + $short.Substring(0, 1).ToLower() + $short.Substring(2).Replace('\', '/')
            & $dkpBash -lc "cd '$unix' && sh install.sh"
        }
    }
}

# ---- Summary ---------------------------------------------------------------
Write-Host ''
if ($todo.Count -eq 0) {
    Say 'Tutto a posto. Ora puoi lanciare:  .\switch_port\build-from-rom.ps1 -Rom <tua ROM>' 'Green'
}
elseif ($DryRun) {
    Say ("Mancano {0} cose (modalita' -DryRun, non ho installato niente):" -f $todo.Count) 'Yellow'
    $todo | ForEach-Object { Say "  - $_" 'Yellow' }
}
else {
    Say 'Rilancia lo script per verificare che ora sia tutto a posto:' 'Yellow'
    Say '  .\switch_port\setup-prereqs.ps1 -DryRun'
}
