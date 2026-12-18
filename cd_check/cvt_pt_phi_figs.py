"""
cvt_pt_phi_figs.py : p_T vs phi for central-detector (CD) charged pions before any pion cut, as in Fig. 8 of the
RG-A two-pion paper (arXiv:2609.19395, CD protons), with the CVT layer-12 phi windows of the cut drawn.

Usage (from the clas-framework folder, after run_ib_pion.sh CENTRAL=1 SIDIS=1 with patch v5.3):
    python3 cd_check/cvt_pt_phi_figs.py [DIR, default /volatile/clas12/mtenorio/clas-framework/cd_check]

Reads   <DIR>/root/pion_sel_cd_sidis_<T>_<POL>.root, before any pion cut, p_T = p sin(theta) at the vertex:
          Pion/Pi{Plus,Minus}/Central/phi_vs_pt         vertex phi (-180 to 180 deg, 1 deg) vs p_T (0 to 2 GeV, 0.02 GeV)
          Pion/Pi{Plus,Minus}/Central/cvt_phi12_vs_pt   phi at CVT layer 12 (0 to 360 deg, 1 deg) vs p_T
Writes  <DIR>/cvt_pt_phi/
          pt_vs_phi_<species>.png/.pdf         vertex phi (as the paper's Fig. 8); rows LD2, CxC, CuSn; columns OB, IB
          pt_vs_cvt_phi12_<species>.png/.pdf   phi at layer 12, same layout; red dashed = edges of the layer-12 phi
                                               windows of that charge (PionSelectionAlg::pass_cvt_fiducial_cut)
          counts per bin, log color scale, 2D histograms rasterized.
"""
import sys
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np
import uproot
from matplotlib.colors import LogNorm

DIR = Path(sys.argv[1]) if len(sys.argv) > 1 else Path("/volatile/clas12/mtenorio/clas-framework/cd_check")
OUT = DIR / "cvt_pt_phi"
OUT.mkdir(parents=True, exist_ok=True)
TARGETS = ["LD2", "CxC", "CuSn"]
POLS = ["OB", "IB"]
SPECIES = {"PiMinus": r"$\pi^-$", "PiPlus": r"$\pi^+$"}
# layer-12 phi windows rejected by the cut, per charge (PionSelectionAlg::pass_cvt_fiducial_cut, v5.17: 3 OB runs per target)
PHI_WINDOWS = {"PiMinus": [(11.2, 28.4), (135.0, 151.8), (258.5, 271.7)],
               "PiPlus": [(26.7, 38.9), (121.8, 131.7), (150.0, 165.3), (266.8, 286.6)]}


def find(f, suffix):
    for k in f.keys(recursive=True, cycle=False):
        if k.endswith(suffix):
            return f[k]
    return None


_files = {}


def hist(t, pol, path):
    fn = DIR / "root" / f"pion_sel_cd_sidis_{t}_{pol}.root"
    if not fn.exists():
        return None
    if fn not in _files:
        _files[fn] = uproot.open(fn)
    return find(_files[fn], path)


for sp, sp_tex in SPECIES.items():
    for key, name, xlabel, xlim, windows in (
            ("phi_vs_pt", "pt_vs_phi", r"$\phi$ at the vertex [deg]", (-180, 180), False),
            ("cvt_phi12_vs_pt", "pt_vs_cvt_phi12", r"$\phi$ at CVT layer 12 [deg]", (0, 360), True)):
        fig, axs = plt.subplots(len(TARGETS), len(POLS), figsize=(12, 3.4 * len(TARGETS)), squeeze=False)
        for i, t in enumerate(TARGETS):
            for j, pol in enumerate(POLS):
                ax = axs[i, j]
                h = hist(t, pol, f"Pion/{sp}/Central/{key}")
                if h is None:
                    ax.text(0.5, 0.5, f"no {key}", ha="center", transform=ax.transAxes)
                    continue
                v, xe, ye = h.values(), h.axis(0).edges(), h.axis(1).edges()
                ax.pcolormesh(xe, ye, np.where(v > 0, v, np.nan).T, norm=LogNorm(), cmap="viridis", rasterized=True)
                if windows:
                    for lo, hi in PHI_WINDOWS[sp]:
                        for x in (lo, hi):
                            ax.axvline(x, color="red", ls="--", lw=0.8)
                ax.set_xlim(*xlim)
                ax.set_xticks(np.arange(xlim[0], xlim[1] + 1, 60))
                ax.set_ylim(0, 2)
                ax.set_title(f"CD {t} {pol}, {sp_tex} ({int(v.sum())} pions)", fontsize=10)
                ax.set_xlabel(xlabel)
                ax.set_ylabel(r"$p_T$ [GeV/$c$]")
        extra = "; red dashed = cut window edges" if windows else ""
        fig.suptitle(f"CD {sp_tex}: $p_T$ vs {xlabel.split(' [')[0]}, before any pion cut{extra}")
        fig.tight_layout()
        for ext in ("png", "pdf"):
            fig.savefig(OUT / f"{name}_{sp}.{ext}", dpi=140, bbox_inches="tight")
        plt.close(fig)
        print("wrote", OUT / f"{name}_{sp}.pdf")
