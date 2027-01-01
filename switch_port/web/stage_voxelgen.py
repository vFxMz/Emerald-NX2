"""payload/voxelgen: the generator scripts (and what they import) and the two
files they read, as tools/build_release.py stages them. Usage: OUT_DIR"""
import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
sys.path.insert(0, str(ROOT / "tools" / "port_common"))
import build_release as br  # noqa: E402

port = Path(sys.argv[2]) if len(sys.argv) > 2 else ROOT / "build" / "upstream" / "3ds_port"
out = Path(sys.argv[1])
if out.exists():
    shutil.rmtree(out)
scripts, _ = br.local_closure(port / "scripts", br.GENERATORS)
(out / "scripts").mkdir(parents=True)
for name in scripts:
    shutil.copy2(port / "scripts" / name, out / "scripts" / name)
for rel in br.VOXELGEN_FILES:
    dst = out / rel
    dst.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(port / rel, dst)
print("voxelgen:", len(scripts), "scripts in", out)
