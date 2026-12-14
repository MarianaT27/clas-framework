"""
cd_chi2pid_p_figs.py : chi2pid and momentum of central-detector (CD) charged pions, with the current CD windows.

Usage (from the clas-framework folder, after run_ib_pion.sh CENTRAL=1 SIDIS=1 with patch v5.2):
    python3 cd_check/cd_chi2pid_p_figs.py [DIR, default /volatile/clas12/mtenorio/clas-framework/cd_check]

Reads   <DIR>/root/pion_sel_cd_sidis_<T>_<POL>.root, all filled before any pion cut:
          Pion/Pi{Plus,Minus}/Central/chi2pid         -30 to 30, 0.1 bins (v5.2)
          Pion/Pi{Plus,Minus}/Central/momentum_fine   0 to 3 GeV, 0.01 GeV bins (v5.2)
          Pion/Pi{Plus,Minus}/Central/chi2pid_vs_p    p 0.05 GeV x chi2pid 0.2 bins (v5.2)
Windows (drawn): PionSelectionConfig values, which the CD uses while cd_chi2pid_* / cd_momentum_* are not set:
          chi2pid in (-10, 10), p > 0.3 GeV.
Writes  <DIR>/chi2pid_p/
          cd_chi2pid_p_<species>.png/.pdf       rows chi2pid, p; columns OB, IB; one color per target, each
                                                normalized to unit area; window edges red dotted
          cd_chi2pid_vs_p_<species>.png/.pdf    rows LD2, CxC, CuSn; columns OB, IB; window edges red dashed;
                                                2D histogram rasterized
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
OUT = DIR / "chi2pid_p"
OUT.mkdir(parents=True, exist_ok=True)
TARGETS = ["LD2", "CxC", "CuSn"]
POLS = ["OB", "IB"]
SPECIES = {"PiMinus": r"$\pi^-$", "PiPlus": r"$\pi^+$"}
COLOR = {"LD2": "black", "CxC": "#1f77b4", "CuSn": "#b8860b"}
CHI2_WIN = (-10.0, 10.0)  # PionSelectionConfig chi2pid_min / chi2pid_max
P_MIN = 0.3               # PionSelectionConfig momentum_min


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


def save(fig, name):
    for ext in ("png", "pdf"):
        fig.savefig(OUT / f"{name}.{ext}", dpi=140, bbox_inches="tight")
    plt.close(fig)
    print("wrote", OUT / f"{name}.pdf")


for sp, sp_tex in SPECIES.items():
    fig, axs = plt.subplots(2, len(POLS), figsize=(12, 8), squeeze=False)
    for j, pol in enumerate(POLS):
        for i, (key, xlabel, lines, xlim) in enumerate((
                ("chi2pid", r"$\chi^2_\mathrm{PID}$", CHI2_WIN, (-30, 30)),
                ("momentum_fine", r"$p$ [GeV/$c$]", (P_MIN,), (0, 3)))):
            ax = axs[i, j]
            for t in TARGETS:
                h = hist(t, pol, f"Pion/{sp}/Central/{key}")
                if h is None:
                    print(f"missing {key}: {t} {pol} {sp}")
                    continue
                v, e = h.values(), h.axis().edges()
                n = v.sum()
                if n == 0:
                    continue
                inside = v[(e[:-1] >= lines[0])].sum() if len(lines) == 1 else v[(e[:-1] >= lines[0]) & (e[1:] <= lines[1])].sum()
                ax.stairs(v / n, e, color=COLOR[t], lw=1.1, label=f"{t} ({100 * inside / n:.1f}% inside)")
                print(f"{sp} {pol} {t} {key}: entries {int(n)}, inside window {100 * inside / n:.2f}%"
                      f" (under/overflow not counted)")
            for x in lines:
                ax.axvline(x, color="red", ls=":", lw=1.2)
            ax.set_xlim(*xlim)
            if key == "chi2pid":
                ax.set_yscale("log")
            ax.set_xlabel(xlabel)
            ax.set_ylabel("fraction / bin")
            ax.set_title(f"CD {sp_tex}, {pol}")
            ax.grid(alpha=0.3)
            ax.legend(fontsize=8)
    fig.suptitle(f"CD {sp_tex} $\\chi^2_\\mathrm{{PID}}$ and $p$, before any pion cut; red dotted = current window (FD values)")
    fig.tight_layout()
    save(fig, f"cd_chi2pid_p_{sp}")

    fig, axs = plt.subplots(len(TARGETS), len(POLS), figsize=(12, 3.4 * len(TARGETS)), squeeze=False)
    for i, t in enumerate(TARGETS):
        for j, pol in enumerate(POLS):
            ax = axs[i, j]
            h = hist(t, pol, f"Pion/{sp}/Central/chi2pid_vs_p")
            if h is None:
                ax.text(0.5, 0.5, "no chi2pid_vs_p", ha="center", transform=ax.transAxes)
                continue
            v, xe, ye = h.values(), h.axis(0).edges(), h.axis(1).edges()
            ax.pcolormesh(xe, ye, np.where(v > 0, v, np.nan).T, norm=LogNorm(), cmap="viridis", rasterized=True)
            for y in CHI2_WIN:
                ax.axhline(y, color="red", ls="--", lw=1)
            ax.axvline(P_MIN, color="red", ls="--", lw=1)
            ax.set_title(f"CD {t} {pol}, {sp_tex}", fontsize=10)
            ax.set_xlabel(r"$p$ [GeV/$c$]")
            ax.set_ylabel(r"$\chi^2_\mathrm{PID}$")
    fig.suptitle(f"CD {sp_tex} $\\chi^2_\\mathrm{{PID}}$ vs $p$, before any pion cut; red dashed = current window (FD values)")
    fig.tight_layout()
    save(fig, f"cd_chi2pid_vs_p_{sp}")
