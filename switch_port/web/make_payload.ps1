<#
  Switch 2 web builder: one language's recipe, then the payload ZIP.

  .\switch_port\web\make_payload.ps1 -Rom "C:\roms\Smeraldo.gba" -Code it -Version 0.6.1-NX2-r1 `
      -DistFolder switch_port\dist-BPEI-v060-final

  Run it right after a build-from-rom.ps1 of the SAME ROM (it reads that build's
  staged romfs, ELFs and map from build\upstream\3ds_port, and the dist folder's
  NROs). The recipe takes about an hour (gen_recipe is pure Python); the voxel
  precompile about 10 minutes. Output: switch_port\web-dist\ (the payload ZIP
  and web-manifest.json) and switch_port\web-work\ (the recipe, private working
  files). Never publish web-work\ or the ROM.
  For more than one language, run it per language and give the later ones to
  build_switch_payload.py with more --lang options (see its help).
#>
param(
  [Parameter(Mandatory)][string]$Rom,
  [Parameter(Mandatory)][string]$Code,        # en, it, es, fr, de, ja
  [Parameter(Mandatory)][string]$Version,
  [string]$DistFolder,  # holds switch\emerald-nx2\*.nro (not needed with -NoPack)
  [string]$GbaElf = 'C:\dev\gba\pokeemerald\pokeemerald.elf',  # English only
  [switch]$NoPack,      # recipe only: run build_switch_payload.py yourself
  [string]$Upstream     # a saved copy of build\upstream (default: build\upstream itself)
)
$ErrorActionPreference = 'Stop'
$R = (Resolve-Path "$PSScriptRoot\..\..").Path
$U = if ($Upstream) { (Resolve-Path $Upstream).Path } else { "$R\build\upstream" }; $W = "$R\switch_port\web-work"; $H = "$R\switch_port\web"
$py = "$env:LOCALAPPDATA\Programs\Python\Python313\python.exe"
New-Item -ItemType Directory -Force $W, "$R\switch_port\web-dist" | Out-Null
# gen_recipe takes the ROM as one argument: the 8.3 name avoids quoting trouble with spaces.
$romShort = (New-Object -ComObject Scripting.FileSystemObject).GetFile((Resolve-Path $Rom).Path).ShortPath
$stems = @{ it = 'italian'; es = 'spanish'; fr = 'french'; de = 'german'; ja = 'japanese' }
if ($Code -ne 'en' -and -not $stems.ContainsKey($Code)) { throw "Code '$Code' is not wired" }
$nm = "$W\nmwrap.cmd"
Set-Content $nm "@echo off`r`n`"$py`" -I `"$H\nmwrap.py`" %*`r`n" -Encoding ascii
$recipe = "$W\emerald3ds-$Code.recipe"
# The original game's symbols (no ROM contents). Localized: assembled as tools/build_release.py
# does. English: the ELF of a matching pokeemerald build.
if ($Code -eq 'en') { $ref = $GbaElf }
else {
  $ref = "$W\$Code-reference.o"
  & 'C:\devkitPro\devkitARM\bin\arm-none-eabi-as.exe' -o $ref "$U\build\$($stems[$Code])-reference.s"
  if ($LASTEXITCODE) { throw 'assembling the reference failed' }
}

& $py "$R\tools\gen_recipe.py" --romfs "$U\3ds_port\romfs" --rom $romShort --out $recipe --release "v$Version" `
  --elf "$U\3ds_port\emerald3ds.elf" --gba-elf $ref --image-elf "$U\3ds_port\build\gamedata_image.elf" `
  --image-map "$U\3ds_port\build\emerald3ds-image.map" --nm $nm --decomp $U `
  --report "$W\recipe-report-$Code.txt" --max-literal 262144
if ($LASTEXITCODE) { throw 'gen_recipe failed' }
& $py "$H\precompile_py313.py" --recipe $recipe --rom $romShort --port "$U\3ds_port" --report "$W\precompile-$Code.json"
if ($LASTEXITCODE) { throw 'voxel precompile failed' }
& $py "$H\stage_voxelgen.py" "$W\voxelgen" "$U\3ds_port"
if ($NoPack) { return }
$D = Join-Path $R "$DistFolder\switch\emerald-nx2"
& $py "$H\build_switch_payload.py" --lang "$Code|$recipe|$D\emerald-game.nro" --loader-nro "$D\emerald-nx2.nro" `
  --voxelgen "$W\voxelgen" --defaults $D --version $Version --out "$R\switch_port\web-dist"
