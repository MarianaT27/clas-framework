"""
cd_dt_figs.py : Delta-t for central-detector (CD) charged pions, IB and OB, same procedure as
ib_check/pion/dt_figs.py (common note Sec. 5.1), applied to the CD.

Usage (from the clas-framework folder, after run_ib_pion.sh CENTRAL=1 SIDIS=1):
    python3 cd_check/cd_dt_figs.py [DIR, default /volatile/clas12/mtenorio/clas-framework/cd_check] [NSIG, default 1.5]

Procedure:
  1. Delta-t vs p, separately for pi+ and pi-, in 23 momentum bins of 0.1 GeV from 0.2 to 2.5 GeV
     (the histogram has 0.1 GeV bins, so each fit bin is one histogram column).
  2. A Gaussian fit in each bin in mu +- NSIG sigma (default 1.5), iterated 3 times, starting at the peak
     with sigma from its FWHM / 2.355. Bins with < 100 entries or a failed fit are skipped.
  3. mu(p) fitted with Eq. 11 (a p^2 + b p + c) and sigma(p) with Eq. 12 (sqrt(s0^2 + (k/p)^2) + c_s p),
     with p = bin centre and the fit errors as weights.
  4. Selection window mu(p) +- 3 sigma(p).
The histogram is filled before any pion cut, for CD pions (status 4000-5999) with a CTOF hit;
Delta-t = (t_CTOF - t_start) - path / (beta_pi c).

Reads   <DIR>/root/pion_sel_cd_sidis_<T>_<POL>.root   Pion/Pi{Plus,Minus}/Central/delta_t_vs_p
Writes  <DIR>/dt/
        cd_dt_bins_<POL>_<species>_<T>.png/.pdf   Gaussian fits in the 23 bins (display range mu +- 4 sigma)
        cd_dt_vs_p_<species>.png/.pdf             Delta-t vs p (rows LD2, CxC, CuSn; columns OB, IB) with the bin
                                                  centroids and the mu +- 3 sigma window; 2D histogram rasterized
        cd_dt_bin_fits.csv                        the fit of every bin
        cd_dt_params.csv                          Eq. 11/12 parameters and their errors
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
from scipy.optimize import curve_fit

DIR = Path(sys.argv[1]) if len(sys.argv) > 1 else Path("/volatile/clas12/mtenorio/clas-framework/cd_check")
NSIG = float(sys.argv[2]) if len(sys.argv) > 2 else 1.5
OUT = DIR / "dt"
OUT.mkdir(parents=True, exist_ok=True)
TARGETS = ["LD2", "CxC", "CuSn"]
POLS = ["OB", "IB"]
SPECIES = {"PiMinus": r"$\pi^-$", "PiPlus": r"$\pi^+$"}
COLOR = {"LD2": "black", "CxC": "#1f77b4", "CuSn": "#b8860b"}
P_EDGES = np.round(np.arange(0.2, 2.5 + 1e-9, 0.1), 1)  # 23 bins of 0.1 GeV
MIN_ENTRIES, PASSES = 100, 3
PAR_NAMES = ["a_mu", "b_mu", "c_mu", "sigma0", "k", "c_sigma"]


def mu_f(p, a, b, c):  # Eq. 11
    return a * p**2 + b * p + c


def sig_f(p, s0, k, cs):  # Eq. 12
    return np.sqrt(s0**2 + (k / p) ** 2) + cs * p


def gauss(x, n, m, s):
    return n * np.exp(-0.5 * ((x - m) / s) ** 2)


def find(f, suffix):
    for k in f.keys(recursive=True, cycle=False):
        if k.endswith(suffix):
            return f[k]
    return None


def load(pol, t, sp):
    fn = DIR / "root" / f"pion_sel_cd_sidis_{t}_{pol}.root"
    if not fn.exists():
        return None
    h = find(uproot.open(fn), f"Pion/{sp}/Central/delta_t_vs_p")
    return None if h is None else (h.values(), h.axis(0).edges(), h.axis(1).edges())


def fit_bin(y, yc, nsig):
    """Gaussian fit in mu +- nsig sigma around the peak, iterated PASSES times; start from the FWHM.
    Returns (popt, perr, fit_lo, fit_hi, chi2ndf) or None."""
    if y.sum() < MIN_ENTRIES:
        return None
    ys = np.convolve(y, np.ones(3) / 3, mode="same")  # 3-bin smoothing, only to locate the peak and FWHM
    i0 = int(np.argmax(ys))
    half = ys[i0] / 2
    il, ir = i0, i0
    while il > 0 and ys[il] > half:
        il -= 1
    while ir < len(ys) - 1 and ys[ir] > half:
        ir += 1
    m, s = yc[i0], max((yc[ir] - yc[il]) / 2.355, yc[1] - yc[0])
    popt = perr = None
    for _ in range(PASSES):
        win = np.abs(yc - m) < nsig * s
        if win.sum() < 5:
            return None
        try:
            popt, pcov = curve_fit(gauss, yc[win], y[win], p0=[y[win].max(), m, s],
                                   sigma=np.sqrt(np.maximum(y[win], 1)), absolute_sigma=True, maxfev=10000)
        except RuntimeError:
            return None
        m, s = popt[1], abs(popt[2])
        perr = np.sqrt(np.diag(pcov))
    win = np.abs(yc - m) < nsig * s
    chi2 = np.sum((y[win] - gauss(yc[win], *popt)) ** 2 / np.maximum(y[win], 1)) / max(win.sum() - 3, 1)
    return popt, perr, m - nsig * s, m + nsig * s, chi2


def save(fig, name):
    for ext in ("png", "pdf"):
        fig.savefig(OUT / f"{name}.{ext}", dpi=140, bbox_inches="tight")
    plt.close(fig)
    print("wrote", OUT / f"{name}.pdf")


bin_rows, par_rows, ours, points, hists = [], [], {}, {}, {}
for pol in POLS:
    for sp in SPECIES:
        for t in TARGETS:
            d = load(pol, t, sp)
            if d is None:
                print(f"missing: {t} {pol} {sp}")
                continue
            hists[(pol, sp, t)] = d
            v, xe, ye = d
            yc = 0.5 * (ye[1:] + ye[:-1])
            nbin = len(P_EDGES) - 1
            fig, axs = plt.subplots(4, 6, figsize=(20, 12))
            for ax in axs.flat[nbin:]:
                ax.set_visible(False)
            pc, mf, me, sf, se = [], [], [], [], []
            for i, (lo, hi) in enumerate(zip(P_EDGES[:-1], P_EDGES[1:])):
                ax = axs.flat[i]
                sel = (xe[:-1] >= lo - 1e-9) & (xe[1:] <= hi + 1e-9)
                y = v[sel].sum(axis=0)
                r = fit_bin(y, yc, NSIG)
                ax.set_title(rf"$p\in$[{lo:.1f}, {hi:.1f}) GeV", fontsize=9)
                ax.tick_params(labelsize=7)
                if r is None:
                    ax.text(0.5, 0.5, f"no fit ({int(y.sum())} entries)", ha="center", transform=ax.transAxes, fontsize=8)
                    continue
                popt, perr, flo, fhi, chi2 = r
                m, s = popt[1], abs(popt[2])
                xlo, xhi = m - 4 * s, m + 4 * s
                show = (yc >= xlo) & (yc <= xhi)
                ax.errorbar(yc[show], y[show], yerr=np.sqrt(y[show]), fmt="o", ms=1.5, color=COLOR[t], elinewidth=0.5)
                ax.set_xlim(xlo, xhi)
                xx = np.linspace(flo, fhi, 200)
                ax.plot(xx, gauss(xx, *popt), color="red", lw=1.2)
                ax.text(0.97, 0.95, f"$\\mu$={m:.3f} ns\n$\\sigma$={s:.3f} ns\n$\\chi^2_\\nu$={chi2:.1f}",
                        transform=ax.transAxes, ha="right", va="top", fontsize=7,
                        bbox=dict(facecolor="white", edgecolor="gray", lw=0.5))
                if i >= nbin - 6:
                    ax.set_xlabel(r"$\Delta t$ [ns]", fontsize=8)
                pm = 0.5 * (lo + hi)
                pc.append(pm); mf.append(m); me.append(perr[1]); sf.append(s); se.append(perr[2])
                bin_rows.append(dict(polarity=pol, species=sp, target=t, p_lo=lo, p_hi=hi, entries=int(y.sum()),
                                     mu=m, mu_err=perr[1], sigma=s, sigma_err=perr[2], fit_lo=flo, fit_hi=fhi, chi2ndf=chi2))
            fig.suptitle(f"CD {t} {pol}, {SPECIES[sp]}: Gaussian fits in 0.1 GeV momentum bins "
                         f"(fit range $\\mu\\pm{NSIG:g}\\sigma$ of each bin)", fontsize=13)
            fig.tight_layout()
            save(fig, f"cd_dt_bins_{pol}_{sp}_{t}")
            pc, mf, me, sf, se = map(np.array, (pc, mf, me, sf, se))
            points[(pol, sp, t)] = (pc, mf, me, sf, se)
            try:
                pm_, cm_ = curve_fit(mu_f, pc, mf, sigma=me, absolute_sigma=True)
                ps_, cs_ = curve_fit(sig_f, pc, sf, sigma=se, p0=[0.1, 0.05, 0.0], absolute_sigma=True, maxfev=20000)
            except (RuntimeError, TypeError, ValueError):
                print(f"Eq. 11/12 fit failed: {t} {pol} {sp}")
                continue
            ours[(pol, sp, t)] = (pm_, ps_)
            vals = np.concatenate([pm_, ps_])
            errs = np.concatenate([np.sqrt(np.diag(cm_)), np.sqrt(np.diag(cs_))])
            row = dict(polarity=pol, species=sp, target=t)
            row.update({n: v_ for n, v_ in zip(PAR_NAMES, vals)})
            row.update({n + "_err": e for n, e in zip(PAR_NAMES, errs)})
            par_rows.append(row)

pgrid = np.linspace(P_EDGES[0] + 0.05, P_EDGES[-1] - 0.05, 300)
for sp in SPECIES:
    fig, axs = plt.subplots(len(TARGETS), len(POLS), figsize=(11, 4 * len(TARGETS)), squeeze=False)
    for i, t in enumerate(TARGETS):
        for j, pol in enumerate(POLS):
            ax = axs[i, j]
            d = hists.get((pol, sp, t))
            if d is None:
                continue
            v, xe, ye = d
            ax.pcolormesh(xe, ye, np.where(v > 0, v, np.nan).T, norm=LogNorm(), cmap="viridis", rasterized=True)
            if (pol, sp, t) in points:
                pc, mf, me, sf, se = points[(pol, sp, t)]
                ax.errorbar(pc, mf, yerr=sf, fmt="o", ms=2.5, color="white", elinewidth=0.8, label=r"bin $\mu\pm\sigma$")
            if (pol, sp, t) in ours:
                pm_, ps_ = ours[(pol, sp, t)]
                m, s = mu_f(pgrid, *pm_), sig_f(pgrid, *ps_)
                ax.plot(pgrid, m, color="red", lw=1.2, label=r"$\mu$ (Eq. 11)")
                ax.plot(pgrid, m + 3 * s, color="red", ls="--", lw=1.2, label=r"$\mu\pm3\sigma$ (Eq. 11, 12)")
                ax.plot(pgrid, m - 3 * s, color="red", ls="--", lw=1.2)
            for pe in (P_EDGES[0], P_EDGES[-1]):
                ax.axvline(pe, color="gray", ls=":", lw=1)
            ax.set_xlim(0, 3)
            ax.set_ylim(-2, 2)
            ax.set_xlabel(r"$p$ [GeV/$c$]")
            ax.set_ylabel(r"$\Delta t$ [ns]")
            ax.set_title(f"CD {t} {pol}, {SPECIES[sp]}")
            ax.legend(fontsize=7, loc="upper right", facecolor="lightgray")
    fig.suptitle(f"CD {SPECIES[sp]} $\\Delta t$ vs $p$ (gray dotted: fitted momentum range [{P_EDGES[0]:.1f}, {P_EDGES[-1]:.1f}] GeV)")
    fig.tight_layout()
    save(fig, f"cd_dt_vs_p_{sp}")


def write_csv(name, rows):
    if not rows:
        return
    keys = list(dict.fromkeys(k for r in rows for k in r))
    with open(OUT / name, "w", newline="") as fh:
        w = csv.DictWriter(fh, fieldnames=keys)
        w.writeheader()
        w.writerows(rows)
    print("wrote", OUT / name, f"({len(rows)} rows)")


write_csv("cd_dt_bin_fits.csv", bin_rows)
write_csv("cd_dt_params.csv", par_rows)
print(f"\n{'pol':3s} {'species':8s} {'target':6s}" + "".join(f"{n:>11s}" for n in PAR_NAMES))
for r in par_rows:
    print(f"{r['polarity']:3s} {r['species']:8s} {r['target']:6s}" + "".join(f"{r[n]:+11.6f}" for n in PAR_NAMES))
