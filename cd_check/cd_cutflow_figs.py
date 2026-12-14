"""
cd_cutflow_figs.py : FD and CD charged-pion cutflows from the SIDIS-train run (run_ib_pion.sh CENTRAL=1 SIDIS=1).

Usage (from the clas-framework folder, after the run):
    python3 cd_check/cd_cutflow_figs.py [DIR, default /volatile/clas12/mtenorio/clas-framework/cd_check]

Reads   <dir>/logs/pion_sel_cd_sidis_<T>_<POL>.log, the cutflow tables printed by PionSelectionAlg:
          "pi- Selection FD", "pi- Selection CD" (and pi+), each with its two train-Q2 halves
          "(train Q2 < split)" and "(train Q2 >= split)".
Method  weighted count per stage = 5 x (Q2 < split) + (Q2 >= split)   (RGDSidisWagon keeps 1 in 5 events
        with 0.8 < Q2 < 2.0 GeV2); absolute efficiency = weighted count / weighted count at "All Pions".
        If a log has no split tables, its unweighted region table is used instead (printed as a warning).
Writes  <dir>/cutflow/cd_cutflow_<species>.png/.pdf   one figure per species (PiMinus, PiPlus); columns FD, CD;
          one line per target and polarity
          (color = target; OB solid line, filled circles; IB dashed line, open circles).
          The CD panels leave out "DC Fiducial" (it does not act on CD pions); the CSV keeps every row.
        <dir>/cutflow/cd_cutflow.csv       laid out like the survival table of the RG-D common analysis note: for each species,
          region and polarity, target blocks LD2, CxC, CuSn, each with its cuts in the order they are applied;
          columns species, region, polarity, target, cut, cumulative efficiency, step efficiency, then the
          counts (Q2 < split, Q2 >= split, weighted).
"""
import csv
import re
import sys
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

DIR = Path(sys.argv[1]) if len(sys.argv) > 1 else Path("/volatile/clas12/mtenorio/clas-framework/cd_check")
OUT = DIR / "cutflow"
OUT.mkdir(parents=True, exist_ok=True)
CONFIGS = [(t, p) for p in ("OB", "IB") for t in ("LD2", "CxC", "CuSn")]
COLOR = {"LD2": "black", "CxC": "#1f77b4", "CuSn": "#b8860b"}
LINESTYLE = {"OB": "-", "IB": "--"}
SPECIES = [("π⁻", r"$\pi^-$"), ("π⁺", r"$\pi^+$")]
SP_FILE = {"π⁻": "PiMinus", "π⁺": "PiPlus"}
REGIONS = ["FD", "CD"]
PRESCALE = 5
PLOT_SKIP = {"CD": {"DC Fiducial"}}  # stages left out of the plot only (not of the CSV)

TITLE_RE = re.compile(r"Cutflow: (.+?)\s*│")
ROW_RE = re.compile(r"^│ (.+?)\s+│\s+(\d+) │")
ANSI_RE = re.compile(r"\x1b\[[0-9;]*m")


def read_tables(path):
    """{table title: [(stage, count), ...]} for every cutflow table in a log."""
    tables, current = {}, None
    for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
        line = ANSI_RE.sub("", line)
        m = TITLE_RE.search(line)
        if m:
            current = m.group(1).strip()
            tables[current] = []
            continue
        if current is None:
            continue
        if "Overall efficiency" in line:
            current = None
            continue
        r = ROW_RE.match(line)
        if r and r.group(1).strip() != "Cut":
            tables[current].append((r.group(1).strip(), int(r.group(2))))
    return tables


rows, curves = [], {}
for t, pol in CONFIGS:
    log = DIR / "logs" / f"pion_sel_cd_sidis_{t}_{pol}.log"
    if not log.exists():
        print(f"WARNING: {log} not found, skipped")
        continue
    tables = read_tables(log)
    for sp, _ in SPECIES:
        for reg in REGIONS:
            base = f"{sp} Selection {reg}"
            low, high = tables.get(f"{base} (train Q² < split)"), tables.get(f"{base} (train Q² >= split)")
            if low and high:
                stages = [s for s, _ in low]
                weighted = [PRESCALE * a + b for (_, a), (_, b) in zip(low, high)]
                lows, highs = [c for _, c in low], [c for _, c in high]
            elif tables.get(base):
                print(f"WARNING: {log.name}: no train-Q2 split for '{base}', using the unweighted table")
                stages = [s for s, _ in tables[base]]
                weighted = [c for _, c in tables[base]]
                lows, highs = [""] * len(stages), [""] * len(stages)
            else:
                print(f"WARNING: {log.name}: no table '{base}'")
                continue
            abs_eff = [w / weighted[0] if weighted[0] else 0.0 for w in weighted]
            rel_eff = [1.0] + [w / v if v else 0.0 for v, w in zip(weighted[:-1], weighted[1:])]
            curves[(sp, reg, t, pol)] = (stages, abs_eff)
            for i, s in enumerate(stages):
                rows.append([sp, reg, pol, t, s, f"{abs_eff[i]:.4f}", f"{rel_eff[i]:.4f}", lows[i], highs[i], weighted[i]])
            print(f"{sp} {reg} {t}_{pol}: weighted all = {weighted[0]}, after all cuts = {weighted[-1]}, overall = {100 * abs_eff[-1]:.2f}%")

# Survival-table layout: species, then region, then polarity, then target blocks LD2, CxC, CuSn (cuts keep their applied order)
SP_ORDER = {sp: k for k, (sp, _) in enumerate(SPECIES)}
REG_ORDER = {r: k for k, r in enumerate(REGIONS)}
POL_ORDER = {"OB": 0, "IB": 1}
T_ORDER = {"LD2": 0, "CxC": 1, "CuSn": 2}
rows.sort(key=lambda r: (SP_ORDER[r[0]], REG_ORDER[r[1]], POL_ORDER[r[2]], T_ORDER[r[3]]))  # stable: cut order kept
with open(OUT / "cd_cutflow.csv", "w", newline="") as f:
    w = csv.writer(f)
    w.writerow(["species", "region", "polarity", "target", "cut", "cumulative_eff", "step_eff", "low_q2", "high_q2", "weighted"])
    w.writerows(rows)

for sp, sp_tex in SPECIES:
    fig, axs = plt.subplots(1, 2, figsize=(12, 4.8), sharey=True)
    for j, reg in enumerate(REGIONS):
        ax = axs[j]
        stages = None
        for t, pol in CONFIGS:
            if (sp, reg, t, pol) not in curves:
                continue
            stages, eff = curves[(sp, reg, t, pol)]
            keep = [k for k, s in enumerate(stages) if s not in PLOT_SKIP.get(reg, set())]
            stages, eff = [stages[k] for k in keep], [eff[k] for k in keep]
            ax.plot(range(len(stages)), [100 * e for e in eff], marker="o", ms=5, color=COLOR[t], ls=LINESTYLE[pol],
                    mfc=COLOR[t] if pol == "OB" else "none", label=f"{t} {pol}")
        if stages:
            ax.set_xticks(range(len(stages)))
            ax.set_xticklabels(stages, rotation=40, ha="right", fontsize=8)
        ax.set_title(f"{sp_tex} {reg}")
        ax.grid(alpha=0.3)
        if j == 0:
            ax.set_ylabel("weighted absolute efficiency [%]")
    axs[0].legend(fontsize=8, ncol=2)
    fig.suptitle(f"{sp_tex} cutflow, SIDIS train (weighted: 5 × Q² < 2 GeV² + Q² ≥ 2 GeV²)")
    fig.tight_layout()
    for ext in ("png", "pdf"):
        fig.savefig(OUT / f"cd_cutflow_{SP_FILE[sp]}.{ext}", dpi=140, bbox_inches="tight")
    plt.close(fig)
    print(f"Wrote {OUT}/cd_cutflow_{SP_FILE[sp]}.png, .pdf")
print(f"Wrote {OUT}/cd_cutflow.csv")
