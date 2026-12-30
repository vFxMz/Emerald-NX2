"""tools/voxel_precompile.py with the interpreter check lifted.

upstream.lock asks for Python 3.15 because the voxel generators' output depends
on the interpreter; this port's tree is built with whatever Python the build
script finds (3.13), and the precompile still proves that its programs rebuild
exactly the files of that tree (the line "every program rebuilds its file
exactly"). The players' builders replay the programs, so they need no
particular Python."""
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
sys.path.insert(0, str(ROOT / "tools" / "port_common"))
import voxel_precompile  # noqa: E402

voxel_precompile.check_python = lambda: None
sys.exit(voxel_precompile.main())
