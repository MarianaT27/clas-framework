// pair_study.C : look at the photon pairs of photon_pairs (photon_check v10): sectors, calorimeter layers, and the
// energy dependence of the pi0 mass for PCAL-only and PCAL+ECAL photons.
//
// Usage (from the clas-framework folder):
//   root -l -b -q 'photon_check/pair_study.C+("<photon_check_dir>", "<out_dir>", "OB", 0.2, 2.5, 1.1, 0.05, 0.30, 0.11, 0.15)'
//   arguments: base folder, output folder, polarity (OB|IB), photon energy range of page 3 [GeV],
//              upper E1 of pages 4 to 8 (symmetric pairs) [GeV], IM(gg) fit range of pages 4 to 8 [GeV],
//              IM(gg) window of pages 1 to 3 [GeV] (uncorrected IM; 0.0, 0.4 keeps all pairs)
//
// Reads:  <photon_check_dir>/runs.txt                          the run list run_photon.sh used ("<T> <OB|IB> <run>")
//         <photon_check_dir>/root/photon_<T>_<POL>_<run>.root  RNTuple photon_pairs (one row per pair accepted by the
//                                                              analysis pairing, photon 1 = more energetic)
// Writes: <out_dir>/<pol>_pair_study_m<wlo>-<whi>.pdf, eight pages, one panel per target (runs of a target summed):
//   pages 1 to 3 use only the pairs with wlo < IM(gg) < whi (uncorrected), pages 4 to 8 use all pairs:
//   page 1: fraction of pairs with both photons in the same PCAL sector (sec1 == sec2) vs the pair energy E1 + E2
//   page 2: the same fraction vs the opening angle of the pair (open_deg)
//   page 3: fraction of PCAL-only photons vs photon energy (both photons of every pair)
//   page 4: IM(gg)/m_pi0 vs E1 for symmetric pairs (E1 - E2 < 0.01 GeV, the step-1 method), split into
//           both photons PCAL only and both photons PCAL+ECAL, each fitted with a + b/E + c/E^2
//   page 5: as page 4, both photons PCAL only, split into same sector (sec1 == sec2) and different sectors
//   page 6: as page 4, both photons PCAL+ECAL, split into same sector and different sectors
//   page 7: IM(gg)/m_pi0 vs photon polar angle theta for symmetric pairs, both photons PCAL only, both photons in the
//           same 5-deg theta bin (5 to 35 deg); one series per E1 range (0.3-0.5, 0.5-0.7, 0.7-1.1 GeV), drawn shifted
//           by -0.8, 0, +0.8 deg around the bin centre so they do not overlap; points only
//   page 8: as page 7, both photons PCAL+ECAL
//   and prints, per target, the same-sector fraction, the pair counts per calorimeter category and the page-4 to 8 fits.
// The number written in the corner of pages 1 to 3 is the fraction over the whole sample, not binned: on pages 1 and 2
// same-sector pairs / all pairs in the IM window, on page 3 PCAL-only photons / all photons of those pairs in the
// plotted energy range. The pair-count printout uses the same IM window.
//
// Photon category: PCAL only if it has no ECIN and no ECOUT cluster (ein == 0 && eout == 0), else PCAL+ECAL.
// Pages 4 to 8 slice fit as in ecorr_step1.C: Gaussian plus a non-negative linear background in [mlo, mhi], binned Poisson
// likelihood, 0.09 <= mu <= 0.18 GeV, 0.003 <= sigma <= 0.05 GeV; a fit that did not converge, ends on a limit or has
// no error is drawn as a cross and left out of the a + b/E + c/E^2 fit. m_pi0 = 0.1349768 GeV (rgd-pi0 kPi0MassGeV).
// Fractions use binomial errors (TGraphAsymmErrors::Divide, Clopper-Pearson).

#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "ROOT/RDataFrame.hxx"
#include "TCanvas.h"
#include "TColor.h"
#include "TF1.h"
#include "TFitResult.h"
#include "TGraphAsymmErrors.h"
#include "TGraphErrors.h"
#include "TH1D.h"
#include "TH2D.h"
#include "TLatex.h"
#include "TLegend.h"
#include "TLine.h"
#include "TStyle.h"
#include "TSystem.h"

namespace {
const double kMPi0 = 0.1349768;  // GeV, rgd-pi0 kPi0MassGeV
const double kMuLo = 0.09, kMuHi = 0.18, kSgLo = 0.003, kSgHi = 0.05;
const double kDE = 0.05;      // GeV, bin width
const double kMaxDE = 0.01;   // GeV, symmetric pairs: E1 - E2 < kMaxDE
const int kNsum = 46;  const double kSumLo = 0.4, kSumHi = 5.0;   // page 1: pair energy E1 + E2, 0.1 GeV bins
const int kNoa = 70;   const double kOaLo = 0.0, kOaHi = 70.0;    // page 2: opening angle, 1 deg bins
const int kNth = 6;    const double kThLo = 5.0, kThHi = 35.0;    // pages 7, 8: photon theta, 5 deg bins
const int kNer = 3;    const double kErEdges[kNer + 1] = {0.3, 0.5, 0.7, 1.1};  // pages 7, 8: E1 ranges [GeV]

// centre of the 5-deg theta bin if both photons are in the same bin, else -1
double theta_bin_centre(double t1, double t2) {
    if (t1 < kThLo || t1 >= kThHi || t2 < kThLo || t2 >= kThHi) return -1;
    const double w = (kThHi - kThLo) / kNth;
    const int b1 = int((t1 - kThLo) / w), b2 = int((t2 - kThLo) / w);
    return b1 == b2 ? kThLo + (b1 + 0.5) * w : -1;
}

int target_color(const std::string& t) {
    if (t == "LD2") return kBlack;
    if (t == "CxC") return TColor::GetColor("#1f77b4");
    if (t == "Cu") return TColor::GetColor("#d62728");
    if (t == "Sn") return TColor::GetColor("#2ca02c");
    if (t == "CuSn") return TColor::GetColor("#9467bd");
    return kGray + 2;
}
std::string target_name(const std::string& t) {
    if (t == "LD2") return "D (LD2)";
    if (t == "CxC") return "C (CxC)";
    return t;
}

struct Hists {  // per target, summed over its runs
    TH1D* es_all = nullptr;    // pairs vs E1 + E2
    TH1D* es_same = nullptr;   // same-sector pairs vs E1 + E2
    TH1D* oa_all = nullptr;    // pairs vs opening angle
    TH1D* oa_same = nullptr;   // same-sector pairs vs opening angle
    TH1D* eg_all = nullptr;    // photons vs E
    TH1D* eg_pcal = nullptr;   // PCAL-only photons vs E
    TH2D* sym_pp = nullptr;    // symmetric pairs, both PCAL only: IM vs E1
    TH2D* sym_ee = nullptr;    // symmetric pairs, both PCAL+ECAL: IM vs E1
    TH2D* sym_pp_s = nullptr;  // as sym_pp, same sector
    TH2D* sym_pp_d = nullptr;  // as sym_pp, different sectors
    TH2D* sym_ee_s = nullptr;  // as sym_ee, same sector
    TH2D* sym_ee_d = nullptr;  // as sym_ee, different sectors
    TH2D* sym_th[2][kNer] = {};  // [PCAL only, PCAL+ECAL][E1 range]: symmetric pairs, IM vs theta (both in one bin)
    double n_pairs = 0, n_same = 0, n_pp = 0, n_mix = 0, n_ee = 0;
};

void add_to(TH1*& dst, TH1* src, const char* name) {
    if (!dst) { dst = static_cast<TH1*>(src->Clone(name)); dst->SetDirectory(nullptr); }
    else dst->Add(src);
}

// mu/m_pi0 per E1 slice of h2 -> good / not-used graphs
void fit_slices(TH2D* h2, double mlo, double mhi, TGraphErrors* go, TGraphErrors* gb, const std::string& tag,
                const char* xlab = "E1 bin [GeV]") {
    const std::string bgform = Form("[3] + ([4]-[3])*(x-%g)/%g", mlo, mhi - mlo);
    printf("%16s %7s %16s %16s %10s %7s\n", xlab, "pairs", "mu [MeV]", "sigma [MeV]", "mu/m_pi0", "status");
    for (int ix = 1; ix <= h2->GetNbinsX(); ++ix) {
        const double lo = h2->GetXaxis()->GetBinLowEdge(ix), hi = h2->GetXaxis()->GetBinUpEdge(ix);
        TH1D* h = h2->ProjectionY(Form("p_%s_%d", tag.c_str(), ix), ix, ix);
        const int blo = h->FindBin(mlo + 1e-9), bhi = h->FindBin(mhi - 1e-9), k = std::max((bhi - blo) / 10, 1);
        const double n_in = h->Integral(blo, bhi);
        const std::string lab = Form("[%.2f, %.2f)", lo, hi);
        if (n_in < 5) { printf("%16s %7.0f   no fit (fewer than 5 pairs in the fit range)\n", lab.c_str(), n_in); delete h; continue; }
        TF1 f(Form("f_%s_%d", tag.c_str(), ix), ("gaus(0) + " + bgform).c_str(), mlo, mhi);
        const double ylo = h->Integral(blo, blo + k - 1) / k, yhi = h->Integral(bhi - k + 1, bhi) / k;
        const double bg0 = ylo + (yhi - ylo) * (kMPi0 - mlo) / (mhi - mlo);
        f.SetParameters(std::max(h->GetBinContent(h->FindBin(kMPi0)) - bg0, 1.0), kMPi0, 0.015, std::max(ylo, 0.1),
                        std::max(yhi, 0.1));
        f.SetParLimits(1, kMuLo, kMuHi);
        f.SetParLimits(2, kSgLo, kSgHi);
        f.SetParLimits(3, 0, 1e6);
        f.SetParLimits(4, 0, 1e6);
        TFitResultPtr r = h->Fit(&f, "LRSQ0B");
        if (r.Get() != nullptr && int(r) != 0) r = h->Fit(&f, "LRSQ0B");
        if (r.Get() == nullptr) { printf("%16s %7.0f   fit failed\n", lab.c_str(), n_in); delete h; continue; }
        const double mu = f.GetParameter(1), dmu = f.GetParError(1), sg = f.GetParameter(2), dsg = f.GetParError(2);
        const bool at_limit = std::abs(mu - kMuLo) < 1e-4 || std::abs(mu - kMuHi) < 1e-4 || std::abs(sg - kSgLo) < 1e-4 ||
                              std::abs(sg - kSgHi) < 1e-4;
        const bool ok = int(r) == 0 && !at_limit && dmu > 0 && std::isfinite(dmu);
        printf("%16s %7.0f %7.2f +- %-6.2f %7.2f +- %-6.2f %10.4f %7d%s\n", lab.c_str(), n_in, 1e3 * mu, 1e3 * dmu,
               1e3 * sg, 1e3 * dsg, mu / kMPi0, int(r), ok ? "" : "   not used in the fit");
        const double E = 0.5 * (lo + hi);
        if (ok) { const int i = go->GetN(); go->SetPoint(i, E, mu / kMPi0); go->SetPointError(i, 0, dmu / kMPi0); }
        else gb->SetPoint(gb->GetN(), E, mu / kMPi0);
        delete h;
    }
}

TF1* fit_corr(TGraphErrors* g, double emin, double emax, int col, int style, const std::string& name, const char* lab) {
    if (g->GetN() < 4) { printf("%s: fewer than 4 good slices, no a + b/E + c/E^2 fit\n", lab); return nullptr; }
    auto* fc = new TF1(name.c_str(), "[0]+[1]/x+[2]/(x*x)", emin, emax);
    fc->SetParameters(1.0, 0.0, 0.0);
    fc->SetLineColor(col);
    fc->SetLineStyle(style);
    fc->SetLineWidth(1);
    TFitResultPtr rc = g->Fit(fc, "SQ0");
    printf("%s: a = %.5f +- %.5f, b = %.5f +- %.5f, c = %.6f +- %.6f, chi2/ndf = %.1f/%d%s\n", lab, fc->GetParameter(0),
           fc->GetParError(0), fc->GetParameter(1), fc->GetParError(1), fc->GetParameter(2), fc->GetParError(2),
           fc->GetChisquare(), fc->GetNDF(), int(rc) == 0 ? "" : "   (fit did not converge)");
    return fc;
}
}  // namespace

void pair_study(const char* base, const char* out, const char* pol = "OB", double emin = 0.2, double emax = 2.5,
                double emax_sym = 1.1, double mlo = 0.05, double mhi = 0.30, double wlo = 0.11, double whi = 0.15) {
    gStyle->SetOptStat(0);
    gStyle->SetOptTitle(0);
    gSystem->mkdir(out, kTRUE);
    const std::string P = pol;
    std::string pl = P;
    for (auto& c : pl) c = std::tolower(c);
    const int nE = std::lround((emax - emin) / kDE);
    const int nS = std::lround((emax_sym - emin) / kDE);

    // runs.txt -> runs of this polarity, targets in the order LD2, CxC, Cu, Sn, CuSn
    std::vector<std::pair<std::string, int>> runs;
    {
        std::ifstream in(std::string(base) + "/runs.txt");
        std::string line;
        while (std::getline(in, line)) {
            std::istringstream ss(line);
            std::string t, p;
            int run;
            if (!(ss >> t >> p >> run) || t[0] == '#' || p != P) continue;
            runs.push_back({t, run});
        }
        const std::vector<std::string> order = {"LD2", "CxC", "Cu", "Sn", "CuSn"};
        std::stable_sort(runs.begin(), runs.end(), [&](auto& a, auto& b) {
            return std::find(order.begin(), order.end(), a.first) < std::find(order.begin(), order.end(), b.first);
        });
    }

    std::vector<std::string> targets;
    std::map<std::string, Hists> H;
    std::map<std::string, std::string> runs_used;
    for (auto& [t, run] : runs) {
        const std::string fname = Form("%s/root/photon_%s_%s_%d.root", base, t.c_str(), pol, run);
        if (gSystem->AccessPathName(fname.c_str())) { printf("no output for %s %s run %d, skipped\n", t.c_str(), pol, run); continue; }
        ROOT::RDataFrame df0("photon_pairs", fname);
        auto df = df0.Define("same", [](int s1, int s2) { return s1 == s2; }, {"sec1", "sec2"})
                      .Define("pcal1", [](double i, double o) { return i == 0.0 && o == 0.0; }, {"ein1", "eout1"})
                      .Define("pcal2", [](double i, double o) { return i == 0.0 && o == 0.0; }, {"ein2", "eout2"})
                      .Define("sym", [](double e1, double e2) { return e1 - e2 < kMaxDE; }, {"E1", "E2"})
                      .Define("esum", [](double e1, double e2) { return e1 + e2; }, {"E1", "E2"})
                      .Define("thc", theta_bin_centre, {"theta1", "theta2"});
        const std::string k = Form("%s_%d", t.c_str(), run);
        auto dw = df.Filter([=](double m) { return m > wlo && m < whi; }, {"mgg"});  // pages 1 to 3: IM window
        auto h_es = dw.Histo1D<double>({("es_" + k).c_str(), "", kNsum, kSumLo, kSumHi}, "esum");
        auto h_ess = dw.Filter("same").Histo1D<double>({("ess_" + k).c_str(), "", kNsum, kSumLo, kSumHi}, "esum");
        auto h_oa = dw.Histo1D<double>({("oa_" + k).c_str(), "", kNoa, kOaLo, kOaHi}, "open_deg");
        auto h_oas = dw.Filter("same").Histo1D<double>({("oas_" + k).c_str(), "", kNoa, kOaLo, kOaHi}, "open_deg");
        auto h_g1 = dw.Histo1D<double>({("g1_" + k).c_str(), "", nE, emin, emax}, "E1");
        auto h_g2 = dw.Histo1D<double>({("g2_" + k).c_str(), "", nE, emin, emax}, "E2");
        auto h_p1 = dw.Filter("pcal1").Histo1D<double>({("p1_" + k).c_str(), "", nE, emin, emax}, "E1");
        auto h_p2 = dw.Filter("pcal2").Histo1D<double>({("p2_" + k).c_str(), "", nE, emin, emax}, "E2");
        auto h_pp = df.Filter("sym && pcal1 && pcal2")
                        .Histo2D<double, double>({("pp_" + k).c_str(), "", nS, emin, emax_sym, 300, 0.0, 0.3}, "E1", "mgg");
        auto h_ee = df.Filter("sym && !pcal1 && !pcal2")
                        .Histo2D<double, double>({("ee_" + k).c_str(), "", nS, emin, emax_sym, 300, 0.0, 0.3}, "E1", "mgg");
        auto h_pps = df.Filter("sym && pcal1 && pcal2 && same")
                         .Histo2D<double, double>({("pps_" + k).c_str(), "", nS, emin, emax_sym, 300, 0.0, 0.3}, "E1", "mgg");
        auto h_ppd = df.Filter("sym && pcal1 && pcal2 && !same")
                         .Histo2D<double, double>({("ppd_" + k).c_str(), "", nS, emin, emax_sym, 300, 0.0, 0.3}, "E1", "mgg");
        auto h_ees = df.Filter("sym && !pcal1 && !pcal2 && same")
                         .Histo2D<double, double>({("ees_" + k).c_str(), "", nS, emin, emax_sym, 300, 0.0, 0.3}, "E1", "mgg");
        auto h_eed = df.Filter("sym && !pcal1 && !pcal2 && !same")
                         .Histo2D<double, double>({("eed_" + k).c_str(), "", nS, emin, emax_sym, 300, 0.0, 0.3}, "E1", "mgg");
        std::vector<ROOT::RDF::RResultPtr<TH2D>> h_th[2];
        for (int c = 0; c < 2; ++c)
            for (int r = 0; r < kNer; ++r)
                h_th[c].push_back(df.Filter(Form("sym && %s && thc > 0 && E1 >= %g && E1 < %g",
                                                 c == 0 ? "pcal1 && pcal2" : "!pcal1 && !pcal2", kErEdges[r], kErEdges[r + 1]))
                                      .Histo2D<double, double>({Form("th%d%d_%s", c, r, k.c_str()), "", kNth, kThLo, kThHi,
                                                                300, 0.0, 0.3}, "thc", "mgg"));
        auto n_all = dw.Count();
        auto n_same = dw.Filter("same").Count();
        auto n_pp = dw.Filter("pcal1 && pcal2").Count();
        auto n_ee = dw.Filter("!pcal1 && !pcal2").Count();

        if (!H.count(t)) { targets.push_back(t); runs_used[t] = std::to_string(run); }
        else runs_used[t] += "+" + std::to_string(run);
        Hists& h = H[t];
        add_to((TH1*&)h.es_all, h_es.GetPtr(), ("ESall_" + t).c_str());
        add_to((TH1*&)h.es_same, h_ess.GetPtr(), ("ESsame_" + t).c_str());
        add_to((TH1*&)h.oa_all, h_oa.GetPtr(), ("OAall_" + t).c_str());
        add_to((TH1*&)h.oa_same, h_oas.GetPtr(), ("OAsame_" + t).c_str());
        add_to((TH1*&)h.eg_all, h_g1.GetPtr(), ("Egall_" + t).c_str());
        h.eg_all->Add(h_g2.GetPtr());
        add_to((TH1*&)h.eg_pcal, h_p1.GetPtr(), ("Egpcal_" + t).c_str());
        h.eg_pcal->Add(h_p2.GetPtr());
        add_to((TH1*&)h.sym_pp, h_pp.GetPtr(), ("SymPP_" + t).c_str());
        add_to((TH1*&)h.sym_ee, h_ee.GetPtr(), ("SymEE_" + t).c_str());
        add_to((TH1*&)h.sym_pp_s, h_pps.GetPtr(), ("SymPPs_" + t).c_str());
        add_to((TH1*&)h.sym_pp_d, h_ppd.GetPtr(), ("SymPPd_" + t).c_str());
        add_to((TH1*&)h.sym_ee_s, h_ees.GetPtr(), ("SymEEs_" + t).c_str());
        add_to((TH1*&)h.sym_ee_d, h_eed.GetPtr(), ("SymEEd_" + t).c_str());
        for (int c = 0; c < 2; ++c)
            for (int r = 0; r < kNer; ++r) add_to((TH1*&)h.sym_th[c][r], h_th[c][r].GetPtr(), Form("SymTh%d%d_%s", c, r, t.c_str()));
        h.n_pairs += *n_all;
        h.n_same += *n_same;
        h.n_pp += *n_pp;
        h.n_ee += *n_ee;
    }
    if (targets.empty()) { printf("no output found for %s: nothing written\n", pol); return; }

    // ---- printout ----
    printf("\n=== %s: pairs per target (runs summed), %g < IM(gg) < %g GeV (uncorrected) ===\n", pol, wlo, whi);
    printf("%-10s %-14s %10s %20s %20s %20s %20s\n", "target", "runs", "pairs", "same sector", "both PCAL only", "mixed",
           "both PCAL+ECAL");
    for (const auto& t : targets) {
        Hists& h = H[t];
        h.n_mix = h.n_pairs - h.n_pp - h.n_ee;
        auto pc = [&](double n) { return Form("%10.0f (%5.1f%%)", n, 100.0 * n / h.n_pairs); };
        printf("%-10s %-14s %10.0f %20s", target_name(t).c_str(), runs_used[t].c_str(), h.n_pairs, pc(h.n_same));
        printf(" %20s", pc(h.n_pp));
        printf(" %20s", pc(h.n_mix));
        printf(" %20s\n", pc(h.n_ee));
    }

    // ---- pages 4 to 6 fits: two series per page (A: filled circles, solid line; B: open squares, dashed line) ----
    struct Series { TGraphErrors* ok; TGraphErrors* bad; TF1* f; std::string lab; };
    std::map<std::string, Series> S[3][2];  // [page 4,5,6][A,B][target]
    const char* page_lab[3][2] = {{"both PCAL only", "both PCAL+ECAL"},
                                  {"PCAL only, same sector", "PCAL only, different sectors"},
                                  {"PCAL+ECAL, same sector", "PCAL+ECAL, different sectors"}};
    for (const auto& t : targets) {
        const int col = target_color(t);
        TH2D* src[3][2] = {{H[t].sym_pp, H[t].sym_ee}, {H[t].sym_pp_s, H[t].sym_pp_d}, {H[t].sym_ee_s, H[t].sym_ee_d}};
        for (int pg = 0; pg < 3; ++pg)
            for (int ab = 0; ab < 2; ++ab) {
                printf("\n=== page %d, %s %s runs %s, symmetric pairs (E1 - E2 < %.2f GeV), %s, IM fit in [%g, %g] GeV ===\n",
                       pg + 4, target_name(t).c_str(), pol, runs_used[t].c_str(), kMaxDE, page_lab[pg][ab], mlo, mhi);
                Series se{new TGraphErrors(), new TGraphErrors(), nullptr, page_lab[pg][ab]};
                const std::string tag = Form("p%d%c_%s", pg + 4, ab ? 'B' : 'A', t.c_str());
                fit_slices(src[pg][ab], mlo, mhi, se.ok, se.bad, tag);
                se.f = fit_corr(se.ok, emin, emax_sym, col, ab ? 2 : 1, "f_" + tag, page_lab[pg][ab]);
                for (auto* g : {se.ok, se.bad}) { g->SetMarkerColor(col); g->SetLineColor(col); g->SetMarkerSize(0.8); }
                se.ok->SetMarkerStyle(ab ? 25 : 20);
                se.bad->SetMarkerStyle(5);
                S[pg][ab][t] = se;
            }
    }

    // ---- pages 7, 8: IM/m_pi0 vs theta, one series per E1 range, points only ----
    std::map<std::string, Series> T[2][kNer];  // [PCAL only, PCAL+ECAL][E1 range][target]
    const int er_marker[kNer] = {20, 25, 22};
    for (const auto& t : targets) {
        const int col = target_color(t);
        for (int c = 0; c < 2; ++c)
            for (int r = 0; r < kNer; ++r) {
                const std::string lab = Form("%.1f < E_{1} < %.1f GeV", kErEdges[r], kErEdges[r + 1]);
                printf("\n=== page %d, %s %s runs %s, symmetric pairs (E1 - E2 < %.2f GeV), %s, %.1f <= E1 < %.1f GeV, "
                       "both photons in the same 5-deg theta bin ===\n",
                       c + 7, target_name(t).c_str(), pol, runs_used[t].c_str(), kMaxDE, c == 0 ? "PCAL only" : "PCAL+ECAL",
                       kErEdges[r], kErEdges[r + 1]);
                Series se{new TGraphErrors(), new TGraphErrors(), nullptr, lab};
                fit_slices(H[t].sym_th[c][r], mlo, mhi, se.ok, se.bad, Form("p%d%d_%s", c + 7, r, t.c_str()), "theta bin [deg]");
                for (auto* g : {se.ok, se.bad}) { g->SetMarkerColor(col); g->SetLineColor(col); g->SetMarkerSize(1.0); }
                se.ok->SetMarkerStyle(er_marker[r]);
                se.bad->SetMarkerStyle(5);
                for (auto* g : {se.ok, se.bad})  // shift the series sideways by 0.8 deg so they do not overlap
                    for (int j = 0; j < g->GetN(); ++j) g->SetPointX(j, g->GetX()[j] + 0.8 * (r - 1));
                T[c][r][t] = se;
            }
    }
    printf("\npages 4 to 8: a cross is a slice fit that did not converge, ended on a limit or has no error\n");

    // ---- pages ----
    const int nt = targets.size();
    const int pcol = (nt == 4) ? 2 : std::max(nt, 1), prow = (nt == 4) ? 2 : 1;
    const std::string pdf = std::string(out) + "/" + pl + Form("_pair_study_m%.2f-%.2f.pdf", wlo, whi);
    for (int page = 1; page <= 8; ++page) {
        TCanvas c(Form("c%d", page), "", 500 * pcol, 380 * prow);
        c.Divide(pcol, prow, 0.002, 0.002);
        for (int i = 0; i < nt; ++i) {
            const std::string& t = targets[i];
            const int col = target_color(t);
            Hists& h = H[t];
            c.cd(i + 1);
            gPad->SetLeftMargin(0.14); gPad->SetBottomMargin(0.13);
            TLatex ttl; ttl.SetNDC(); ttl.SetTextSize(0.045); ttl.SetTextAlign(21);
            const std::string head = target_name(t) + " " + P + ", runs " + runs_used[t];
            if (page <= 3) {
                auto* g = new TGraphAsymmErrors();
                if (page == 1) g->Divide(h.es_same, h.es_all, "cp");
                else if (page == 2) g->Divide(h.oa_same, h.oa_all, "cp");
                else g->Divide(h.eg_pcal, h.eg_all, "cp");
                g->SetMarkerStyle(20); g->SetMarkerSize(0.7); g->SetMarkerColor(col); g->SetLineColor(col);
                const char* axes = page == 1 ? ";E_{1} + E_{2} [GeV] (bin centre);fraction of pairs with sec_{1} = sec_{2}"
                                 : page == 2 ? ";opening angle #theta_{#gamma#gamma} [deg] (bin centre);fraction of pairs with sec_{1} = sec_{2}"
                                             : ";E_{#gamma} [GeV] (bin centre);fraction of PCAL-only photons";
                const double xlo = page == 1 ? kSumLo - 0.1 : page == 2 ? kOaLo : emin - 0.05;
                const double xhi = page == 1 ? kSumHi + 0.1 : page == 2 ? kOaHi : emax + 0.05;
                auto* fr = new TH1D(Form("fr%d_%d", page, i), axes, 10, xlo, xhi);
                fr->SetDirectory(nullptr); fr->SetMinimum(0); fr->SetMaximum(1.05); fr->Draw("AXIS");
                g->Draw("P same");
                const double tot = page <= 2 ? h.n_same / h.n_pairs : h.eg_pcal->Integral() / h.eg_all->Integral();
                TLatex tx; tx.SetNDC(); tx.SetTextSize(0.042); tx.SetTextColor(col);
                tx.DrawLatex(page == 1 ? 0.17 : 0.55, 0.84,
                             Form(page <= 2 ? "all in window: %.1f%% same sector" : "all in window: %.1f%% PCAL only", 100.0 * tot));
                ttl.DrawLatex(0.55, 0.94, (head + Form(page <= 2 ? ", %.2f < IM < %.2f GeV" : ", photons of pairs with %.2f < IM < %.2f GeV", wlo, whi)).c_str());
            } else if (page >= 7) {
                const int c7 = page - 7;
                auto* fr = new TH1D(Form("fr%d_%d", page, i), ";photon #theta [deg] (bin centre, both photons in the bin);IM(#gamma#gamma) / m_{#pi^{0}}",
                                    10, kThLo, kThHi);
                fr->SetDirectory(nullptr); fr->SetMinimum(0.80); fr->SetMaximum(1.15); fr->Draw("AXIS");
                auto* one = new TLine(kThLo, 1.0, kThHi, 1.0); one->SetLineStyle(3); one->Draw();
                auto* leg = new TLegend(0.16, 0.70, 0.55, 0.89);
                leg->SetBorderSize(0); leg->SetFillStyle(0); leg->SetTextSize(0.045);
                for (int r = 0; r < kNer; ++r) {
                    Series& se = T[c7][r][t];
                    if (se.ok->GetN()) se.ok->Draw("P same");
                    if (se.bad->GetN()) se.bad->Draw("P same");
                    leg->AddEntry(se.ok, se.lab.c_str(), "p");
                }
                leg->Draw();
                ttl.DrawLatex(0.55, 0.94, (head + (c7 == 0 ? ", both PCAL only" : ", both PCAL+ECAL")).c_str());
            } else {
                const int pg = page - 4;
                auto* fr = new TH1D(Form("fr%d_%d", page, i), ";E_{1} [GeV] (bin centre);IM(#gamma#gamma) / m_{#pi^{0}}", 10,
                                    emin - 0.05, emax_sym + 0.05);
                fr->SetDirectory(nullptr); fr->SetMinimum(0.85); fr->SetMaximum(1.10); fr->Draw("AXIS");
                auto* one = new TLine(emin - 0.05, 1.0, emax_sym + 0.05, 1.0); one->SetLineStyle(3); one->Draw();
                auto* leg = new TLegend(0.16, 0.18, 0.80, 0.34);
                leg->SetBorderSize(0); leg->SetFillStyle(0); leg->SetTextSize(0.036);
                for (int ab = 0; ab < 2; ++ab) {
                    Series& se = S[pg][ab][t];
                    if (se.ok->GetN()) se.ok->Draw("P same");
                    if (se.bad->GetN()) se.bad->Draw("P same");
                    if (se.f) se.f->Draw("same");
                    leg->AddEntry(se.ok, se.f ? Form("%s: a = %.4f, b = %.4f, c = %.5f", se.lab.c_str(), se.f->GetParameter(0),
                                                     se.f->GetParameter(1), se.f->GetParameter(2))
                                              : se.lab.c_str(), "lp");
                }
                leg->Draw();
                TLatex nt2; nt2.SetNDC(); nt2.SetTextSize(0.033);
                nt2.DrawLatex(0.17, 0.14, "crosses: slice fit not used; lines: a + b/E + c/E^{2}");
                ttl.DrawLatex(0.55, 0.94, (head + Form(", E_{1} - E_{2} < %.2f GeV", kMaxDE)).c_str());
            }
        }
        const char* mode = page == 1 ? "(" : page == 8 ? ")" : "";
        c.Print((pdf + mode).c_str(), Form("Title:page %d", page));
    }
    printf("\nwrote %s\n", pdf.c_str());
}
