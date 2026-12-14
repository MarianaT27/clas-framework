"""
cd_vz_figs.py : raw Vz of central-detector (CD) charged pions with the Vz windows the code applies to them
(PionSelectionAlg::pass_raw_vz_cut).

Usage (from the clas-framework folder, after run_ib_pion.sh CENTRAL=1 SIDIS=1 with patch v5.5 or later):
    python3 cd_check/cd_vz_figs.py [DIR, default /volatile/clas12/mtenorio/clas-framework/cd_check]

Reads   <DIR>/root/pion_sel_cd_sidis_<T>_<POL>.root, Pion/Pi{Plus,Minus}/Central/vz (raw Vz, before any pion cut,
        -40 to 40 cm, 0.4 cm bins)
Windows LD2: [-15, 5] cm. CxC and CuSn: the FD pion foil windows of the common note (mu +- 3 sigma_eff per foil,
        species and polarity, as in VzCorrectorService::pion_voigt_window), applied to the raw CD Vz; a pion passes
        if it is inside either foil window.
Drawn   counts per 0.4 cm; gray bands = windows.
Prints  fraction of CD pions inside the windows: entries in bins whose centre is inside a window / all entries of
        the histogram (under- and overflow included).
Writes  <DIR>/vz/cd_vz_<species>.png/.pdf   rows LD2, CxC, CuSn; columns OB, IB
"""
import sys
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np
import uproot

DIR = Path(sys.argv[1]) if len(sys.argv) > 1 else Path("/volatile/clas12/mtenorio/clas-framework/cd_check")
OUT = DIR / "vz"
OUT.mkdir(parents=True, exist_ok=True)
TARGETS = ["LD2", "CxC", "CuSn"]
POLS = ["OB", "IB"]
SPECIES = {"PiMinus": r"$\pi^-$", "PiPlus": r"$\pi^+$"}
COLOR = {"LD2": "black", "CxC": "#1f77b4", "CuSn": "#b8860b"}
# (upstream window, downstream window) [cm], FD pion foil windows of the common note
FOIL = {
    ("CuSn", "OB", "PiMinus"): ((-9.12, -6.43), (-3.97, -1.68)), ("CuSn", "OB", "PiPlus"): ((-8.99, -6.57), (-4.00, -1.64)),
    ("CuSn", "IB", "PiMinus"): ((-9.22, -6.44), (-4.20, -1.65)), ("CuSn", "IB", "PiPlus"): ((-9.12, -6.56), (-4.15, -1.75)),
    ("CxC", "OB", "PiMinus"): ((-9.05, -6.58), (-3.97, -1.64)), ("CxC", "OB", "PiPlus"): ((-8.88, -6.69), (-4.03, -1.58)),
    ("CxC", "IB", "PiMinus"): ((-9.13, -6.36), (-4.09, -1.47)), ("CxC", "IB", "PiPlus"): ((-9.06, -6.54), (-4.08, -1.62)),
}


def windows(t, pol, sp):
    return ((-15.0, 5.0),) if t == "LD2" else FOIL[(t, pol, sp)]


def find(f, suffix):
    for k in f.keys(recursive=True, cycle=False):
        if k.endswith(suffix):
            return f[k]
    return None


for sp, sp_tex in SPECIES.items():
    fig, axs = plt.subplots(len(TARGETS), len(POLS), figsize=(10, 2.8 * len(TARGETS)), squeeze=False)
    for i, t in enumerate(TARGETS):
        for j, pol in enumerate(POLS):
            ax = axs[i, j]
            fn = DIR / "root" / f"pion_sel_cd_sidis_{t}_{pol}.root"
            h = find(uproot.open(fn), f"Pion/{sp}/Central/vz") if fn.exists() else None
            if h is None:
                ax.text(0.5, 0.5, "no Central/vz", ha="center", transform=ax.transAxes)
                continue
            v, e = h.values(), h.axis().edges()
            c = 0.5 * (e[1:] + e[:-1])
            n_all = h.values(flow=True).sum()
            inside = np.zeros_like(v, dtype=bool)
            for lo, hi in windows(t, pol, sp):
                ax.axvspan(lo, hi, color="0.6", alpha=0.3, lw=0)
                inside |= (c > lo) & (c < hi)
            frac = v[inside].sum() / n_all if n_all > 0 else 0.0
            ax.stairs(v / 1e3, e, color=COLOR[t], lw=1.0)
            win_txt = ", ".join(f"[{lo:g}, {hi:g}]" for lo, hi in windows(t, pol, sp))
            print(f"{sp:8s} {t:4s} {pol}: windows {win_txt} cm, inside {100 * frac:.2f}% of {int(n_all)}")
            ax.set_xlim(-20, 5)
            ax.set_title(f"CD {t} {pol}, {sp_tex}: {100 * frac:.1f}% inside", fontsize=10)
            ax.set_xlabel(r"CD raw $V_z$ [cm]")
            ax.set_ylabel("pions / 0.4 cm (thousands)")
    fig.suptitle(f"CD {sp_tex} raw $V_z$, before any pion cut; gray = Vz windows applied to CD pions", fontsize=11)
    fig.tight_layout()
    for ext in ("png", "pdf"):
        fig.savefig(OUT / f"cd_vz_{sp}.{ext}", dpi=140, bbox_inches="tight")
    plt.close(fig)
    print("wrote", OUT / f"cd_vz_{sp}.pdf")
