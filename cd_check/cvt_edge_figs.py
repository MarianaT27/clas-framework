"""
cvt_edge_figs.py : REC::Traj edge at the CVT layers used by the CVT fiducial cut (1, 3, 5, 7, 12), for CD pions
before any pion cut. The cut requires edge > 0 in each of these layers (a layer with no trajectory point passes).

Usage (from the clas-framework folder, after run_ib_pion.sh CENTRAL=1 SIDIS=1, v5.1 or later):
    python3 cd_check/cvt_edge_figs.py [DIR, default /volatile/clas12/mtenorio/clas-framework/cd_check]

Reads   <DIR>/root/pion_sel_cd_sidis_<T>_<POL>.root
          Pion/Pi{Plus,Minus}/Central/cvt_chi2ndf_vs_edge_l{1,3,5,7,12}
            x = edge [cm], -2 to 10 in 0.1 cm bins; y = CVT track chi2/NDF, 0 to 50.
            Filled before any pion cut, for CD pions with a CVT track with NDF > 0 and a point in that layer.
        The edge distribution is the projection on x, including the chi2/NDF under- and overflow; edge values
        outside [-2, 10] cm (x under- and overflow) are counted in the fractions below but not drawn.
Writes  <DIR>/cvt_edge/cvt_edge_<species>.png/.pdf   rows = layers 1, 3, 5, 7, 12; columns OB, IB; one color per
          target; counts per 0.1 cm (no normalization), log scale; red dashed = edge 0 (the cut).
          Legend: fraction of entries with edge <= 0, i.e. rejected by that layer alone.
        Also prints that fraction per species, layer, target and polarity.
"""
import sys
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np
import uproot

DIR = Path(sys.argv[1]) if len(sys.argv) > 1 else Path("/volatile/clas12/mtenorio/clas-framework/cd_check")
OUT = DIR / "cvt_edge"
OUT.mkdir(parents=True, exist_ok=True)
TARGETS = ["LD2", "CxC", "CuSn"]
POLS = ["OB", "IB"]
LAYERS = [1, 3, 5, 7, 12]
SPECIES = {"PiMinus": r"$\pi^-$", "PiPlus": r"$\pi^+$"}
COLOR = {"LD2": "black", "CxC": "#1f77b4", "CuSn": "#b8860b"}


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
    fig, axs = plt.subplots(len(LAYERS), len(POLS), figsize=(12, 2.8 * len(LAYERS)), squeeze=False, sharex=True)
    for i, layer in enumerate(LAYERS):
        for j, pol in enumerate(POLS):
            ax = axs[i, j]
            for t in TARGETS:
                h = hist(t, pol, f"Pion/{sp}/Central/cvt_chi2ndf_vs_edge_l{layer}")
                if h is None:
                    print(f"missing: {sp} {t} {pol} layer {layer}")
                    continue
                vf = h.values(flow=True).sum(axis=1)  # edge with flow bins: [under, bins..., over]
                e = h.axis(0).edges()
                n_all = vf.sum()
                n_rej = vf[0] + vf[1:-1][e[1:] <= 0].sum()  # edge < -2 plus bins with upper edge <= 0
                frac = n_rej / n_all if n_all > 0 else 0.0
                ax.stairs(vf[1:-1], e, color=COLOR[t], lw=1.0, label=f"{t}: {100 * frac:.1f}% edge $\\leq$ 0")
                print(f"{sp} layer {layer:2d} {t:4s} {pol}: entries {int(n_all)}, edge <= 0: {100 * frac:.2f}%")
            ax.axvline(0, color="red", ls="--", lw=1)
            ax.set_yscale("log")
            ax.set_title(f"CD {sp_tex}, {pol}, CVT layer {layer}", fontsize=10)
            ax.set_ylabel("pions / 0.1 cm")
            ax.grid(alpha=0.3)
            ax.legend(fontsize=7, loc="upper right")
            if i == len(LAYERS) - 1:
                ax.set_xlabel("edge [cm]")
    fig.suptitle(f"CD {sp_tex}: CVT edge per layer, before any pion cut; red dashed = cut (edge > 0)")
    fig.tight_layout()
    for ext in ("png", "pdf"):
        fig.savefig(OUT / f"cvt_edge_{sp}.{ext}", dpi=140, bbox_inches="tight")
    plt.close(fig)
    print("wrote", OUT / f"cvt_edge_{sp}.pdf")
