"""
cd_vz_figs.py : raw Vz of central-detector (CD) charged pions, with the current CD Vz windows, and the
FD corrected Vz of the same SIDIS-train runs for comparison.

Usage (from the clas-framework folder, after run_ib_pion.sh CENTRAL=1 SIDIS=1 with patch v5.2):
    python3 cd_check/cd_vz_figs.py [DIR, default /volatile/clas12/mtenorio/clas-framework/cd_check]

Reads   <DIR>/root/pion_sel_cd_sidis_<T>_<POL>.root, all filled before any pion cut:
          Pion/Pi{Plus,Minus}/Central/vz              CD raw Vz, 0.4 cm bins
          Pion/Pi{Plus,Minus}/Central/vz_vs_theta     CD raw Vz vs theta (v5.2: 0.4 cm Vz bins)
          Pion/Pi{Plus,Minus}/Central/vz_vs_phi       CD raw Vz vs phi (v5.2: 2 deg x 0.4 cm)
          Pion/Pi{Plus,Minus}/Forward/vz_corr_precut  FD Vz with the VzCorrectorService pion correction
                                                      used by the FD Vz cut (v5.2), 0.05 cm bins
Windows (drawn): the raw CD Vz windows in PionSelectionAlg (get_piplus/piminus_vz_range):
          pi- LD2 [-15, 5], CxC [-11.69, 5]; pi+ LD2 [-15, 5], CxC [-9.75, 5]; CuSn has no entry -> [-15, 5].
Writes  <DIR>/vz/
          cd_vz_<species>.png/.pdf           rows LD2, CxC, CuSn; columns OB, IB; CD raw (solid) and FD corrected
                                             (dashed), each normalized to unit area per cm; window edges dotted
          cd_vz_vs_theta_<species>.png/.pdf  rows LD2, CxC, CuSn; columns OB, IB; window edges dashed
          cd_vz_vs_phi_<species>.png/.pdf    same, vs phi
          2D histograms rasterized.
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
OUT = DIR / "vz"
OUT.mkdir(parents=True, exist_ok=True)
TARGETS = ["LD2", "CxC", "CuSn"]
POLS = ["OB", "IB"]
SPECIES = {"PiMinus": r"$\pi^-$", "PiPlus": r"$\pi^+$"}
COLOR = {"LD2": "black", "CxC": "#1f77b4", "CuSn": "#b8860b"}
# PionSelectionAlg get_piminus_vz_range / get_piplus_vz_range (CuSn falls to the default)
WINDOW = {"PiMinus": {"LD2": (-15.0, 5.0), "CxC": (-11.69, 5.0), "CuSn": (-15.0, 5.0)},
          "PiPlus": {"LD2": (-15.0, 5.0), "CxC": (-9.75, 5.0), "CuSn": (-15.0, 5.0)}}
VZ_RANGE = (-20, 5)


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


def density(h):
    v, e = h.values(), h.axis().edges()
    n = v.sum()
    return (v / (n * np.diff(e)) if n > 0 else v), e, n


def save(fig, name):
    for ext in ("png", "pdf"):
        fig.savefig(OUT / f"{name}.{ext}", dpi=140, bbox_inches="tight")
    plt.close(fig)
    print("wrote", OUT / f"{name}.pdf")


for sp, sp_tex in SPECIES.items():
    # 1D: CD raw and FD corrected
    fig, axs = plt.subplots(len(TARGETS), len(POLS), figsize=(12, 3.4 * len(TARGETS)), squeeze=False)
    for i, t in enumerate(TARGETS):
        lo, hi = WINDOW[sp][t]
        for j, pol in enumerate(POLS):
            ax = axs[i, j]
            hc = hist(t, pol, f"Pion/{sp}/Central/vz")
            hf = hist(t, pol, f"Pion/{sp}/Forward/vz_corr_precut")
            if hc is not None:
                d, e, n = density(hc)
                ax.stairs(d, e, color=COLOR[t], lw=1.2, label=f"CD raw ({int(n)})")
            if hf is not None and hf.values().sum() > 0:
                d, e, n = density(hf)
                ax.stairs(d, e, color=COLOR[t], lw=1.0, ls="--", label=f"FD corrected ({int(n)})")
            elif hc is not None:
                print(f"{sp} {t} {pol}: no Forward/vz_corr_precut")
            for x in (lo, hi):
                ax.axvline(x, color="red", ls=":", lw=1.2)
            ax.set_xlim(*VZ_RANGE)
            ax.set_title(f"{t} {pol}, {sp_tex} (CD window [{lo:g}, {hi:g}] cm)", fontsize=10)
            ax.set_xlabel(r"$V_z$ [cm]")
            ax.set_ylabel("normalized / cm")
            ax.grid(alpha=0.3)
            ax.legend(fontsize=8, loc="upper left")
    fig.suptitle(f"{sp_tex} $V_z$: CD raw (solid) and FD corrected (dashed), before any pion cut; red dotted = CD window")
    fig.tight_layout()
    save(fig, f"cd_vz_{sp}")

    # 2D: vs theta and vs phi
    for key, xlabel in (("vz_vs_theta", r"$\theta$ [deg]"), ("vz_vs_phi", r"$\phi$ [deg]")):
        fig, axs = plt.subplots(len(TARGETS), len(POLS), figsize=(12, 3.4 * len(TARGETS)), squeeze=False)
        for i, t in enumerate(TARGETS):
            lo, hi = WINDOW[sp][t]
            for j, pol in enumerate(POLS):
                ax = axs[i, j]
                h = hist(t, pol, f"Pion/{sp}/Central/{key}")
                if h is None:
                    ax.text(0.5, 0.5, f"no {key}", ha="center", transform=ax.transAxes)
                    continue
                v, xe, ye = h.values(), h.axis(0).edges(), h.axis(1).edges()
                ax.pcolormesh(xe, ye, np.where(v > 0, v, np.nan).T, norm=LogNorm(), cmap="viridis", rasterized=True)
                for y in (lo, hi):
                    ax.axhline(y, color="red", ls="--", lw=1)
                ax.set_ylim(*VZ_RANGE)
                if key == "vz_vs_theta":
                    ax.set_xlim(30, 130)
                ax.set_title(f"{t} {pol}, {sp_tex}", fontsize=10)
                ax.set_xlabel(xlabel)
                ax.set_ylabel(r"$V_z$ [cm]")
        fig.suptitle(f"CD {sp_tex} raw $V_z$ vs {xlabel.split(' ')[0]}, before any pion cut; red dashed = CD window")
        fig.tight_layout()
        save(fig, f"cd_{key}_{sp}")
