"""
cd_dvz_figs.py : Delta-Vz = Vz(e-) - Vz(pi) for central-detector (CD) charged pions that pass the CD Vz cut, with the
CD Delta-Vz cut |Delta-Vz| < 20 cm (as RG-A for FD and CD hadrons; PionSelectionAlg, CD pions).

Usage (from the clas-framework folder, after run_ib_pion.sh CENTRAL=1 SIDIS=1 with patch v5.5 or later):
    python3 cd_check/cd_dvz_figs.py [DIR, default /volatile/clas12/mtenorio/clas-framework/cd_check]

Reads   <DIR>/root/pion_sel_cd_sidis_<T>_<POL>.root, Pion/Pi{Plus,Minus}/Central/delta_vz_vzcut
        (raw vertices, CD pions passing the CD Vz cut, before the other pion cuts, -20 to 20 cm, 0.1 cm bins)
Drawn   counts per 0.1 cm, log scale; red dashed = +-20 cm.
Prints  fraction inside |Delta-Vz| < 20 cm: entries in the histogram range / all entries (under- and overflow
        included).
Writes  <DIR>/dvz/cd_dvz_<species>.png/.pdf   rows LD2, CxC, CuSn; columns OB, IB
"""
import sys
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import uproot

DIR = Path(sys.argv[1]) if len(sys.argv) > 1 else Path("/volatile/clas12/mtenorio/clas-framework/cd_check")
OUT = DIR / "dvz"
OUT.mkdir(parents=True, exist_ok=True)
TARGETS = ["LD2", "CxC", "CuSn"]
POLS = ["OB", "IB"]
SPECIES = {"PiMinus": r"$\pi^-$", "PiPlus": r"$\pi^+$"}
COLOR = {"LD2": "black", "CxC": "#1f77b4", "CuSn": "#b8860b"}
CUT = 20.0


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
            h = find(uproot.open(fn), f"Pion/{sp}/Central/delta_vz_vzcut") if fn.exists() else None
            if h is None:
                ax.text(0.5, 0.5, "no delta_vz_vzcut", ha="center", transform=ax.transAxes)
                continue
            v, e = h.values(), h.axis().edges()
            n_all = h.values(flow=True).sum()
            frac = v.sum() / n_all if n_all > 0 else 0.0
            ax.stairs(v, e, color=COLOR[t], lw=1.0)
            for x in (-CUT, CUT):
                ax.axvline(x, color="red", ls="--", lw=1)
            ax.set_yscale("log")
            print(f"{sp:8s} {t:4s} {pol}: |Delta-Vz| < {CUT:g} cm: {100 * frac:.3f}% of {int(n_all)}")
            ax.set_xlim(-22, 22)
            ax.set_title(f"CD {t} {pol}, {sp_tex}: {100 * frac:.2f}% inside", fontsize=10)
            ax.set_xlabel(r"$\Delta V_z = V_z(e^-) - V_z(\pi)$ [cm]")
            ax.set_ylabel("pions / 0.1 cm")
    fig.suptitle(f"CD {sp_tex} $\\Delta V_z$ after the CD $V_z$ cut; red dashed = $|\\Delta V_z| < 20$ cm", fontsize=11)
    fig.tight_layout()
    for ext in ("png", "pdf"):
        fig.savefig(OUT / f"cd_dvz_{sp}.{ext}", dpi=140, bbox_inches="tight")
    plt.close(fig)
    print("wrote", OUT / f"cd_dvz_{sp}.pdf")
