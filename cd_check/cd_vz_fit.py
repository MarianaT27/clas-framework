"""
cd_vz_fit.py : per-foil Vz windows for central-detector (CD) charged pions on the solid targets, with the method of
the common note (Sec. 3.2.3.2, Eqs. 10-11; used for pions in Sec. 5.2, Table 12), applied to the raw CD Vz.

Usage (from the clas-framework folder, after run_ib_pion.sh CENTRAL=1 SIDIS=1 with patch v5.2 or later):
    python3 cd_check/cd_vz_fit.py [DIR, default /volatile/clas12/mtenorio/clas-framework/cd_check]

Reads   <DIR>/root/pion_sel_cd_sidis_<T>_<POL>.root, T = CxC, CuSn; POL = OB, IB
          Pion/Pi{Plus,Minus}/Central/vz     CD raw Vz, before any pion cut, 0.4 cm bins
Fit     Eq. 10: f(Vz) = A1 V(Vz - mu1; sG1, gL1) + A2 V(Vz - mu2; sG2, gL2) + C, two area-normalized Voigt
        profiles plus a flat pedestal, in Vz [-15, 5] cm (the LD2 window range).
        Start values: mu = highest bin in [-12, -5.5) (upstream: Cu / C1) and in [-5.5, 0] (downstream: Sn / C2),
        sG = 0.5 cm, gL = 0.1 cm, C = median of the bins outside [-12, 0].
        Eq. 11: FWHM = 0.5346 (2 gL) + sqrt(0.2166 (2 gL)^2 + (2 sqrt(2 ln 2) sG)^2); sigma_eff = FWHM / (2 sqrt(2 ln 2)).
        Window per foil = mu +- 3 sigma_eff.
Drawn   points = data; target-colored solid = total fit; dashed = each Voigt; red dashed = mu +- 3 sigma_eff;
        gray dotted = FD windows of the common note Table 12 (corrected FD Vz), for comparison only.
Writes  <DIR>/vz/cd_vz_fit_<species>.png/.pdf    rows CxC, CuSn; columns OB, IB
        <DIR>/vz/cd_vz_fit.csv                    one row per species, polarity, target, foil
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
from scipy.special import voigt_profile

DIR = Path(sys.argv[1]) if len(sys.argv) > 1 else Path("/volatile/clas12/mtenorio/clas-framework/cd_check")
OUT = DIR / "vz"
OUT.mkdir(parents=True, exist_ok=True)
TARGETS = ["CxC", "CuSn"]
POLS = ["OB", "IB"]
SPECIES = {"PiMinus": r"$\pi^-$", "PiPlus": r"$\pi^+$"}
COLOR = {"LD2": "black", "CxC": "#1f77b4", "CuSn": "#b8860b"}
FOILS = {"CxC": ("C1", "C2"), "CuSn": ("Cu", "Sn")}
FIT_RANGE = (-15.0, 5.0)
SPLIT = -5.5
K = 2.0 * np.sqrt(2.0 * np.log(2.0))
# Common note Table 12 (FD, corrected Vz): (upstream window, downstream window) [cm]
TABLE12 = {
    ("CuSn", "OB", "PiMinus"): ((-9.12, -6.43), (-3.97, -1.68)), ("CuSn", "OB", "PiPlus"): ((-8.99, -6.57), (-4.00, -1.64)),
    ("CuSn", "IB", "PiMinus"): ((-9.22, -6.44), (-4.20, -1.65)), ("CuSn", "IB", "PiPlus"): ((-9.12, -6.56), (-4.15, -1.75)),
    ("CxC", "OB", "PiMinus"): ((-9.05, -6.58), (-3.97, -1.64)), ("CxC", "OB", "PiPlus"): ((-8.88, -6.69), (-4.03, -1.58)),
    ("CxC", "IB", "PiMinus"): ((-9.13, -6.36), (-4.09, -1.47)), ("CxC", "IB", "PiPlus"): ((-9.06, -6.54), (-4.08, -1.62)),
}


def find(f, suffix):
    for k in f.keys(recursive=True, cycle=False):
        if k.endswith(suffix):
            return f[k]
    return None


def model(x, a1, m1, s1, g1, a2, m2, s2, g2, c):
    return a1 * voigt_profile(x - m1, s1, g1) + a2 * voigt_profile(x - m2, s2, g2) + c


def fwhm(s, g):
    return 0.5346 * 2 * g + np.sqrt(0.2166 * (2 * g) ** 2 + (K * s) ** 2)


def fit(x, y, bw):
    up = (x >= -12) & (x < SPLIT)
    dn = (x >= SPLIT) & (x <= 0)
    side = ~(up | dn)
    c0 = float(np.median(y[side])) if side.any() else 0.0
    m1, m2 = x[up][np.argmax(y[up])], x[dn][np.argmax(y[dn])]
    a1 = max((y[up] - c0).sum() * bw, 1.0)
    a2 = max((y[dn] - c0).sum() * bw, 1.0)
    p0 = [a1, m1, 0.5, 0.1, a2, m2, 0.5, 0.1, max(c0, 0.0)]
    lo = [0, -12, 0.05, 0, 0, SPLIT, 0.05, 0, 0]
    hi = [np.inf, SPLIT, 3, 3, np.inf, 0, 3, 3, np.inf]
    err = np.sqrt(np.maximum(y, 1.0))
    p, cov = curve_fit(model, x, y, p0=p0, sigma=err, absolute_sigma=True, bounds=(lo, hi), maxfev=20000)
    chi2 = float((((y - model(x, *p)) / err) ** 2).sum())
    return p, np.sqrt(np.diag(cov)), chi2 / max(len(x) - len(p), 1)


rows = []
for sp, sp_tex in SPECIES.items():
    fig, axs = plt.subplots(len(TARGETS), len(POLS), figsize=(12, 3.6 * len(TARGETS)), squeeze=False)
    for i, t in enumerate(TARGETS):
        for j, pol in enumerate(POLS):
            ax = axs[i, j]
            fn = DIR / "root" / f"pion_sel_cd_sidis_{t}_{pol}.root"
            h = find(uproot.open(fn), f"Pion/{sp}/Central/vz") if fn.exists() else None
            if h is None:
                ax.text(0.5, 0.5, "no histogram", ha="center", transform=ax.transAxes)
                print(f"{sp} {t} {pol}: no Central/vz")
                continue
            v, e = h.values(), h.axis().edges()
            c = 0.5 * (e[1:] + e[:-1])
            bw = float(e[1] - e[0])
            sel = (c >= FIT_RANGE[0]) & (c <= FIT_RANGE[1])
            x, y = c[sel], v[sel]
            ax.errorbar(x, y, yerr=np.sqrt(y), fmt="o", ms=2.5, color=COLOR[t], lw=0.8, label=f"CD raw ({int(v.sum())})")
            try:
                p, perr, chi2ndf = fit(x, y, bw)
            except RuntimeError as exc:
                print(f"{sp} {t} {pol}: fit failed ({exc})")
                ax.set_title(f"{t} {pol}, {sp_tex}: fit failed", fontsize=10)
                continue
            xf = np.linspace(*FIT_RANGE, 1000)
            ax.plot(xf, model(xf, *p), color=COLOR[t], lw=1.3, label=rf"Eq. 10 fit, $\chi^2$/ndf = {chi2ndf:.1f}")
            txt = []
            for k, foil in enumerate(FOILS[t]):
                a, m, s, g = p[4 * k:4 * k + 4]
                fw = fwhm(s, g)
                se = fw / K
                wlo, whi = m - 3 * se, m + 3 * se
                ax.plot(xf, a * voigt_profile(xf - m, s, g) + p[8], color=COLOR[t], lw=0.9, ls="--")
                for xx in (wlo, whi):
                    ax.axvline(xx, color="red", ls="--", lw=1)
                for xx in TABLE12[(t, pol, sp)][k]:
                    ax.axvline(xx, color="gray", ls=":", lw=1)
                txt.append(rf"{foil}: $\mu$ = {m:.2f}, $\sigma_{{eff}}$ = {se:.2f}, [{wlo:.2f}, {whi:.2f}]")
                rows.append([sp, pol, t, foil, f"{m:.3f}", f"{perr[4 * k + 1]:.3f}", f"{s:.3f}", f"{g:.3f}",
                             f"{fw:.3f}", f"{se:.3f}", f"{wlo:.2f}", f"{whi:.2f}", f"{chi2ndf:.2f}"])
                print(f"{sp:8s} {pol} {t:4s} {foil:2s}: mu = {m:7.3f}, sigma_G = {s:.3f}, gamma_L = {g:.3f}, "
                      f"sigma_eff = {se:.3f}  ->  [{wlo:.2f}, {whi:.2f}] cm   (chi2/ndf = {chi2ndf:.2f})")
            ax.text(0.02, 0.97, "\n".join(txt) + "\n[cm]", transform=ax.transAxes, va="top", fontsize=7.5)
            ax.set_xlim(*FIT_RANGE)
            ax.set_ylim(0, 1.45 * y.max())
            ax.set_title(f"{t} {pol}, {sp_tex}", fontsize=10)
            ax.set_xlabel(r"CD raw $V_z$ [cm]")
            ax.set_ylabel(f"counts / {bw:g} cm")
            ax.legend(fontsize=7.5, loc="upper right")
    fig.suptitle(f"CD {sp_tex} raw $V_z$, before any pion cut: Eq. 10 fit; red dashed = $\\mu \\pm 3\\sigma_{{eff}}$; "
                 "gray dotted = FD Table 12 (corrected Vz)", fontsize=10)
    fig.tight_layout()
    for ext in ("png", "pdf"):
        fig.savefig(OUT / f"cd_vz_fit_{sp}.{ext}", dpi=140, bbox_inches="tight")
    plt.close(fig)
    print("wrote", OUT / f"cd_vz_fit_{sp}.pdf")

with open(OUT / "cd_vz_fit.csv", "w", newline="") as f:
    w = csv.writer(f)
    w.writerow(["species", "polarity", "target", "foil", "mu", "mu_err", "sigma_G", "gamma_L", "FWHM", "sigma_eff",
                "window_lo", "window_hi", "chi2_ndf"])
    w.writerows(rows)
print("wrote", OUT / "cd_vz_fit.csv")
