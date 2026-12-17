"""
cd_vz_correction_fit.py : CD pion Vz correction, same method as the FD pion correction of vz_correction.py
(Mathieu Ouillon, python-electron-vz), with the CD p and theta ranges.

Method (as in vz_correction.py, pion mode):
  - per cell (60 deg phi slice s = 1..6 centred at 0, 60, 120, 180, -120, -60 deg; 10 deg phi bin i = 0..5 within it),
    p bin and theta bin, fit each foil peak in Vz with a Gaussian + constant (fit_peak, copied unchanged):
    upstream foil in Vz (-6, 1) cm, downstream foil in (-11, -6) cm, at least 200 entries in the window
  - per cell and p bin, fit mu(theta) and sigma(theta) of each foil with a weighted cubic (poly3_fit, copied unchanged);
    a cell with fewer than 4 good theta points keeps a constant equal to the reference (no correction)
  - reference (mu0, sigma0): the FD pion block <variant>_<pim|pip> of data/Vz/vz_corrector_params.txt
    (in the C++ the reference is then replaced by the pion cut windows with set_cut, as for the FD pions)
Input: CD pions passing every cut before the Vz cut (chi2PID, momentum, Delta-t, CVT fiducial), patch v5.14.
CD binning (input histograms Pion/<SPECIES>/Central/VzCells/vz_p_theta_s<s>_ph<i>, patch v5.13):
  Vz -13 to 0 cm (200 bins), p 0.2 to 3.0 GeV (0.4 GeV bins, 7), theta 35 to 125 deg (2 deg bins, 45).
LD2 has no correction (as in the FD).

Usage (from the clas-framework folder, after the v5.13 job):
    python3 -u cd_check/cd_vz_correction_fit.py [DIR, default /volatile/clas12/mtenorio/clas-framework/cd_check]
Reads   <DIR>/root/pion_sel_cd_sidis_<CxC|CuSn>_<OB|IB>.root, data/Vz/vz_corrector_params.txt (FD reference)
Writes  data/Vz/vz_corrector_params_cd.txt  blocks <variant>_cdpim / <variant>_cdpip, same format as the FD file
        <DIR>/vz/cd_vz_correction.pdf       one page per variant and species: fitted mu(theta) of each foil in the
                                            lowest p bin (points and cubic, every phi cell), and CD Vz summed over all
                                            cells before and after the correction (correction applied at bin centres)
"""
import sys
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.backends.backend_pdf import PdfPages
import numpy as np
from numpy.polynomial import polynomial as nppoly
from scipy.optimize import curve_fit
from scipy.special import expit
import uproot

DIR = Path(sys.argv[1]) if len(sys.argv) > 1 else Path("/volatile/clas12/mtenorio/clas-framework/cd_check")
FD_PARAMS = Path("data/Vz/vz_corrector_params.txt")
CD_PARAMS = Path("data/Vz/vz_corrector_params_cd.txt")
OUT = DIR / "vz"
OUT.mkdir(parents=True, exist_ok=True)

TARGETS = {"CxC": "cxc", "CuSn": "cusn"}
POLS = {"OB": "outbending", "IB": "inbending"}
SPECIES = {"pim": "PiMinus", "pip": "PiPlus"}

# Same constants as vz_correction.py
N_SECTORS, N_PHI, POLY_DEG = 6, 6, 3
N_POLY = POLY_DEG + 1
MIN_ENTRIES = 200
PHI_HALF_WIDTH, PHI_BINW = 30.0, 10.0
SECTOR_PHI_CENTER = [0.0, 60.0, 120.0, 180.0, -120.0, -60.0]
WIN_LO, WIN_HI = (-6.0, 1.0), (-11.0, -6.0)   # pion peak windows of vz_correction.py


# ---- copied unchanged from vz_correction.py -----------------------------------------------------------------------
def gaussian(x, A, mu, sigma, C):
    return A * np.exp(-0.5 * ((x - mu) / sigma) ** 2) + C


def fit_peak(vz_centers, counts_1d, window):
    nan5 = (np.nan, np.nan, np.nan, np.nan, False)
    mask = (vz_centers >= window[0]) & (vz_centers <= window[1])
    c, v = vz_centers[mask], counts_1d[mask]
    if v.sum() < MIN_ENTRIES or len(c) < 5:
        return nan5
    imax = int(np.argmax(v))
    tail = np.concatenate([v[:2], v[-2:]])
    seed = [max(v[imax] - np.median(tail), 1.0), c[imax], 0.6, np.median(tail)]
    sigma_fit = np.sqrt(np.maximum(v, 1.0))
    try:
        popt, pcov = curve_fit(
            gaussian, c, v, p0=seed, sigma=sigma_fit, absolute_sigma=True,
            bounds=([0, window[0], 0.3, -np.inf],
                    [np.inf, window[1], 2.5, np.inf]),
            maxfev=5000,
        )
        perr = np.sqrt(np.diag(pcov))
    except (RuntimeError, ValueError):
        return nan5
    mu, sig = popt[1], abs(popt[2])
    mu_err, sig_err = perr[1], perr[2]
    if sig <= 0 or not np.isfinite(mu_err) or not np.isfinite(sig_err):
        return nan5
    if sig_err > 0.3 * sig or mu_err > 0.5 * sig:
        return nan5
    return mu, sig, mu_err, sig_err, True


def poly3_fit(x, y, yerr, fallback_const):
    ok = np.isfinite(y) & np.isfinite(yerr) & (yerr > 0)
    if ok.sum() < N_POLY:
        c = np.zeros(N_POLY)
        c[0] = fallback_const
        return c, np.nan, np.nan
    xs, ys, w = x[ok], y[ok], 1.0 / yerr[ok]
    try:
        coeffs = nppoly.polyfit(xs, ys, POLY_DEG, w=w)
    except (np.linalg.LinAlgError, ValueError):
        c = np.zeros(N_POLY)
        c[0] = fallback_const
        return c, np.nan, np.nan
    return coeffs, float(xs.min()), float(xs.max())
# -------------------------------------------------------------------------------------------------------------------


def fd_reference(key):
    """mu0_lo sigma0_lo mu0_hi sigma0_hi of block <key> in the FD params file."""
    for line in FD_PARAMS.read_text().splitlines():
        t = line.split()
        if t and t[0] == key:
            return tuple(float(x) for x in t[1:5])
    sys.exit(f"no block {key} in {FD_PARAMS}")


def apply_cell(vz, th, coefs, dom, ref):
    """apply_correction of vz_correction.py for one cell and p bin (arrays vz, th of the same shape)."""
    mu0_lo, s0_lo, mu0_hi, s0_hi = ref
    thc = np.clip(th, dom[0] if np.isfinite(dom[0]) else 6.0, dom[1] if np.isfinite(dom[1]) else 30.0)
    ev = lambda c: nppoly.polyval(thc, c)
    mlo, mhi = ev(coefs["mu_lo"]), ev(coefs["mu_hi"])
    slo, shi = np.maximum(ev(coefs["sig_lo"]), 0.01), np.maximum(ev(coefs["sig_hi"]), 0.01)
    zlo, zhi = (vz - mlo) / slo, (vz - mhi) / shi
    vlo, vhi = mu0_lo + s0_lo * zlo, mu0_hi + s0_hi * zhi
    w = expit(0.5 * (zhi**2 - zlo**2) + np.log(shi / slo))
    return vhi + w * (vlo - vhi)


blocks, pages = [], []
for tname, tkey in TARGETS.items():
    for pol, pkey in POLS.items():
        fn = DIR / "root" / f"pion_sel_cd_sidis_{tname}_{pol}.root"
        if not fn.exists():
            print(f"missing {fn}")
            continue
        f = uproot.open(fn)
        for tag, sp in SPECIES.items():
            variant = f"{tkey}_{pkey}"
            ref = fd_reference(f"{variant}_{tag}")
            h0 = f[f"Pion/{sp}/Central/VzCells/vz_p_theta_s1_ph0"]
            vz_e, p_e, th_e = (h0.axis(i).edges() for i in range(3))
            vz_c, th_c = 0.5 * (vz_e[1:] + vz_e[:-1]), 0.5 * (th_e[1:] + th_e[:-1])
            n_p = len(p_e) - 1
            rows, n_good, n_cells = [], 0, 0
            before = np.zeros(len(vz_c))
            after = np.zeros(len(vz_c))
            mu_pts = []   # (theta, mu_lo, mu_hi, coefs) for the lowest p bin, for the check page
            for s in range(1, N_SECTORS + 1):
                for ip in range(n_p):
                    for iphi in range(N_PHI):
                        arr = f[f"Pion/{sp}/Central/VzCells/vz_p_theta_s{s}_ph{iphi}"].values()   # (vz, p, theta)
                        fits = {k: np.full(len(th_c), np.nan) for k in
                                ("mu_lo", "sig_lo", "mu_lo_e", "sig_lo_e", "mu_hi", "sig_hi", "mu_hi_e", "sig_hi_e")}
                        for it in range(len(th_c)):
                            sl = arr[:, ip, it]
                            for pk, win in (("lo", WIN_LO), ("hi", WIN_HI)):
                                m, sg, me, se, ok = fit_peak(vz_c, sl, win)
                                if ok:
                                    fits[f"mu_{pk}"][it], fits[f"sig_{pk}"][it] = m, sg
                                    fits[f"mu_{pk}_e"][it], fits[f"sig_{pk}_e"][it] = me, se
                        coefs = {}
                        coefs["mu_lo"], tmin, tmax = poly3_fit(th_c, fits["mu_lo"], fits["mu_lo_e"], ref[0])
                        coefs["sig_lo"], _, _ = poly3_fit(th_c, fits["sig_lo"], fits["sig_lo_e"], ref[1])
                        coefs["mu_hi"], _, _ = poly3_fit(th_c, fits["mu_hi"], fits["mu_hi_e"], ref[2])
                        coefs["sig_hi"], _, _ = poly3_fit(th_c, fits["sig_hi"], fits["sig_hi_e"], ref[3])
                        dom = (tmin, tmax)
                        n_cells += 1
                        n_good += int(np.isfinite(tmin))
                        rows.append(f"{s} {ip} {iphi}  "
                                    + " ".join(f"{c:.10g}" for k in ("mu_lo", "mu_hi", "sig_lo", "sig_hi") for c in coefs[k])
                                    + f"  {tmin:.10g} {tmax:.10g}")
                        # before / after at bin centres
                        VZ, TH = np.meshgrid(vz_c, th_c, indexing="ij")
                        w = arr[:, ip, :]
                        before += w.sum(axis=1)
                        vzc = apply_cell(VZ, TH, coefs, dom, ref)
                        after += np.histogram(vzc.ravel(), bins=vz_e, weights=w.ravel())[0]
                        if ip == 0:
                            mu_pts.append((fits["mu_lo"], fits["mu_hi"], coefs, dom))
            key = f"{variant}_cd{tag}"
            blocks.append((f"{key} {ref[0]:.10g} {ref[1]:.10g} {ref[2]:.10g} {ref[3]:.10g} "
                           f"{p_e[0]:.10g} {p_e[1] - p_e[0]:.10g} {n_p}", rows))
            print(f"{key}: {n_good} of {n_cells} (cell, p bin) with a theta fit; the rest keep no correction; "
                  f"entries {int(before.sum()):,}")
            pages.append((key, th_c, mu_pts, vz_c, before, after, ref))

if not blocks:
    sys.exit("no input files")

with open(CD_PARAMS, "w") as out:
    out.write("# CD pion Vz correction params (cd_check/cd_vz_correction_fit.py), same format as vz_corrector_params.txt\n")
    out.write("# Schema: line 1 n_variants n_phi n_sectors n_poly; per block: variant_key mu0_lo sigma0_lo mu0_hi sigma0_hi"
              " p_lo p_binw n_p, then n_sectors*n_p*n_phi rows: sector ip iphi c_mu_lo[4] c_mu_hi[4] c_sig_lo[4]"
              " c_sig_hi[4] th_min th_max\n")
    out.write("# 'sector' = 60 deg phi slice centred at 0, 60, 120, 180, -120, -60 deg (CD pions have no FD sector)\n")
    out.write(f"{len(blocks)} {N_PHI} {N_SECTORS} {N_POLY}\n")
    for head, rows in blocks:
        out.write(head + "\n")
        out.write("\n".join(rows) + "\n")
print(f"wrote {CD_PARAMS} ({len(blocks)} blocks)")

pdf_path = OUT / "cd_vz_correction.pdf"
with PdfPages(pdf_path) as pdf:
    for key, th_c, mu_pts, vz_c, before, after, ref in pages:
        fig, (a1, a2) = plt.subplots(1, 2, figsize=(11, 4.2))
        xx = np.linspace(th_c[0], th_c[-1], 100)
        for mlo, mhi, coefs, dom in mu_pts:
            a1.plot(th_c, mlo, ".", ms=2, color="tab:blue", alpha=0.5)
            a1.plot(th_c, mhi, ".", ms=2, color="tab:red", alpha=0.5)
            if np.isfinite(dom[0]):
                x = xx[(xx >= dom[0]) & (xx <= dom[1])]
                a1.plot(x, nppoly.polyval(x, coefs["mu_lo"]), lw=0.6, color="tab:blue")
                a1.plot(x, nppoly.polyval(x, coefs["mu_hi"]), lw=0.6, color="tab:red")
        a1.set_xlabel(r"$\theta$ [deg]")
        a1.set_ylabel(r"fitted foil $\mu$ [cm]")
        a1.set_title(r"p $\in$ [0.2, 0.6) GeV, all 36 $\phi$ cells (blue upstream, red downstream)", fontsize=9)
        a2.step(vz_c, before, where="mid", color="0.5", lw=1, label="raw")
        a2.step(vz_c, after, where="mid", color="k", lw=1.2, label="corrected")
        for mu, sg in ((ref[0], ref[1]), (ref[2], ref[3])):
            a2.axvspan(mu - 3 * sg, mu + 3 * sg, color="tab:green", alpha=0.15, lw=0)
        a2.set_xlabel(r"$v_z$ [cm]")
        a2.set_ylabel("entries per bin")
        a2.set_title(r"CD $v_z$, all cells; green: reference $\mu_0 \pm 3\sigma_0$ (FD pion block)", fontsize=9)
        a2.legend(fontsize=8)
        fig.suptitle(key)
        fig.tight_layout()
        pdf.savefig(fig)
        plt.close(fig)
print(f"wrote {pdf_path}")
