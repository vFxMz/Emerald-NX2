# Makes dist-<CODE>-nologo from dist-<CODE>: same files, NROs repacked with icon-nologo.jpg.
# Run right after building that language: the game ELF in build\upstream is the last one built.
# -Variant ball makes dist-<CODE>-ball with icon-ball.jpg instead.
param([Parameter(Mandatory)][ValidateSet('BPEI','BPEE','BPES','BPEF','BPED','BPEJ')][string]$Code,
      [ValidateSet('nologo','ball')][string]$Variant = 'nologo')
$ErrorActionPreference = 'Stop'
$S = $PSScriptRoot
$tool = 'C:\devkitPro\tools\bin\elf2nro.exe'
$tree = Join-Path $S "..\build\upstream-$Code\3ds_port"  # a saved tree of that language, if any
if (-not (Test-Path $tree)) { $tree = Join-Path $S '..\build\upstream\3ds_port' }
$src = Join-Path $S "dist-$Code"
$dst = Join-Path $S "dist-$Code-$Variant"
New-Item -ItemType Directory -Force "$S\loader-$Variant" | Out-Null
$app = Join-Path $dst 'switch\emerald-nx2'

function Get-CodeHash($f) {
    # hash of the program only: everything before the asset section (icon, name, version)
    $b = [IO.File]::ReadAllBytes($f); $a = [BitConverter]::ToUInt32($b, 0x18)
    [BitConverter]::ToString([Security.Cryptography.SHA256]::Create().ComputeHash($b, 0, $a))
}

if (Test-Path $dst) { Remove-Item -LiteralPath $dst -Recurse -Force }
New-Item -ItemType Directory -Path "$dst\switch" -Force | Out-Null
Copy-Item -LiteralPath "$src\switch\emerald-nx2" -Destination "$dst\switch" -Recurse

$icon = "$S\icon-$Variant.jpg"
& $tool "$S\loader\emerald-nx2.elf" "$S\loader-$Variant\emerald-nx2.nro" "--icon=$icon" "--nacp=$S\loader\emerald-nx2.nacp"
if ($LASTEXITCODE) { throw 'elf2nro loader' }
Copy-Item "$S\loader-$Variant\emerald-nx2.nro" "$app\emerald-nx2.nro" -Force
& $tool "$tree\emerald3ds.elf" "$app\emerald-game.nro" "--icon=$icon" "--nacp=$tree\emerald3ds.nacp"
if ($LASTEXITCODE) { throw 'elf2nro game' }

foreach ($n in 'emerald-nx2.nro', 'emerald-game.nro') {
    if ((Get-CodeHash "$app\$n") -ne (Get-CodeHash "$src\switch\emerald-nx2\$n")) { throw "$n : program differs from the original build" }
}

$py = "$env:LOCALAPPDATA\Programs\Python\Python313\python.exe"
& $py -I -c "import shutil,sys; shutil.make_archive(sys.argv[1],'zip',sys.argv[2],'switch')" "$dst\emerald-nx2-$Code-$Variant" $dst
if ($LASTEXITCODE) { throw 'zip' }
"ok: $dst"
