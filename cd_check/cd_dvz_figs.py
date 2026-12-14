"""
cd_dvz_figs.py : Delta-Vz = Vz(e-) - Vz(pi) for central-detector (CD) charged pions after the CD Vz cut, with the
Gaussian fit of the common note (Sec. 5.3) and its mu +- 3 sigma window. No Delta-Vz cut is applied in the code
(enable_delta_vz_cut = false).

Usage (from the clas-framework folder, after run_ib_pion.sh CENTRAL=1 SIDIS=1 with patch v5.5):
    python3 cd_check/cd_dvz_figs.py [DIR, default /volatile/clas12/mtenorio/clas-framework/cd_check]

Reads   <DIR>/root/pion_sel_cd_sidis_<T>_<POL>.root, CD pions passing the CD Vz cut, raw vertices, 0.1 cm bins:
          Pion/Pi{Plus,Minus}/Central/delta_vz_vzcut        all (used for LD2 and CxC)
          Pion/Pi{Plus,Minus}/Central/delta_vz_vzcut_up     pion Vz < -5.5 cm   (used for CuSn: Cu foil)
          Pion/Pi{Plus,Minus}/Central/delta_vz_vzcut_down   pion Vz >= -5.5 cm  (used for CuSn: Sn foil)
Fit     common note Sec. 5.3: Gaussian over the top 50% of the peak (the contiguous bins around the highest bin
        with counts >= half of it). Window = mu +- 3 sigma.
Drawn   red solid = fit; red dashed = mu +- 3 sigma; gray dotted = FD Delta-Vz window of the common note for that
        polarity (as in PionSelectionAlg::delta_vz_window), for comparison only.
Writes  <DIR>/dvz/cd_dvz_<species>.png/.pdf   rows LD2, CxC, CuSn (Cu), CuSn (Sn); columns OB, IB; counts per 0.1 cm
        <DIR>/dvz/cd_dvz_fits.csv              species, polarity, row, entries, mu, sigma, mu - 3 sigma, mu + 3 sigma,
                                               fraction of entries inside mu +- 3 sigma (within the -20 to 20 cm range)
"""
import csv
import sys
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np
import uproot
from scipy.optimize import curve_fit

DIR = Path(sys.argv[1]) if len(sys.argv) > 1 else Path("/volatile/clas12/mtenorio/clas-framework/cd_check")
OUT = DIR / "dvz"
OUT.mkdir(parents=True, exist_ok=True)
POLS = ["OB", "IB"]
SPECIES = {"PiMinus": r"$\pi^-$", "PiPlus": r"$\pi^+$"}
COLOR = {"LD2": "black", "CxC": "#1f77b4", "CuSn": "#b8860b"}
# (row label, target file, histogram, FD foil key)
ROWS = [("LD2", "LD2", "delta_vz_vzcut", "LD2"), ("CxC", "CxC", "delta_vz_vzcut", "CxC"),
        ("CuSn (Cu, $V_z^\\pi < -5.5$ cm)", "CuSn", "delta_vz_vzcut_up", "Cu"),
        ("CuSn (Sn, $V_z^\\pi \\geq -5.5$ cm)", "CuSn", "delta_vz_vzcut_down", "Sn")]
# FD Delta-Vz windows of the common note, as in PionSelectionAlg::delta_vz_window
FD_WIN = {"OB": {"PiPlus": {"LD2": (-3.99, 2.29), "CxC": (-3.98, 2.30), "Cu": (-3.95, 2.26), "Sn": (-3.93, 2.30)},
                 "PiMinus": {"LD2": (-3.85, 4.21), "CxC": (-3.81, 4.19), "Cu": (-3.82, 4.21), "Sn": (-3.60, 3.94)}},
          "IB": {"PiPlus": {"LD2": (-2.71, 4.45), "CxC": (-2.26, 3.93), "Cu": (-2.40, 4.15), "Sn": (-2.38, 4.02)},
                 "PiMinus": {"LD2": (-2.77, 2.98), "CxC": (-2.53, 2.77), "Cu": (-2.69, 2.92), "Sn": (-2.56, 2.81)}}}


def gauss(x, n, m, s):
    return n * np.exp(-0.5 * ((x - m) / s) ** 2)


def fit(y, x):
    """Gaussian over the top 50% of the peak: (amplitude, mu, sigma, fit range lo, hi) or None."""
    if y.sum() < 100:
        return None
    i0 = int(np.argmax(y))
    half = y[i0] / 2
    il, ir = i0, i0
    while il > 0 and y[il - 1] >= half:
        il -= 1
    while ir < len(y) - 1 and y[ir + 1] >= half:
        ir += 1
    win = slice(il, ir + 1)
    if ir - il + 1 < 4:
        return None
    s0 = max((x[ir] - x[il]) / 2.355, x[1] - x[0])
    try:
        popt, _ = curve_fit(gauss, x[win], y[win], p0=[y[i0], x[i0], s0],
                            sigma=np.sqrt(np.maximum(y[win], 1)), maxfev=10000)
    except RuntimeError:
        return None
    return popt[0], popt[1], abs(popt[2]), x[il], x[ir]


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


out_rows = []
for sp, sp_tex in SPECIES.items():
    fig, axs = plt.subplots(len(ROWS), len(POLS), figsize=(12, 3.0 * len(ROWS)), squeeze=False)
    for i, (label, t, hname, foil) in enumerate(ROWS):
        for j, pol in enumerate(POLS):
            ax = axs[i, j]
            h = hist(t, pol, f"Pion/{sp}/Central/{hname}")
            if h is None:
                ax.text(0.5, 0.5, f"no {hname}", ha="center", transform=ax.transAxes)
                continue
            y, e = h.values(), h.axis().edges()
            x = 0.5 * (e[1:] + e[:-1])
            ax.stairs(y, e, color=COLOR[t], lw=1.0)
            lo_fd, hi_fd = FD_WIN[pol][sp][foil]
            for v in (lo_fd, hi_fd):
                ax.axvline(v, color="gray", ls=":", lw=1.2)
            r = fit(y, x)
            if r is not None:
                n, m, s, xa, xb = r
                lo, hi = m - 3 * s, m + 3 * s
                xx = np.linspace(xa, xb, 200)
                ax.plot(xx, gauss(xx, n, m, s), color="red", lw=1.2)
                for v in (lo, hi):
                    ax.axvline(v, color="red", ls="--", lw=1)
                inside = y[(x > lo) & (x < hi)].sum() / y.sum()
                ax.text(0.98, 0.95, f"$\\mu$ = {m:.2f} cm\n$\\sigma$ = {s:.2f} cm\n$\\mu\\pm3\\sigma$ = [{lo:.2f}, {hi:.2f}]\n"
                        f"inside: {100 * inside:.1f}%", transform=ax.transAxes, ha="right", va="top", fontsize=8,
                        bbox=dict(facecolor="white", edgecolor="gray", lw=0.5))
                out_rows.append(dict(species=sp, polarity=pol, row=label.split(" (")[0] + ("" if foil in ("LD2", "CxC") else f" {foil}"),
                                     entries=int(y.sum()), mu=round(m, 4), sigma=round(s, 4), lo=round(lo, 3), hi=round(hi, 3),
                                     frac_inside=round(inside, 4)))
                print(f"{sp} {pol} {label.split(' (')[0]:4s} {foil:4s}: entries {int(y.sum())}, mu {m:+.3f}, sigma {s:.3f}, "
                      f"mu +- 3 sigma [{lo:+.2f}, {hi:+.2f}] cm, inside {100 * inside:.2f}%")
            ax.set_xlim(-10, 10)
            ax.set_title(f"CD {label} {pol}, {sp_tex}", fontsize=10)
            ax.set_xlabel(r"$\Delta V_z = V_z(e^-) - V_z(\pi)$ [cm]")
            ax.set_ylabel("pions / 0.1 cm")
            ax.grid(alpha=0.3)
    fig.suptitle(f"CD {sp_tex} $\\Delta V_z$, after the CD $V_z$ cut; red: Gaussian fit (top 50% of the peak) and "
                 f"$\\mu\\pm3\\sigma$; gray dotted: FD window (common note)")
    fig.tight_layout()
    for ext in ("png", "pdf"):
        fig.savefig(OUT / f"cd_dvz_{sp}.{ext}", dpi=140, bbox_inches="tight")
    plt.close(fig)
    print("wrote", OUT / f"cd_dvz_{sp}.pdf")

if out_rows:
    with open(OUT / "cd_dvz_fits.csv", "w", newline="") as fh:
        w = csv.DictWriter(fh, fieldnames=list(out_rows[0]))
        w.writeheader()
        w.writerows(out_rows)
    print("wrote", OUT / "cd_dvz_fits.csv", f"({len(out_rows)} rows)")
