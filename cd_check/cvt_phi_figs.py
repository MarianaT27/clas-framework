"""
cvt_phi_figs.py : phi at CVT layer 12 for central-detector (CD) charged pions, before and after the
CVT fiducial cut (edge > 0 in layers 1, 3, 5, 7, 12 as Iguana; RG-D layer-12 phi windows per charge, v5.17).

Usage (from the clas-framework folder, after run_ib_pion.sh CENTRAL=1 SIDIS=1):
    python3 cd_check/cvt_phi_figs.py [DIR, default /volatile/clas12/mtenorio/clas-framework/cd_check]

Reads   <DIR>/root/pion_sel_cd_sidis_<T>_<POL>.root
          Pion/Pi{Plus,Minus}/Central/cvt_phi12                      before any pion cut
          Pion/Pi{Plus,Minus}/Central/cvt_phi12_after_cvt_fiducial   same pions, passing the CVT fiducial cut
          Pion/Pi{Plus,Minus}/Central/cvt_phi12_vs_p                 before any pion cut (v5.2)
        phi = atan2(y, x) of the REC::Traj CVT layer-12 point, in [0, 360) deg, 1 deg bins.
Writes  <DIR>/cvt/cvt_phi12_<species>.png/.pdf   columns OB, IB; one color per target;
          solid = before, dashed = after the CVT fiducial cut; each target normalized to the integral of its
          "before" histogram; gray bands = the layer-12 phi windows of that charge (PHI_WINDOWS, as in
          PionSelectionAlg::pass_cvt_fiducial_cut).
        <DIR>/cvt/cvt_phi12_vs_p_<species>.png/.pdf   phi at layer 12 vs p, rows LD2, CxC, CuSn; columns OB, IB;
          windows drawn as dashed lines; 2D histogram rasterized.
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
OUT = DIR / "cvt"
OUT.mkdir(parents=True, exist_ok=True)
TARGETS = ["LD2", "CxC", "CuSn"]
POLS = ["OB", "IB"]
SPECIES = {"PiMinus": r"$\pi^-$", "PiPlus": r"$\pi^+$"}
COLOR = {"LD2": "black", "CxC": "#1f77b4", "CuSn": "#b8860b"}
# layer-12 phi windows rejected by the cut, per charge (PionSelectionAlg::pass_cvt_fiducial_cut, v5.17: 3 OB runs per target)
PHI_WINDOWS = {"PiMinus": [(11.2, 28.4), (135.0, 151.8), (258.5, 271.7)],
               "PiPlus": [(26.7, 38.9), (121.8, 131.7), (150.0, 165.3), (266.8, 286.6)]}


def find(f, suffix):
    for k in f.keys(recursive=True, cycle=False):
        if k.endswith(suffix):
            return f[k]
    return None


for sp, sp_tex in SPECIES.items():
    fig, axs = plt.subplots(1, 2, figsize=(13, 4.5), sharey=True)
    for j, pol in enumerate(POLS):
        ax = axs[j]
        for lo, hi in PHI_WINDOWS[sp]:
            ax.axvspan(lo, hi, color="gray", alpha=0.25, lw=0)
        for t in TARGETS:
            fn = DIR / "root" / f"pion_sel_cd_sidis_{t}_{pol}.root"
            if not fn.exists():
                print(f"missing: {fn}")
                continue
            f = uproot.open(fn)
            hb = find(f, f"Pion/{sp}/Central/cvt_phi12")
            ha = find(f, f"Pion/{sp}/Central/cvt_phi12_after_cvt_fiducial")
            if hb is None or ha is None:
                print(f"missing histograms in {fn.name} for {sp}")
                continue
            vb, va, e = hb.values(), ha.values(), hb.axis().edges()
            norm = vb.sum() if vb.sum() > 0 else 1.0
            ax.stairs(vb / norm, e, color=COLOR[t], lw=1.0, label=f"{t} before")
            ax.stairs(va / norm, e, color=COLOR[t], lw=1.0, ls="--", label=f"{t} after")
            print(f"{sp} {t} {pol}: before {int(vb.sum())}, after {int(va.sum())}, kept {100 * va.sum() / norm:.2f}%")
        ax.set_xlim(0, 360)
        ax.set_xticks(range(0, 361, 60))
        ax.set_title(f"CD {sp_tex}, {pol}")
        ax.grid(alpha=0.3)
        ax.set_xlabel(r"$\phi$ at CVT layer 12 [deg]")
        if j == 0:
            ax.set_ylabel("fraction of pions before the cut / 1 deg")
    axs[0].legend(fontsize=8, ncol=3)
    fig.suptitle(f"CD {sp_tex}: $\\phi$ at CVT layer 12, before (solid) and after (dashed) the CVT fiducial cut; gray = cut windows")
    fig.tight_layout()
    for ext in ("png", "pdf"):
        fig.savefig(OUT / f"cvt_phi12_{sp}.{ext}", dpi=140, bbox_inches="tight")
    plt.close(fig)
    print("wrote", OUT / f"cvt_phi12_{sp}.pdf")

    # phi at layer 12 vs p (before any pion cut)
    fig, axs = plt.subplots(len(TARGETS), len(POLS), figsize=(13, 3.6 * len(TARGETS)), squeeze=False)
    found = False
    for i, t in enumerate(TARGETS):
        for j, pol in enumerate(POLS):
            ax = axs[i, j]
            fn = DIR / "root" / f"pion_sel_cd_sidis_{t}_{pol}.root"
            h = find(uproot.open(fn), f"Pion/{sp}/Central/cvt_phi12_vs_p") if fn.exists() else None
            if h is None:
                ax.text(0.5, 0.5, "no cvt_phi12_vs_p", ha="center", transform=ax.transAxes)
                continue
            found = True
            v, xe, ye = h.values(), h.axis(0).edges(), h.axis(1).edges()
            ax.pcolormesh(xe, ye, np.where(v > 0, v, np.nan).T, norm=LogNorm(), cmap="viridis", rasterized=True)
            for lo, hi in PHI_WINDOWS[sp]:
                for x in (lo, hi):
                    ax.axvline(x, color="red", ls="--", lw=0.8)
            ax.set_xlim(0, 360)
            ax.set_xticks(range(0, 361, 60))
            ax.set_title(f"CD {t} {pol}, {sp_tex}")
            ax.set_xlabel(r"$\phi$ at CVT layer 12 [deg]")
            ax.set_ylabel(r"$p$ [GeV/$c$]")
    if found:
        fig.suptitle(f"CD {sp_tex}: $\\phi$ at CVT layer 12 vs $p$, before any pion cut (red dashed: cut window edges)")
        fig.tight_layout()
        for ext in ("png", "pdf"):
            fig.savefig(OUT / f"cvt_phi12_vs_p_{sp}.{ext}", dpi=140, bbox_inches="tight")
        print("wrote", OUT / f"cvt_phi12_vs_p_{sp}.pdf")
    plt.close(fig)
