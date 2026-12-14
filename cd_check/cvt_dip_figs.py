"""
cvt_dip_figs.py : where the dips in phi at CVT layer 12 are, for CD pions before any pion cut, compared with the
RG-A CVT fiducial phi gaps (Iguana FiducialFilterPass2): (25, 40), (143, 158), (265, 280) deg.

Usage (from the clas-framework folder, after run_ib_pion.sh CENTRAL=1 SIDIS=1 with patch v5.2):
    python3 cd_check/cvt_dip_figs.py [DIR, default /volatile/clas12/mtenorio/clas-framework/cd_check]

Reads   <DIR>/root/pion_sel_cd_sidis_<T>_<POL>.root, before any pion cut:
          Pion/Pi{Plus,Minus}/Central/cvt_phi12        phi at layer 12, 1 deg bins (all p)
          Pion/Pi{Plus,Minus}/Central/cvt_phi12_vs_p   phi (1 deg) vs p (0.05 GeV), 0 < p < 3 GeV
Dip finding (same for every histogram):
  1. counts per 1 deg smoothed with a 5-bin running mean (periodic in phi);
  2. local minima found with scipy.signal.find_peaks on minus the smoothed counts, keeping those with a
     prominence of at least PROM_FRAC (0.20) of the median smoothed count, with the prominence measured within
     WLEN = 31 deg around the minimum (so broad shallow valleys are not taken as dips);
  3. for each minimum: phi_min = position of the minimum; phi_lo, phi_hi = where the smoothed counts come back up
     to half of the prominence (find_peaks widths at rel_height 0.5); depth = prominence / median.
Writes  <DIR>/cvt_dips/
          cvt_dips_<species>.png/.pdf        counts per 1 deg (no normalization), rows LD2, CxC, CuSn; columns OB, IB;
                                             gray bands = RG-A gaps; red line = phi_min, red band = [phi_lo, phi_hi]
          cvt_dips_vs_p_<species>.png/.pdf   phi vs p (counts, log color), same rows and columns; white points =
                                             phi_min in each p slice, bars = [phi_lo, phi_hi]; red dashed = RG-A gap edges
          cvt_dips.csv                       every dip: species, polarity, target, p_lo, p_hi (all = 0 to 3 GeV for
                                             the 1D histogram), phi_min, phi_lo, phi_hi, depth, entries
"""
import csv
import sys
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np
import uproot
from matplotlib.colors import LogNorm
from scipy.signal import find_peaks

DIR = Path(sys.argv[1]) if len(sys.argv) > 1 else Path("/volatile/clas12/mtenorio/clas-framework/cd_check")
OUT = DIR / "cvt_dips"
OUT.mkdir(parents=True, exist_ok=True)
TARGETS = ["LD2", "CxC", "CuSn"]
POLS = ["OB", "IB"]
SPECIES = {"PiMinus": r"$\pi^-$", "PiPlus": r"$\pi^+$"}
PHI_GAPS = [(25, 40), (143, 158), (265, 280)]  # Iguana FiducialFilterPass2 Config.yaml, CVT layer 12
P_SLICES = [(0.2, 0.4), (0.4, 0.6), (0.6, 0.8), (0.8, 1.0), (1.0, 1.5), (1.5, 3.0)]
SMOOTH, PROM_FRAC, PAD, WLEN = 5, 0.20, 60, 31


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


def dips(counts):
    """Dips of a periodic 1-deg histogram: list of (phi_min, phi_lo, phi_hi, depth), and the smoothed counts."""
    n = len(counts)
    ext = np.concatenate([counts[-PAD:], counts, counts[:PAD]])
    sm = np.convolve(ext, np.ones(SMOOTH) / SMOOTH, mode="same")
    med = np.median(sm[PAD:PAD + n])
    if med <= 0:
        return [], sm[PAD:PAD + n]
    idx, prop = find_peaks(-sm, prominence=PROM_FRAC * med, width=1, rel_height=0.5, wlen=WLEN)
    out = []
    for i, k in enumerate(idx):
        if not (PAD <= k < PAD + n):
            continue
        phi_min = (k - PAD) + 0.5
        lo = prop["left_ips"][i] - PAD + 0.5
        hi = prop["right_ips"][i] - PAD + 0.5
        out.append((phi_min % 360, lo % 360, hi % 360, prop["prominences"][i] / med))
    return sorted(out), sm[PAD:PAD + n]


def save(fig, name):
    for ext in ("png", "pdf"):
        fig.savefig(OUT / f"{name}.{ext}", dpi=140, bbox_inches="tight")
    plt.close(fig)
    print("wrote", OUT / f"{name}.pdf")


def band(ax, lo, hi, **kw):
    """Shade [lo, hi] in phi, also when it wraps through 0/360."""
    if lo <= hi:
        ax.axvspan(lo, hi, **kw)
    else:
        ax.axvspan(lo, 360, **kw)
        ax.axvspan(0, hi, **kw)


rows = []
for sp, sp_tex in SPECIES.items():
    # 1D, all p
    fig, axs = plt.subplots(len(TARGETS), len(POLS), figsize=(13, 3.2 * len(TARGETS)), squeeze=False)
    for i, t in enumerate(TARGETS):
        for j, pol in enumerate(POLS):
            ax = axs[i, j]
            h = hist(t, pol, f"Pion/{sp}/Central/cvt_phi12")
            if h is None:
                ax.text(0.5, 0.5, "no cvt_phi12", ha="center", transform=ax.transAxes)
                continue
            v, e = h.values(), h.axis().edges()
            found, sm = dips(v)
            for lo, hi in PHI_GAPS:
                ax.axvspan(lo, hi, color="gray", alpha=0.3, lw=0)
            ax.stairs(v, e, color="black", lw=0.8)
            ax.plot(0.5 * (e[1:] + e[:-1]), sm, color="tab:blue", lw=1, label=f"smoothed ({SMOOTH} deg)")
            for phi_min, lo, hi, depth in found:
                band(ax, lo, hi, color="red", alpha=0.15, lw=0)
                ax.axvline(phi_min, color="red", lw=1)
                ax.text(phi_min, 1.0, f"{phi_min:.0f}", transform=ax.get_xaxis_transform(), ha="center", va="bottom",
                        fontsize=7, color="red")
                rows.append(dict(species=sp, polarity=pol, target=t, p_lo=0.0, p_hi=3.0, phi_min=phi_min,
                                 phi_lo=lo, phi_hi=hi, depth=round(depth, 3), entries=int(v.sum())))
            print(f"{sp} {t} {pol} all p: " + ", ".join(f"{m:.1f} [{lo:.1f}, {hi:.1f}]" for m, lo, hi, _ in found))
            ax.set_xlim(0, 360)
            ax.set_xticks(range(0, 361, 30))
            ax.set_ylim(0, None)
            ax.set_title(f"{t} {pol}, {sp_tex} ({int(v.sum())} pions)", fontsize=10, pad=12)
            ax.set_xlabel(r"$\phi$ at CVT layer 12 [deg]")
            ax.set_ylabel("pions / 1 deg")
            ax.grid(alpha=0.3)
            if i == 0 and j == 0:
                ax.legend(fontsize=8, loc="lower right")
    fig.suptitle(f"CD {sp_tex}, before any pion cut: dips in $\\phi$ at CVT layer 12 "
                 f"(red: minimum and half-depth range; gray: RG-A gaps)")
    fig.tight_layout()
    save(fig, f"cvt_dips_{sp}")

    # vs p
    fig, axs = plt.subplots(len(TARGETS), len(POLS), figsize=(13, 3.6 * len(TARGETS)), squeeze=False)
    for i, t in enumerate(TARGETS):
        for j, pol in enumerate(POLS):
            ax = axs[i, j]
            h = hist(t, pol, f"Pion/{sp}/Central/cvt_phi12_vs_p")
            if h is None:
                ax.text(0.5, 0.5, "no cvt_phi12_vs_p", ha="center", transform=ax.transAxes)
                continue
            v, xe, ye = h.values(), h.axis(0).edges(), h.axis(1).edges()
            ax.pcolormesh(xe, ye, np.where(v > 0, v, np.nan).T, norm=LogNorm(), cmap="viridis", rasterized=True)
            for lo, hi in PHI_GAPS:
                for x in (lo, hi):
                    ax.axvline(x, color="red", ls="--", lw=0.8)
            for plo, phi_ in P_SLICES:
                sel = (ye[:-1] >= plo - 1e-9) & (ye[1:] <= phi_ + 1e-9)
                c = v[:, sel].sum(axis=1)
                found, _ = dips(c)
                pm = 0.5 * (plo + phi_)
                for phi_min, lo, hi, depth in found:
                    xerr = [[(phi_min - lo) % 360], [(hi - phi_min) % 360]]
                    ax.errorbar(phi_min, pm, xerr=xerr, yerr=[[pm - plo], [phi_ - pm]], fmt="o", ms=3, color="white",
                                mec="black", ecolor="white", elinewidth=1)
                    rows.append(dict(species=sp, polarity=pol, target=t, p_lo=plo, p_hi=phi_, phi_min=phi_min,
                                     phi_lo=lo, phi_hi=hi, depth=round(depth, 3), entries=int(c.sum())))
                print(f"{sp} {t} {pol} p [{plo}, {phi_}): " + ", ".join(f"{m:.1f} [{lo:.1f}, {hi:.1f}]" for m, lo, hi, _ in found))
            ax.set_xlim(0, 360)
            ax.set_xticks(range(0, 361, 30))
            ax.set_ylim(0, 3)
            ax.set_title(f"{t} {pol}, {sp_tex}", fontsize=10)
            ax.set_xlabel(r"$\phi$ at CVT layer 12 [deg]")
            ax.set_ylabel(r"$p$ [GeV/$c$]")
    fig.suptitle(f"CD {sp_tex}, before any pion cut: dip minima in p slices (white; bars = half-depth range), "
                 f"red dashed = RG-A gap edges")
    fig.tight_layout()
    save(fig, f"cvt_dips_vs_p_{sp}")

with open(OUT / "cvt_dips.csv", "w", newline="") as fh:
    w = csv.DictWriter(fh, fieldnames=list(rows[0]) if rows else ["species"])
    w.writeheader()
    for r in rows:
        w.writerow({k: (f"{x:.1f}" if k.startswith("phi") else x) for k, x in r.items()})
print("wrote", OUT / "cvt_dips.csv", f"({len(rows)} rows)")
