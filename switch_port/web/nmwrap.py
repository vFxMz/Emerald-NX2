"""An `nm` that reads both of the port's ELF kinds: tools/gen_recipe.py takes one
--nm for the GBA reference (ARM) and for the Switch executables (aarch64)."""
import subprocess
import sys

ARM = r"C:\devkitPro\devkitARM\bin\arm-none-eabi-nm.exe"
A64 = r"C:\devkitPro\devkitA64\bin\aarch64-none-elf-nm.exe"

with open(sys.argv[-1], "rb") as f:
    machine = int.from_bytes(f.read(20)[18:20], "little")
sys.exit(subprocess.call([A64 if machine == 0xB7 else ARM] + sys.argv[1:]))
