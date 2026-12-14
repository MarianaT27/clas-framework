"""
slim_fd_vz.py : copy the FD pion Vz histograms (raw and corrected, vs sector) from the pion_analysis
outputs into small files, for downloading.

Usage: python3 cd_check/slim_fd_vz.py [SRC, default /volatile/clas12/mtenorio/pi0/ib_check/pion]
Reads  <SRC>/root/pion_ana_<T>_<POL>.root, PionAnalysis/Pi{Plus,Minus}/vz_raw_vs_sector_fine, vz_corr_vs_sector
Writes /volatile/clas12/mtenorio/clas-framework/cd_check/root_small/pion_ana_<T>_<POL>_fdvz.root
"""
import sys
from pathlib import Path

import uproot

SRC = Path(sys.argv[1]) if len(sys.argv) > 1 else Path("/volatile/clas12/mtenorio/pi0/ib_check/pion")
OUT = Path("/volatile/clas12/mtenorio/clas-framework/cd_check/root_small")
OUT.mkdir(parents=True, exist_ok=True)
WANT = ("vz_raw_vs_sector_fine", "vz_corr_vs_sector")
for fn in sorted((SRC / "root").glob("pion_ana_*_*.root")):
    fin = uproot.open(fn)
    keys = [k for k, c in fin.classnames(recursive=True, cycle=False).items()
            if "/Pi" in k and k.endswith(WANT) and c.startswith("TH2")]
    out = OUT / f"{fn.stem}_fdvz.root"
    with uproot.recreate(out) as fout:
        for k in keys:
            fout[k] = fin[k]
    print(f"{fn.name}: {len(keys)} histograms -> {out.name} ({out.stat().st_size / 1e6:.1f} MB)")
