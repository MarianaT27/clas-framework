// ecorr_step2.C : photon energy correction, second step (CLAS note 2006-015, Sec. 2.2), from the photon_pairs
// RNTuple of photon_check/run_photon.sh (photon_check v9).
//
// Usage (from the clas-framework folder):
//   root -l -b -q 'photon_check/ecorr_step2.C+("<photon_check_dir>", "<out_dir>", "OB", 0.5, 0.9, 0.2, 2.5, 0.05, 0.30)'
//   arguments: base folder, output folder, polarity (OB|IB), reference range [GeV], energy range of the
//              binned photon [GeV], IM(gg) fit range [GeV]
//
// Reads:  <photon_check_dir>/runs.txt                          the run list run_photon.sh used ("<T> <OB|IB> <run>")
//         <photon_check_dir>/root/photon_<T>_<POL>_<run>.root  RNTuple photon_pairs: one row per pair accepted by the
//                                                              analysis pairing, E1 = more energetic photon
// Writes: <out_dir>/<pol>_ecorr_step2_slices.pdf   IM'(gg) in every bin with its fit, two pages per target
//                                                  (part a, part b)
//         <out_dir>/<pol>_ecorr_step2_corr.pdf     corr(E) = (IM'/m_pi0)^2 vs E with the fit of corr(E), one
//                                                  panel per target
//         and prints, per target, the fit of every bin and the corr(E) parameters.
//
// Method (note Sec. 2.2, every target separately; reference range [rlo, rhi), note: 0.5 to 0.9 GeV):
//   - part a: E2 in [rlo, rhi) corrected with the step-1 curve of its target, binned in E1 in [rlo, emax)
//     (E1 >= E2 by construction of the ntuple);
//   - part b: E1 in [rlo, rhi) corrected with the step-1 curve, E2 < rlo binned in E2 in [emin, rlo)
//     (E1 >= rlo > E2, so E1 > E2 holds);
//   - the corrected photon: E' = E / corr(E), so IM' = IM / sqrt(corr(E_ref)) (IM goes as sqrt(E1 E2)), with
//     corr from kStep1 below, hardcoded from the ecorr_step1.C plots;
//   - 50 MeV bins; the histograms of all the runs of a target in runs.txt are summed before fitting;
//   - each slice is fitted in [mlo, mhi] with a Gaussian plus a non-negative linear background (given by its
//     values at mlo and mhi, both >= 0), binned Poisson likelihood ("L"), 0.09 <= mu <= 0.18 GeV and
//     0.003 <= sigma <= 0.05 GeV, as in ecorr_step1.C;
//   - corr(E) = (mu / m_pi0)^2 of the binned photon, error 2 mu sigma_mu / m_pi0^2, m_pi0 = 0.1349768 GeV
//     (rgd-pi0 kPi0MassGeV), at the bin centre;
//   - the points of parts a and b together are fitted with corr(E) = a + b/E + c/E^2 (note eq. 6) in
//     [emin, emax]. A slice fit that did not converge, ends on a limit of mu or sigma, or has no error is drawn
//     open and left out of the corr(E) fit (a fit whose status is not 0 is refitted once from its result first).

#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "ROOT/RDataFrame.hxx"
#include "TBox.h"
#include "TCanvas.h"
#include "TColor.h"
#include "TF1.h"
#include "TFile.h"
#include "TFitResult.h"
#include "TGraphErrors.h"
#include "TH1D.h"
#include "TH2D.h"
#include "TLatex.h"
#include "TLegend.h"
#include "TLine.h"
#include "TStyle.h"
#include "TSystem.h"

namespace {
const double kMPi0 = 0.1349768;  // GeV, rgd-pi0 src/core/Constants.hpp kPi0MassGeV
const double kMuLo = 0.09, kMuHi = 0.18, kSgLo = 0.003, kSgHi = 0.05;
const double kDE = 0.05;  // GeV, bin width

// ======================================================================================================
// STEP-1 corr(E) = a + b/E + c/E^2 per target (OB), from the ecorr_step1.C corr plots
// (runs 18424+18421, 18450+18455, 18577+18579). A target left at NAN is skipped.
// ======================================================================================================
struct Corr { double a, b, c; };
const std::map<std::string, Corr> kStep1 = {
    {"LD2 OB", {0.9934, -0.0306, 0.00821}},
    {"CxC OB", {0.9993, -0.0442, 0.01129}},
    {"Cu OB",  {0.9975, -0.0396, 0.01043}},
    {"Sn OB",  {0.9848, -0.0305, 0.00860}},
    {"LD2 IB", {0.9925, -0.0286, 0.00711}},
    {"CxC IB", {1.0126, -0.0455, 0.01017}},
    {"Cu IB",  {1.0796, -0.1010, 0.02024}},
    {"Sn IB",  {0.9205, 0.0231, -0.00119}},
};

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
struct Slice {
    double lo, hi, n_in;
    TH1D* h = nullptr;
    TF1* f = nullptr;
    bool fitted = false, ok = false;
    int status = -1;  // Minuit status of the (last) fit, 0 = converged
    double mu = 0, dmu = 0, sg = 0, dsg = 0;
};

// fit every x slice of h2 (x = binned photon energy, y = IM') in [mlo, mhi]
std::vector<Slice> fit_slices(TH2D* h2, const std::string& tag, double mlo, double mhi, const std::string& bgform) {
    std::vector<Slice> sl;
    for (int ix = 1; ix <= h2->GetNbinsX(); ++ix) {
        Slice s;
        s.lo = h2->GetXaxis()->GetBinLowEdge(ix);
        s.hi = h2->GetXaxis()->GetBinUpEdge(ix);
        s.h = h2->ProjectionY(Form("h_%s_%d", tag.c_str(), ix), ix, ix);
        s.h->SetDirectory(nullptr);
        const int blo = s.h->FindBin(mlo + 1e-9), bhi = s.h->FindBin(mhi - 1e-9), k = std::max((bhi - blo) / 10, 1);
        s.n_in = s.h->Integral(blo, bhi);
        s.f = new TF1(Form("f_%s_%d", tag.c_str(), ix), ("gaus(0) + " + bgform).c_str(), mlo, mhi);
        // start values: background through the averages at the two ends of the range, peak at m_pi0
        const double ylo = s.h->Integral(blo, blo + k - 1) / k, yhi = s.h->Integral(bhi - k + 1, bhi) / k;
        const double bg0 = ylo + (yhi - ylo) * (kMPi0 - mlo) / (mhi - mlo);
        const double A0 = std::max(s.h->GetBinContent(s.h->FindBin(kMPi0)) - bg0, 1.0);
        s.f->SetParameters(A0, kMPi0, 0.015, std::max(ylo, 0.1), std::max(yhi, 0.1));
        s.f->SetParLimits(1, kMuLo, kMuHi);
        s.f->SetParLimits(2, kSgLo, kSgHi);
        s.f->SetParLimits(3, 0, 1e6);
        s.f->SetParLimits(4, 0, 1e6);
        s.f->SetLineColor(kRed);
        s.f->SetLineWidth(1);
        if (s.n_in >= 5) {
            TFitResultPtr r = s.h->Fit(s.f, "LRSQ0B");
            if (r.Get() != nullptr && int(r) != 0) r = s.h->Fit(s.f, "LRSQ0B");  // one refit from the result
            s.fitted = (r.Get() != nullptr);
            if (s.fitted) {
                s.status = int(r);
                s.mu = s.f->GetParameter(1);
                s.dmu = s.f->GetParError(1);
                s.sg = s.f->GetParameter(2);
                s.dsg = s.f->GetParError(2);
                const bool at_limit = std::abs(s.mu - kMuLo) < 1e-4 || std::abs(s.mu - kMuHi) < 1e-4 ||
                                      std::abs(s.sg - kSgLo) < 1e-4 || std::abs(s.sg - kSgHi) < 1e-4;
                s.ok = (int(r) == 0) && !at_limit && s.dmu > 0 && std::isfinite(s.dmu);
            }
        }
        sl.push_back(s);
    }
    return sl;
}

// printout of the slices, and their points added to the good / not-used graphs
void report(const std::vector<Slice>& sl, const char* var, TGraphErrors* go, TGraphErrors* gb) {
    printf("%16s %7s %16s %16s %10s %8s %7s\n", Form("%s bin [GeV]", var), "pairs", "mu [MeV]", "sigma [MeV]",
           Form("corr(%s)", var), "err", "status");
    for (auto& s : sl) {
        const std::string tag = Form("[%.2f, %.2f)", s.lo, s.hi);
        if (!s.fitted) { printf("%16s %7.0f   no fit (fewer than 5 pairs in the fit range)\n", tag.c_str(), s.n_in); continue; }
        const double cv = (s.mu / kMPi0) * (s.mu / kMPi0), ce = 2 * s.mu * s.dmu / (kMPi0 * kMPi0);
        printf("%16s %7.0f %7.2f +- %-6.2f %7.2f +- %-6.2f %10.4f %8.4f %7d%s\n", tag.c_str(), s.n_in, 1e3 * s.mu,
               1e3 * s.dmu, 1e3 * s.sg, 1e3 * s.dsg, cv, ce, s.status,
               s.ok ? "" : "   not converged / at a limit / no error: not used in corr(E)");
        const double E = 0.5 * (s.lo + s.hi);
        if (s.ok) {
            const int i = go->GetN();
            go->SetPoint(i, E, cv);
            go->SetPointError(i, 0, ce);
        } else {
            gb->SetPoint(gb->GetN(), E, cv);
        }
    }
}

// one slices page: all the slices of one part of one target
void slices_page(std::vector<Slice>& sl, const std::string& t, const std::string& title, const char* var, int col,
                 double mlo, double mhi, const std::string& bgform, const std::string& pdf, const char* mode) {
    const int n = sl.size();
    if (n == 0) return;
    const int ncol = std::min(n, 8), nrow = (n + ncol - 1) / ncol;
    TCanvas c("c_sl", "", 260 * ncol, 210 * nrow + 40);
    c.Divide(ncol, nrow, 0.002, 0.002);
    for (int k = 0; k < n; ++k) {
        auto& s = sl[k];
        c.cd(k + 1);
        gPad->SetLeftMargin(0.14); gPad->SetBottomMargin(0.14);
        s.h->SetTitle(Form("%s: %s #in [%.2f, %.2f) GeV, %.0f pairs;IM'(#gamma#gamma) [GeV];pairs", t.c_str(), var, s.lo, s.hi, s.n_in));
        s.h->SetLineColor(col); s.h->SetMarkerColor(col); s.h->SetMarkerStyle(20); s.h->SetMarkerSize(0.3);
        s.h->GetXaxis()->SetRangeUser(0.0, 0.3);
        s.h->Draw("E");
        const double ymax = s.h->GetMaximum() * 1.05;
        auto* box = new TBox(mlo, 0, mhi, ymax); box->SetFillColorAlpha(kGray, 0.25); box->Draw();
        auto* ln = new TLine(kMPi0, 0, kMPi0, ymax); ln->SetLineStyle(3); ln->SetLineColor(kGray + 2); ln->Draw();
        s.h->Draw("E same");
        TLatex tx; tx.SetNDC(); tx.SetTextSize(0.06); tx.SetTextAlign(33);
        if (s.fitted) {
            s.f->Draw("same");
            auto* bg = new TF1(Form("bg_%s", s.f->GetName()), bgform.c_str(), mlo, mhi);
            bg->SetParameter(3, s.f->GetParameter(3));
            bg->SetParameter(4, s.f->GetParameter(4));
            bg->SetLineColor(kRed); bg->SetLineStyle(2); bg->SetLineWidth(1); bg->Draw("same");
            tx.DrawLatex(0.95, 0.88, Form("#mu = %.1f MeV", 1e3 * s.mu));
            tx.DrawLatex(0.95, 0.80, Form("#sigma = %.1f MeV", 1e3 * s.sg));
            if (!s.ok) tx.DrawLatex(0.95, 0.72, "not used");
        } else {
            tx.DrawLatex(0.95, 0.88, "no fit");
        }
    }
    c.Print((pdf + mode).c_str(), ("Title:" + title).c_str());
}
}  // namespace

void ecorr_step2(const char* base, const char* out, const char* pol = "OB", double rlo = 0.5, double rhi = 0.9,
                 double emin = 0.2, double emax = 2.5, double mlo = 0.05, double mhi = 0.30) {
    gStyle->SetOptStat(0);
    gStyle->SetOptTitle(1);
    gStyle->SetTitleFontSize(0.07);
    gSystem->mkdir(out, kTRUE);
    const std::string P = pol;
    std::string pl = P;
    for (auto& c : pl) c = std::tolower(c);
    const int nA = std::lround((emax - rlo) / kDE);  // part a: E1 in [rlo, emax)
    const int nB = std::lround((rlo - emin) / kDE);  // part b: E2 in [emin, rlo)

    // runs.txt -> targets of this polarity, in the order LD2, CxC, Cu, Sn, CuSn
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
            auto ia = std::find(order.begin(), order.end(), a.first) - order.begin();
            auto ib = std::find(order.begin(), order.end(), b.first) - order.begin();
            return ia < ib;
        });
    }

    // IM'(gg) vs the binned photon energy, parts a and b, per target, summed over its runs
    std::vector<std::string> targets;
    std::map<std::string, TH2D*> hA, hB;
    std::map<std::string, std::string> runs_used;
    for (auto& [t, run] : runs) {
        auto it = kStep1.find(t + " " + P);
        if (it == kStep1.end() || !std::isfinite(it->second.a) || !std::isfinite(it->second.b) ||
            !std::isfinite(it->second.c)) {
            printf("%s: no step-1 a, b, c in kStep1, run %d skipped\n", t.c_str(), run);
            continue;
        }
        const Corr k1 = it->second;
        const std::string fname = Form("%s/root/photon_%s_%s_%d.root", base, t.c_str(), pol, run);
        if (gSystem->AccessPathName(fname.c_str())) { printf("no output for %s %s run %d, skipped\n", t.c_str(), pol, run); continue; }
        ROOT::RDataFrame df("photon_pairs", fname);
        auto corr1 = [k1](double E) { return k1.a + k1.b / E + k1.c / (E * E); };
        // part a: E2 in the reference range (corrected), binned in E1
        auto ha = df.Filter([=](double E1, double E2) { return E2 >= rlo && E2 < rhi && E1 >= rlo && E1 < emax; },
                            {"E1", "E2"})
                      .Define("mggc", [corr1](double mgg, double E2) { return mgg / std::sqrt(corr1(E2)); }, {"mgg", "E2"})
                      .Histo2D<double, double>({Form("hA_%s_%d", t.c_str(), run), "", nA, rlo, emax, 300, 0.0, 0.3},
                                               "E1", "mggc");
        // part b: E1 in the reference range (corrected), E2 below it, binned in E2
        auto hb = df.Filter([=](double E1, double E2) { return E1 >= rlo && E1 < rhi && E2 >= emin && E2 < rlo; },
                            {"E1", "E2"})
                      .Define("mggc", [corr1](double mgg, double E1) { return mgg / std::sqrt(corr1(E1)); }, {"mgg", "E1"})
                      .Histo2D<double, double>({Form("hB_%s_%d", t.c_str(), run), "", nB, emin, rlo, 300, 0.0, 0.3},
                                               "E2", "mggc");
        if (!hA.count(t)) {
            hA[t] = static_cast<TH2D*>(ha->Clone(Form("A_%s", t.c_str())));
            hB[t] = static_cast<TH2D*>(hb->Clone(Form("B_%s", t.c_str())));
            hA[t]->SetDirectory(nullptr);
            hB[t]->SetDirectory(nullptr);
            runs_used[t] = std::to_string(run);
            targets.push_back(t);
        } else {
            hA[t]->Add(ha.GetPtr());
            hB[t]->Add(hb.GetPtr());
            runs_used[t] += "+" + std::to_string(run);
        }
    }
    const int n_pages = 2 * targets.size();

    const std::string slices_pdf = std::string(out) + "/" + pl + "_ecorr_step2_slices.pdf";
    const std::string corr_pdf = std::string(out) + "/" + pl + "_ecorr_step2_corr.pdf";
    std::vector<TGraphErrors*> gA_ok, gA_bad, gB_ok, gB_bad;
    std::vector<TF1*> f_corr;
    std::vector<std::string> labels;
    const std::string bgform = Form("[3] + ([4]-[3])*(x-%g)/%g", mlo, mhi - mlo);

    int page = 0;
    for (const auto& t : targets) {
        const std::string runlab = (runs_used[t].find('+') == std::string::npos ? "run " : "runs ") + runs_used[t];
        const int col = target_color(t);
        const Corr k1 = kStep1.at(t + " " + P);

        auto slA = fit_slices(hA[t], "A_" + t, mlo, mhi, bgform);
        auto slB = fit_slices(hB[t], "B_" + t, mlo, mhi, bgform);

        printf("\n=== %s %s %s: step-1 correction a = %.5f, b = %.5f, c = %.6f, IM'(gg) fit in [%g, %g] GeV, "
               "m_pi0 = %.7f GeV\n",
               target_name(t).c_str(), pol, runlab.c_str(), k1.a, k1.b, k1.c, mlo, mhi, kMPi0);
        auto* goA = new TGraphErrors(); auto* gbA = new TGraphErrors();
        auto* goB = new TGraphErrors(); auto* gbB = new TGraphErrors();
        printf("part a: E2 in [%g, %g) GeV corrected, binned in E1\n", rlo, rhi);
        report(slA, "E1", goA, gbA);
        printf("part b: E1 in [%g, %g) GeV corrected, binned in E2\n", rlo, rhi);
        report(slB, "E2", goB, gbB);
        for (auto* g : {goA, gbA, goB, gbB}) { g->SetMarkerColor(col); g->SetLineColor(col); }
        goA->SetMarkerStyle(20); goA->SetMarkerSize(0.8);
        gbA->SetMarkerStyle(24); gbA->SetMarkerSize(0.9);
        goB->SetMarkerStyle(21); goB->SetMarkerSize(0.8);
        gbB->SetMarkerStyle(25); gbB->SetMarkerSize(0.9);

        // combined fit of the good points of parts a and b
        auto* gall = new TGraphErrors();
        for (auto* g : {goA, goB})
            for (int i = 0; i < g->GetN(); ++i) {
                const int j = gall->GetN();
                gall->SetPoint(j, g->GetX()[i], g->GetY()[i]);
                gall->SetPointError(j, 0, g->GetEY()[i]);
            }
        TF1* fc = nullptr;
        if (gall->GetN() >= 4) {
            fc = new TF1(Form("corr_%s", t.c_str()), "[0]+[1]/x+[2]/(x*x)", emin, emax);
            fc->SetParameters(1.0, 0.0, 0.0);
            fc->SetLineColor(col);
            fc->SetLineWidth(1);
            TFitResultPtr rc = gall->Fit(fc, "SQ0");
            printf("corr(E) = a + b/E + c/E^2, parts a + b (%d points):  a = %.5f +- %.5f,  b = %.5f +- %.5f,  "
                   "c = %.6f +- %.6f   chi2/ndf = %.1f/%d%s\n",
                   gall->GetN(), fc->GetParameter(0), fc->GetParError(0), fc->GetParameter(1), fc->GetParError(1),
                   fc->GetParameter(2), fc->GetParError(2), fc->GetChisquare(), fc->GetNDF(),
                   int(rc) == 0 ? "" : "   (corr fit did not converge)");
        } else {
            printf("fewer than 4 good slices: no corr(E) fit\n");
        }
        gA_ok.push_back(goA); gA_bad.push_back(gbA); gB_ok.push_back(goB); gB_bad.push_back(gbB);
        f_corr.push_back(fc);
        labels.push_back(target_name(t) + " " + runlab);

        // slices pages: part a, then part b
        for (int part = 0; part < 2; ++part) {
            ++page;
            const char* mode = (page == 1 && n_pages > 1) ? "(" : (page == n_pages && n_pages > 1) ? ")" : "";
            const std::string title = target_name(t) + " " + pol + " " + runlab + (part == 0 ? ", part a" : ", part b");
            if (part == 0)
                slices_page(slA, t, title, "E_{1}", col, mlo, mhi, bgform, slices_pdf, mode);
            else
                slices_page(slB, t, title, "E_{2}", col, mlo, mhi, bgform, slices_pdf, mode);
        }
    }

    // ---- corr page: one panel per target, same axes ----
    const int nt = f_corr.size();
    if (nt == 0) { printf("\nno target with step-1 parameters and output: nothing written\n"); return; }
    const int pcol = (nt == 4) ? 2 : std::max(nt, 1), prow = (nt == 4) ? 2 : 1;
    TCanvas cc("c_corr", "", 500 * pcol, 380 * prow);
    cc.Divide(pcol, prow, 0.002, 0.002);
    const double ylo = 0.85, yhi = 1.10;
    for (int i = 0; i < nt; ++i) {
        cc.cd(i + 1);
        gPad->SetLeftMargin(0.14); gPad->SetBottomMargin(0.13);
        auto* frame = new TH1D(Form("frame_%d", i), ";E [GeV] (bin centre);corr(E) = (IM' / m_{#pi^{0}})^{2}",
                               10, emin - 0.05, emax + 0.05);
        frame->SetDirectory(nullptr);
        frame->SetMinimum(ylo); frame->SetMaximum(yhi);
        frame->Draw("AXIS");
        auto* one = new TLine(emin - 0.05, 1.0, emax + 0.05, 1.0); one->SetLineStyle(3); one->Draw();
        for (auto* g : {gA_ok[i], gA_bad[i], gB_ok[i], gB_bad[i]})
            if (g->GetN()) g->Draw("P same");
        if (f_corr[i]) {
            f_corr[i]->Draw("same");
            TLatex tp; tp.SetNDC(); tp.SetTextSize(0.045); tp.SetTextColor(f_corr[i]->GetLineColor());
            tp.DrawLatex(0.17, 0.84, Form("a = %.4f, b = %.4f, c = %.5f", f_corr[i]->GetParameter(0),
                                          f_corr[i]->GetParameter(1), f_corr[i]->GetParameter(2)));
        }
        TLatex ttl; ttl.SetNDC(); ttl.SetTextSize(0.04); ttl.SetTextAlign(21);
        ttl.DrawLatex(0.55, 0.94, Form("%s %s, reference photon #in [%.1f, %.1f) GeV corrected", labels[i].c_str(), pol, rlo, rhi));
        auto* leg = new TLegend(0.16, 0.20, 0.70, 0.34);
        leg->SetBorderSize(0); leg->SetFillStyle(0); leg->SetTextSize(0.038);
        leg->AddEntry(gA_ok[i], "E_{2} corrected, vs E_{1}", "p");
        leg->AddEntry(gB_ok[i], "E_{1} corrected, vs E_{2}", "p");
        leg->Draw();
        TLatex note; note.SetNDC(); note.SetTextSize(0.035);
        note.DrawLatex(0.17, 0.16, "line: a + b/E + c/E^{2} to both;  open: not used in the line fit");
    }
    cc.Print(corr_pdf.c_str());
    printf("\nwrote %s and %s\n", slices_pdf.c_str(), corr_pdf.c_str());
}
