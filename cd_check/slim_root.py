"""
slim_root.py : copy only the central-detector pion histograms (keys containing '/Central/')
from each pion_sel_cd_sidis_<T>_<POL>.root into a small file, for downloading.

Usage: python3 cd_check/slim_root.py [DIR, default /volatile/clas12/mtenorio/clas-framework/cd_check]
Reads  <DIR>/root/pion_sel_cd_sidis_*.root
Writes <DIR>/root_small/pion_sel_cd_sidis_<T>_<POL>_central.root
"""
import sys
from pathlib import Path

import uproot

DIR = Path(sys.argv[1]) if len(sys.argv) > 1 else Path("/volatile/clas12/mtenorio/clas-framework/cd_check")
OUT = DIR / "root_small"
OUT.mkdir(parents=True, exist_ok=True)
for fn in sorted((DIR / "root").glob("pion_sel_cd_sidis_*.root")):
    fin = uproot.open(fn)
    keys = [k for k, c in fin.classnames(recursive=True, cycle=False).items()
            if "/Central/" in k and c.startswith(("TH1", "TH2"))]
    out = OUT / f"{fn.stem}_central.root"
    with uproot.recreate(out) as fout:
        for k in keys:
            fout[k] = fin[k]
    print(f"{fn.name}: {len(keys)} histograms -> {out.name} ({out.stat().st_size / 1e6:.1f} MB)")
