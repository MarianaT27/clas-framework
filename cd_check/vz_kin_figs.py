"""
vz_kin_figs.py : raw Vz vs theta, phi and p for the trigger electron (FD), FD pions and CD pions.

Usage (from the clas-framework folder, after run_ib_pion.sh CENTRAL=1 SIDIS=1 with patch v5.10 or later):
    python3 cd_check/vz_kin_figs.py [DIR, default /volatile/clas12/mtenorio/clas-framework/cd_check] [SPECIES, default PiMinus]

Reads   <DIR>/root/pion_sel_cd_sidis_<T>_<POL>.root, raw vertices (no Vz correction):
          e- (FD)  Electron/Kinematics/after_cuts/vz_vs_{theta,phi,p}  trigger electrons passing the electron cuts
                   (theta: 0.25 cm Vz bins; phi: 0.25 cm; p: 0.125 cm)
          pi FD    Pion/<SPECIES>/Forward/vz_vs_{theta,phi,p}            before any pion cut
                   (theta: 0.8 cm Vz bins, -40 to 40 cm; phi, p: 0.125 cm)
          pi CD    Pion/<SPECIES>/Central/vz_vs_{theta,phi,p}            before any pion cut
                   (theta, phi: 0.4 cm Vz bins, -40 to 40 cm; p: 0.125 cm)
Drawn   counts per bin, linear colour scale per panel, Vz axis -20 to 5 cm; empty bins white.
Writes  <DIR>/vz/vz_kin_<SPECIES>_<POL>.pdf  one page per target (LD2, CxC, CuSn);
        rows e- (FD), pi FD, pi CD; columns theta, phi, p
        <DIR>/vz/vz_kin_<SPECIES>_<POL>_<T>.png  the same pages as PNG
"""
import sys
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.backends.backend_pdf import PdfPages
import numpy as np
import uproot

DIR = Path(sys.argv[1]) if len(sys.argv) > 1 else Path("/volatile/clas12/mtenorio/clas-framework/cd_check")
SP = sys.argv[2] if len(sys.argv) > 2 else "PiMinus"
OUT = DIR / "vz"
OUT.mkdir(parents=True, exist_ok=True)
TARGETS = ["LD2", "CxC", "CuSn"]
POLS = ["OB", "IB"]
SP_TEX = {"PiMinus": r"$\pi^-$", "PiPlus": r"$\pi^+$"}[SP]
ROWS = [
    (r"$e^-$ (FD)", "Electron/Kinematics/after_cuts"),
    (SP_TEX + " FD", f"Pion/{SP}/Forward"),
    (SP_TEX + " CD", f"Pion/{SP}/Central"),
]
COLS = [("vz_vs_theta", r"$\theta$ [deg]"), ("vz_vs_phi", r"$\phi$ [deg]"), ("vz_vs_p", r"$p$ [GeV/c]")]
XLIM = {("Central", "vz_vs_theta"): (30, 140)}   # CD pions start at theta ~ 35 deg
CMAP = plt.get_cmap("viridis").copy()
CMAP.set_under("white")


def get(f, path):
    try:
        return f[path]
    except KeyError:
        return None


for pol in POLS:
    pdf_path = OUT / f"vz_kin_{SP}_{pol}.pdf"
    with PdfPages(pdf_path) as pdf:
        for t in TARGETS:
            fn = DIR / "root" / f"pion_sel_cd_sidis_{t}_{pol}.root"
            if not fn.exists():
                print(f"missing {fn}")
                continue
            f = uproot.open(fn)
            fig, axs = plt.subplots(len(ROWS), len(COLS), figsize=(12, 9), squeeze=False)
            for i, (rlab, base) in enumerate(ROWS):
                for j, (name, xlab) in enumerate(COLS):
                    ax = axs[i, j]
                    h = get(f, f"{base}/{name}")
                    if h is None:
                        ax.text(0.5, 0.5, f"{base}/{name}\nnot in file", ha="center", va="center", transform=ax.transAxes, fontsize=8)
                        print(f"{t} {pol}: {base}/{name} not in file")
                        continue
                    v = h.values()
                    xe, ye = h.axis(0).edges(), h.axis(1).edges()
                    ax.pcolormesh(xe, ye, v.T, cmap=CMAP, vmin=0.5, rasterized=True)
                    ax.set_ylim(-20, 5)
                    lim = XLIM.get((base.rsplit("/", 1)[-1], name))
                    if lim:
                        ax.set_xlim(*lim)
                    ax.set_xlabel(xlab)
                    if j == 0:
                        ax.set_ylabel(rlab + "\n" + r"$v_z$ [cm]")
                    n = v.sum()
                    ax.set_title(f"{rlab}, {int(n):,} entries", fontsize=9, loc="left")
            fig.suptitle(f"{t} {pol}: raw $v_z$ vs $\\theta$, $\\phi$, $p$", fontsize=12)
            fig.tight_layout()
            pdf.savefig(fig)
            fig.savefig(OUT / f"vz_kin_{SP}_{pol}_{t}.png", dpi=120)
            plt.close(fig)
    print(f"wrote {pdf_path}")
