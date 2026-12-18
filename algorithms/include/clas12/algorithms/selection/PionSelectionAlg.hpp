#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <limits>
#include <memory>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>
#include <clas12/CDReaders.hpp>
#include <clas12/Constants.hpp>
#include <clas12/ReadBank.hpp>
#include <clas12/Target.hpp>
#include <clas12/bankdefs/REC_Event.hpp>
#include <clas12/bankdefs/REC_Particle.hpp>
#include <clas12/bankdefs/REC_Scintillator.hpp>
#include <clas12/bankdefs/REC_Calorimeter.hpp>
#include <clas12/bankdefs/REC_Traj.hpp>
#include <clas12/framework/core/Algorithm.hpp>
#include <clas12/framework/core/CandidateUtils.hpp>
#include <clas12/framework/core/Cutflow.hpp>
#include <clas12/framework/core/Decisions.hpp>
#include <clas12/framework/core/Event.hpp>
#include <clas12/framework/core/NTupleStruct.hpp>
#include <clas12/framework/core/Property.hpp>
#include <clas12/framework/core/HistogramAliases.hpp>
#include <clas12/framework/core/HistogramReflect.hpp>
#include <clas12/framework/core/ServiceReflect.hpp>
#include <clas12/framework/services/HistogramService.hpp>
#include <clas12/framework/services/LoggingService.hpp>
#include <clas12/framework/services/NTupleService.hpp>
#include <clas12/services/VzCorrectorService.hpp>
#include "clas12/bankdefs/generated_readers.hpp"

namespace algorithms {

using namespace framework;

/// Configuration for PionSelectionAlg.
struct PionSelectionConfig {
    Target target = Target::LD2;
    Polarity polarity = Polarity::Outbending;
    std::vector<double> sigma_scan = {};  ///< Override `sigma_scan_values` if non-empty.

    double chi2pid_min = -10.0;
    double chi2pid_max = 10.0;
    double momentum_min = 0.3;
    double momentum_max = 10.0;
    /// Central-detector (CD) chi2pid window and momentum range. NaN = use the FD value above.
    /// cd_momentum_min = 0.2 GeV (v5.4), where the CD pion momentum distribution starts in the RG-D SIDIS-train data.
    double cd_chi2pid_min  = std::numeric_limits<double>::quiet_NaN();
    double cd_chi2pid_max  = std::numeric_limits<double>::quiet_NaN();
    double cd_momentum_min = 0.2;
    double cd_momentum_max = std::numeric_limits<double>::quiet_NaN();
    bool enable_ntuple = true;
    bool enable_detector_region_cut = true;
    bool enable_fiducial_cuts = true;
    bool enable_chi2pid_cut = true;
    bool enable_momentum_cut = true;
    bool enable_vz_cut = true;
    bool enable_delta_t_cut = true;
    /// Delta-Vz = Vz(e-) - Vz(pi) coincidence cut (common note Sec. 5.3). Off by
    /// default so analyses that never applied it keep their selection unchanged.
    bool enable_delta_vz_cut = false;
    bool enable_central_pions = false;
    /// CVT fiducial cut for CD pions: edge > 0 in CVT layers 1, 3, 5, 7, 12 (missing layer passes;
    /// as Iguana clas12::rga::FiducialFilterPass2) and phi at layer 12 outside the RG-D windows of
    /// the pion's charge (see pass_cvt_fiducial_cut).
    bool enable_cvt_fiducial = true;
    double delta_t_sigma = 3.0;
    std::vector<double> sigma_scan_values = {};

    /// SIDIS-train prescale split (RGDSidisWagon keeps 1 in 5 events with 0.8 < Q2 < 2.0 GeV2).
    /// When set (e.g. 2.0), the pi+/pi- cutflows are also counted separately for Q2 < split and
    /// Q2 >= split, with Q2 computed as in RGDSidisWagon: -(k - k')^2, k = (0, 0, E, E) with
    /// E = train_beam_energy, k' from the trigger electron's REC::Particle momentum. NaN = off.
    double train_q2_split = std::numeric_limits<double>::quiet_NaN();
    double train_beam_energy = 10.54;

    // DC fiducial thresholds [cm] (edge > threshold in each region) override. NaN = use the built-in
    // value of the common note (Sec. 5.4) for this charge and polarity (dc_threshold).
    double dc_piplus_r1_min  = std::numeric_limits<double>::quiet_NaN();
    double dc_piplus_r2_min  = std::numeric_limits<double>::quiet_NaN();
    double dc_piplus_r3_min  = std::numeric_limits<double>::quiet_NaN();
    double dc_piminus_r1_min = std::numeric_limits<double>::quiet_NaN();
    double dc_piminus_r2_min = std::numeric_limits<double>::quiet_NaN();
    double dc_piminus_r3_min = std::numeric_limits<double>::quiet_NaN();

    // Delta-Vz window [cm] override (Vz(e-) - Vz(pi)). NaN = use the built-in OB / IB windows
    // of the common note (Sec. 5.3), per target.
    double delta_vz_piplus_min  = std::numeric_limits<double>::quiet_NaN();
    double delta_vz_piplus_max  = std::numeric_limits<double>::quiet_NaN();
    double delta_vz_piminus_min = std::numeric_limits<double>::quiet_NaN();
    double delta_vz_piminus_max = std::numeric_limits<double>::quiet_NaN();

    // Keep an explicit config_fields() so the TOML-binding surface is preserved
    // exactly: `target`, `sigma_scan`, etc. stay deliberately unbound. (Dropping
    // it and relying on PFR would newly bind every aggregate field to TOML.)
    static constexpr auto config_fields() {
        using T = PionSelectionConfig;
        return std::make_tuple(
            field("polarity",                   &T::polarity),
            field("chi2pid_min",                &T::chi2pid_min),
            field("chi2pid_max",                &T::chi2pid_max),
            field("momentum_min",               &T::momentum_min),
            field("momentum_max",               &T::momentum_max),
            field("cd_chi2pid_min",             &T::cd_chi2pid_min),
            field("cd_chi2pid_max",             &T::cd_chi2pid_max),
            field("cd_momentum_min",            &T::cd_momentum_min),
            field("cd_momentum_max",            &T::cd_momentum_max),
            field("enable_ntuple",              &T::enable_ntuple),
            field("enable_detector_region_cut", &T::enable_detector_region_cut),
            field("enable_fiducial_cuts",       &T::enable_fiducial_cuts),
            field("enable_chi2pid_cut",         &T::enable_chi2pid_cut),
            field("enable_momentum_cut",        &T::enable_momentum_cut),
            field("enable_vz_cut",              &T::enable_vz_cut),
            field("enable_delta_t_cut",         &T::enable_delta_t_cut),
            field("enable_delta_vz_cut",        &T::enable_delta_vz_cut),
            field("dc_piplus_r1_min",           &T::dc_piplus_r1_min),
            field("dc_piplus_r2_min",           &T::dc_piplus_r2_min),
            field("dc_piplus_r3_min",           &T::dc_piplus_r3_min),
            field("dc_piminus_r1_min",          &T::dc_piminus_r1_min),
            field("dc_piminus_r2_min",          &T::dc_piminus_r2_min),
            field("dc_piminus_r3_min",          &T::dc_piminus_r3_min),
            field("delta_vz_piplus_min",        &T::delta_vz_piplus_min),
            field("delta_vz_piplus_max",        &T::delta_vz_piplus_max),
            field("delta_vz_piminus_min",       &T::delta_vz_piminus_min),
            field("delta_vz_piminus_max",       &T::delta_vz_piminus_max),
            field("enable_central_pions",       &T::enable_central_pions),
            field("enable_cvt_fiducial",        &T::enable_cvt_fiducial),
            field("delta_t_sigma",              &T::delta_t_sigma),
            field("sigma_scan_values",          &T::sigma_scan_values),
            field("train_q2_split",             &T::train_q2_split),
            field("train_beam_energy",          &T::train_beam_energy));
    }
};

static_assert(std::is_aggregate_v<PionSelectionConfig>, "PionSelectionConfig must stay a simple aggregate for PFR reflection");

/// Pion species tag — selects the per-species histogram label/directory at
/// compile time so one templated histogram struct serves both π⁺ and π⁻.
enum class PionSpecies { Plus, Minus };

/// Compile-time ROOT title label ("#pi^{+}" / "#pi^{-}") for a species, so one
/// templated histogram struct reproduces the per-species titles verbatim.
template <PionSpecies Sp>
inline constexpr std::string_view pion_label = (Sp == PionSpecies::Plus) ? std::string_view{"#pi^{+}"} : std::string_view{"#pi^{-}"};

/**
 * @brief N-Tuple data structure for pion kinematics
 */
struct PionNTupleData {
    double p = 0.0;
    double theta = 0.0;
    double phi = 0.0;
    double vz = 0.0;
    double vx = 0.0;
    double vy = 0.0;
    double chi2pid = 0.0;
    double beta = 0.0;
    double delta_t = 0.0;
    double tof_mass2 = 0.0;
    double tof_path = 0.0;
    int sector = 0;
    double beta_expected = 0.0;
    double beta_diff = 0.0;
    int is_forward = 0;
    double pcal_lv = 0.0;
    double pcal_lw = 0.0;

    template <typename T>
    auto from(const T& c) -> void {
        p = c.p; theta = c.theta; phi = c.phi;
        vz = c.vz; vx = c.vx; vy = c.vy;
        chi2pid = c.chi2pid; beta = c.beta; delta_t = c.delta_t;
        tof_mass2 = c.tof_mass2; tof_path = c.tof_path; sector = c.sector;
        beta_expected = c.beta_expected; beta_diff = c.beta_diff;
        is_forward = c.is_forward_detector ? 1 : 0;
        pcal_lv = c.pcal_lv; pcal_lw = c.pcal_lw;
    }

    static constexpr auto ntuple_fields() {
        using T = PionNTupleData;
        return std::make_tuple(field("p", &T::p), field("theta", &T::theta), field("phi", &T::phi), field("vz", &T::vz), field("vx", &T::vx), field("vy", &T::vy), field("chi2pid", &T::chi2pid), field("beta", &T::beta), field("delta_t", &T::delta_t), field("tof_mass2", &T::tof_mass2), field("tof_path", &T::tof_path), field("sector", &T::sector), field("beta_expected", &T::beta_expected), field("beta_diff", &T::beta_diff), field("is_forward", &T::is_forward), field("pcal_lv", &T::pcal_lv), field("pcal_lw", &T::pcal_lw));
    }
};

/**
 * @brief Reconstructed pion candidate with full kinematics and cut decisions
 */
struct PionCandidate {
    Particle pion;
    double p = 0.0;
    double theta = 0.0;
    double phi = 0.0;
    double vz = 0.0;
    double chi2pid = 0.0;
    double beta = 0.0;
    double delta_t = 0.0;
    double beta_expected = 0.0;
    int sector = 0;
    double tof_time = 0.0;
    double tof_path = 0.0;
    double vx = 0.0;
    double vy = 0.0;
    double tof_mass2 = 0.0;
    double beta_diff = 0.0;
    double pcal_lv = 0.0;
    double pcal_lw = 0.0;
    bool is_forward_detector = false;
    bool is_central_detector = false;
    bool has_ctof = false;           ///< CD pion with a CTOF hit and path > 0 (Delta-t defined)
    bool has_ftof = false;           ///< FD pion with an FTOF hit and path > 0 (Delta-t defined)

    bool passes_dc_fiducial = false;
    bool passes_cvt_fiducial = false;
    bool passes_chi2pid = false;
    bool passes_momentum = false;
    bool passes_vz = false;
    double delta_vz = 0.0;           ///< Vz(e-) - Vz(pi), raw vertices [cm]
    double vz_corr = 0.0;            ///< CD pions: Vz with the CD pion correction (raw Vz when it is not loaded); FD: raw Vz
    double delta_vz_corr = 0.0;      ///< CD pions: corrected Vz(e-) - corrected Vz(pi) [cm]; FD: same as delta_vz
    double cvt_phi12 = std::numeric_limits<double>::quiet_NaN();  ///< phi [deg, 0-360) at CVT layer 12; NaN if none
    double cvt_chi2ndf = std::numeric_limits<double>::quiet_NaN();  ///< REC::Track chi2/NDF of the CVT track; NaN if none or NDF <= 0
    std::array<double, 5> cvt_edge = {std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::quiet_NaN()};  ///< REC::Traj edge [cm] at CVT layers 1, 3, 5, 7, 12; NaN if no row
    bool passes_delta_vz = false;
    bool passes_delta_t = false;
    bool passes_all_cuts = false;
};

/**
 * @brief Pion (π⁺/π⁻) selection and analysis algorithm
 */
class PionSelectionAlg : public ConfigurableAlgorithm<PionSelectionConfig> {
   public:

    explicit PionSelectionAlg(std::string name = "PionSelection", Config config = {})
        : ConfigurableAlgorithm(std::move(name), std::move(config)), m_cutflow_piplus("π⁺ Selection"), m_cutflow_piminus("π⁻ Selection"),
          m_cutflow_piplus_low("π⁺ Selection (train Q² < split)"), m_cutflow_piplus_high("π⁺ Selection (train Q² >= split)"),
          m_cutflow_piminus_low("π⁻ Selection (train Q² < split)"), m_cutflow_piminus_high("π⁻ Selection (train Q² >= split)") {
        if (!m_config.sigma_scan.empty()) m_config.sigma_scan_values = m_config.sigma_scan;
        wire_services(*this);  // reflects ServiceRef members (refl-cpp)
        declare_banks_typed<bankdefs::REC_Event, bankdefs::REC_Particle, bankdefs::REC_Scintillator, bankdefs::REC_Calorimeter, bankdefs::REC_Traj, bankdefs::REC_Track>();
        declare_ntuple(m_ntuple_piplus, [this] { return m_config.enable_ntuple; });
        declare_ntuple(m_ntuple_piminus, [this] { return m_config.enable_ntuple; });
    }

    auto on_initialize() -> StatusCode override {
        Log::subsection(fmt::format("{} Configuration", name()));
        log_info("Target: {}", m_config.target == Target::LD2 ? "LD2" : "Other");
        log_info("Chi2PID range: [{}, {}], Momentum range: [{}, {}] GeV", m_config.chi2pid_min, m_config.chi2pid_max, m_config.momentum_min, m_config.momentum_max);
        log_info("Cut toggles: detector_region={}, fiducial={}, chi2pid={}, momentum={}, vz={}, delta_t={}", m_config.enable_detector_region_cut, m_config.enable_fiducial_cuts, m_config.enable_chi2pid_cut, m_config.enable_momentum_cut, m_config.enable_vz_cut, m_config.enable_delta_t_cut);
        log_info("Central pions: {}, CVT fiducial: {}", m_config.enable_central_pions ? "enabled" : "disabled", m_config.enable_cvt_fiducial ? "enabled" : "disabled");
        log_info("CD Delta-t: CTOF, mu +- {} sigma, RG-D CD parameters, p frozen above 2.5 GeV (2.0 GeV for IB CxC pi-); no CTOF hit = rejected", m_config.delta_t_sigma);
        log_info("CVT layer-12 phi windows [deg]: pi- (11.2, 28.4), (135.0, 151.8), (258.5, 271.7); pi+ (26.7, 38.9), (121.8, 131.7), (150.0, 165.3), (266.8, 286.6)");
        log_info("CD Chi2PID range: [{}, {}], CD Momentum range: [{}, {}] GeV", cd_value(m_config.cd_chi2pid_min, m_config.chi2pid_min), cd_value(m_config.cd_chi2pid_max, m_config.chi2pid_max), cd_value(m_config.cd_momentum_min, m_config.momentum_min), cd_value(m_config.cd_momentum_max, m_config.momentum_max));
        log_info("Polarity: {}", to_string(m_config.polarity));
        if (m_config.target == Target::CxC || m_config.target == Target::CuSn || m_config.target == Target::Cu || m_config.target == Target::Sn) {
            for (const bool pp : {false, true}) {
                const auto w = VzCorrectorService::pion_voigt_window(m_config.target, m_config.polarity, pp);
                const bool cd_corr = m_vz_corrector && m_vz_corrector->cd_pion_loaded(pp);
                log_info("{} Vz cut (CD pions) {}: upstream [{:.2f}, {:.2f}], downstream [{:.2f}, {:.2f}] cm (FD pion windows, mu +- 3 sigma_eff){}", cd_corr ? "Corrected" : "Raw", pp ? "pi+" : "pi-", w.mu_hi - 3 * w.sigma_hi, w.mu_hi + 3 * w.sigma_hi, w.mu_lo - 3 * w.sigma_lo, w.mu_lo + 3 * w.sigma_lo, cd_corr ? " on the CD pion corrected Vz" : " on raw Vz (no CD pion correction loaded)");
            }
        } else {
            log_info("Raw Vz cut (CD pions): [-15, 5] cm");
        }
        log_info("DC fiducial [cm]: pi+ R1>{} R2>{} R3>{}, pi- R1>{} R2>{} R3>{}", dc_threshold(true, 1), dc_threshold(true, 2), dc_threshold(true, 3), dc_threshold(false, 1), dc_threshold(false, 2), dc_threshold(false, 3));
        log_info("FD Delta-t: a pion with no FTOF hit is rejected");
        if (m_config.enable_delta_vz_cut) {
            const bool override_set = !std::isnan(m_config.delta_vz_piplus_min) && !std::isnan(m_config.delta_vz_piplus_max) && !std::isnan(m_config.delta_vz_piminus_min) && !std::isnan(m_config.delta_vz_piminus_max);
            const bool any_set = !std::isnan(m_config.delta_vz_piplus_min) || !std::isnan(m_config.delta_vz_piplus_max) || !std::isnan(m_config.delta_vz_piminus_min) || !std::isnan(m_config.delta_vz_piminus_max);
            if (any_set && !override_set) {
                log_error("Delta-Vz override: set all four of delta_vz_pi{{plus,minus}}_{{min,max}}, or none");
                return StatusCode::FAILURE();
            }
            log_info("Delta-Vz cut [cm] (e - pi): pi+ [{}, {}], pi- [{}, {}]{}", delta_vz_window(true, Target::LD2).min, delta_vz_window(true, Target::LD2).max, delta_vz_window(false, Target::LD2).min, delta_vz_window(false, Target::LD2).max, override_set ? " (config override, all targets)" : " (common note, LD2 row shown; per target and polarity)");
            log_info("Delta-Vz cut (CD pions): |Delta-Vz| < 20 cm with Delta-Vz = corrected Vz(e-) - corrected Vz(pi) (electron correction, CD pion correction; raw Vz where a correction is not loaded); CxC / CuSn: electron and pion in the same foil (corrected Vz split at -5.5 cm)");
        } else {
            log_info("Delta-Vz cut: disabled");
        }
        log_info("Delta-t sigma: {}", m_config.delta_t_sigma);
        if (!std::isnan(m_config.train_q2_split)) log_info("Train Q2 split: cutflows also counted for Q2 < {} and Q2 >= {} GeV2 (Q2 as in RGDSidisWagon, beam {} GeV)", m_config.train_q2_split, m_config.train_q2_split, m_config.train_beam_energy);
        if (!m_config.sigma_scan_values.empty()) log_info("Sigma scan enabled with values: [{}]", fmt::join(m_config.sigma_scan_values, ", "));

        // PionSelectionConfig has no enable_histograms flag, so (as before)
        // histograms are always booked. register_fields() derives each ROOT
        // path from the member name under the directory prefix; the per-sector
        // arrays carry runtime names (_S1.._S6) and are booked by hand.
        register_fields(*m_hist, "/Pion/PiPlus/Forward",          h_piplus_fwd);
        register_fields(*m_hist, "/Pion/PiPlus/Central",          h_piplus_central);
        register_fields(*m_hist, "/Pion/PiPlus/Forward/NMinus1",  h_piplus_nm1);
        register_fields(*m_hist, "/Pion/PiMinus/Forward",         h_piminus_fwd);
        register_fields(*m_hist, "/Pion/PiMinus/Central",         h_piminus_central);
        register_fields(*m_hist, "/Pion/PiMinus/Forward/NMinus1", h_piminus_nm1);
        book_sector_histograms(h_piplus_sectors,  "/Pion/PiPlus/Forward",  "#pi^{+}");
        book_sector_histograms(h_piminus_sectors, "/Pion/PiMinus/Forward", "#pi^{-}");

        return StatusCode::SUCCESS();
    }

    auto process(Event& event) -> StatusCode override {
        if (!event.passes_decision_typed(Decisions::HasGoodDISElectron)) return StatusCode::FILTERED();

        auto& rec_event = event.bank<bankdefs::REC_Event>();
        if (rec_event.rows() == 0) return StatusCode::SUCCESS();
        const double start_time = static_cast<double>(rec_event.startTime(0));
        // Trigger-electron vertex for the Delta-Vz cut (raw vz, as in the common note).
        const auto electron_opt = event.retrieve_typed(Keys::TriggerElectron);
        const double electron_vz = electron_opt ? electron_opt->vz() : std::numeric_limits<double>::quiet_NaN();
        // Corrected trigger-electron vertex (electron Vz correction; raw vz when it is not loaded), for the CD Delta-Vz.
        double electron_vz_corr = electron_vz;
        if (electron_opt && m_vz_corrector) {
            const int e_sector = electron_opt->calo().pcal_sector;
            if (e_sector >= 1 && e_sector <= 6)
                electron_vz_corr = m_vz_corrector->corrected_vz(electron_vz, electron_opt->p(), electron_opt->theta(), electron_opt->phi(), e_sector);
        }
        // Train prescale split: Q2 exactly as in RGDSidisWagon (no momentum corrections).
        const bool do_split = !std::isnan(m_config.train_q2_split) && electron_opt.has_value();
        const bool low_q2 = do_split && train_q2(*electron_opt) < m_config.train_q2_split;

        auto piplus_candidates = build_pion_candidates(event.pions_plus(), start_time, true, electron_vz, electron_vz_corr);
        for (auto& cand : piplus_candidates) {
            cand.passes_all_cuts = evaluate_cutflow(cand, m_cutflow_piplus);
            if (do_split) (void)evaluate_cutflow(cand, low_q2 ? m_cutflow_piplus_low : m_cutflow_piplus_high);
            evaluate_region_cutflows(cand, m_cf_piplus_fd, m_cf_piplus_cd, do_split, low_q2);
        }
        fill_pre_cut_histograms(piplus_candidates, true);
        fill_nminus1_histograms(piplus_candidates, true);
        fill_post_cut_histograms(piplus_candidates, true);
        fill_ntuple(piplus_candidates, true);
        auto selected_piplus = collect_passing_particles(piplus_candidates);

        auto piminus_candidates = build_pion_candidates(event.pions_minus(), start_time, false, electron_vz, electron_vz_corr);
        for (auto& cand : piminus_candidates) {
            cand.passes_all_cuts = evaluate_cutflow(cand, m_cutflow_piminus);
            if (do_split) (void)evaluate_cutflow(cand, low_q2 ? m_cutflow_piminus_low : m_cutflow_piminus_high);
            evaluate_region_cutflows(cand, m_cf_piminus_fd, m_cf_piminus_cd, do_split, low_q2);
        }
        fill_pre_cut_histograms(piminus_candidates, false);
        fill_nminus1_histograms(piminus_candidates, false);
        fill_post_cut_histograms(piminus_candidates, false);
        fill_ntuple(piminus_candidates, false);
        auto selected_piminus = collect_passing_particles(piminus_candidates);

        event.store_typed(Keys::SelectedPiPlus, selected_piplus);
        event.store_typed(Keys::SelectedPiMinus, selected_piminus);
        event.set_decision_typed(Decisions::HasGoodPiMinus, !selected_piminus.empty());
        event.set_decision_typed(Decisions::HasGoodPiPlus, !selected_piplus.empty());

        if (!m_config.sigma_scan_values.empty()) {
            for (double scan_sigma : m_config.sigma_scan_values) {
                auto scan_piplus = collect_passing_with_sigma(piplus_candidates, true, scan_sigma);
                event.store_typed(TypedKey<std::vector<Particle>>(format_sigma_key("SelectedPiPlus", scan_sigma)), std::move(scan_piplus));
                auto scan_piminus = collect_passing_with_sigma(piminus_candidates, false, scan_sigma);
                event.store_typed(TypedKey<std::vector<Particle>>(format_sigma_key("SelectedPiMinus", scan_sigma)), std::move(scan_piminus));
            }
        }

        static constexpr std::array<std::pair<int, const char*>, 5> CUMULATIVE_STEPS = {{{0, "noPionCuts"}, {1, "plusDCFiducial"}, {2, "plusChi2PID"}, {3, "plusMomentum"}, {4, "plusVertexZ"}}};
        for (const auto& [step, label] : CUMULATIVE_STEPS) {
            event.store_typed(TypedKey<std::vector<Particle>>(fmt::format("PiPlus_{}", label)), collect_passing_cumulative(piplus_candidates, step));
            event.store_typed(TypedKey<std::vector<Particle>>(fmt::format("PiMinus_{}", label)), collect_passing_cumulative(piminus_candidates, step));
        }

        return StatusCode::SUCCESS();
    }

    auto on_finalize() -> StatusCode override {
        log_info("Finalizing pion selection algorithm");

        auto piplus_count = m_cutflow_piplus.get_count("Delta Vz");
        auto piminus_count = m_cutflow_piminus.get_count("Delta Vz");
        log_info("π⁺ passing all cuts: {}", piplus_count);
        log_info("π⁻ passing all cuts: {}", piminus_count);

        if (m_config.enable_ntuple) {
            log_info("N-tuple entries: π⁺={}, π⁻={}", m_ntuple_piplus.entries(), m_ntuple_piminus.entries());
        }

        m_cutflow_piplus.print();
        m_cutflow_piminus.print();
        if (!std::isnan(m_config.train_q2_split)) {
            log_info("Train Q2 split at {} GeV2: weighted count = 5 x (Q2 < split) + (Q2 >= split)", m_config.train_q2_split);
            m_cutflow_piplus_low.print();
            m_cutflow_piplus_high.print();
            m_cutflow_piminus_low.print();
            m_cutflow_piminus_high.print();
        }
        // Per-region cutflows (FD and CD separately; stages that do not apply to a region pass everything there)
        m_cf_piplus_fd.all.print();
        m_cf_piplus_cd.all.print();
        m_cf_piminus_fd.all.print();
        m_cf_piminus_cd.all.print();
        if (!std::isnan(m_config.train_q2_split)) {
            for (auto* cf : {&m_cf_piplus_fd, &m_cf_piplus_cd, &m_cf_piminus_fd, &m_cf_piminus_cd}) {
                cf->low.print();
                cf->high.print();
            }
        }

        Log::print_yield_summary_table("Pion Analysis Statistics", {"Particle", "Passing All Cuts"}, {{"π⁺", fmt::format("{}", piplus_count)}, {"π⁻", fmt::format("{}", piminus_count)}});

        Log::print_yield_summary_table("Detector Region (pre-cut)", {"Region", "π⁺", "π⁻"}, {{"Forward", fmt::format("{}", m_piplus_forward.load()), fmt::format("{}", m_piminus_forward.load())}, {"Central", fmt::format("{}", m_piplus_central.load()), fmt::format("{}", m_piminus_central.load())}, {"Other", fmt::format("{}", m_piplus_other.load()), fmt::format("{}", m_piminus_other.load())}});

        auto pip_fwd = m_piplus_forward.load();
        auto pim_fwd = m_piminus_forward.load();
        auto pip_nan = m_piplus_pcal_nan.load();
        auto pim_nan = m_piminus_pcal_nan.load();
        Log::print_yield_summary_table("PCAL lv/lw NaN (forward pions)", {"", "π⁺", "π⁻"}, {{"Forward total", fmt::format("{}", pip_fwd), fmt::format("{}", pim_fwd)}, {"PCAL NaN", fmt::format("{}", pip_nan), fmt::format("{}", pim_nan)}, {"NaN fraction", pip_fwd > 0 ? fmt::format("{:.1f}%", 100.0 * pip_nan / pip_fwd) : "N/A", pim_fwd > 0 ? fmt::format("{:.1f}%", 100.0 * pim_nan / pim_fwd) : "N/A"}});

        auto sum_entries = [](const auto& slot) -> std::size_t {
            if (!slot) return 0;
            std::size_t total = 0;
            for (std::size_t i = 0; i < slot->size(); ++i) total += slot->at(i).n;
            return total;
        };
        std::vector<std::vector<std::string>> sector_rows;
        for (int sector = 1; sector <= 6; ++sector) {
            int idx = sector - 1;
            std::size_t pip = sum_entries(h_piplus_sectors.momentum_sector[idx]);
            std::size_t pim = sum_entries(h_piminus_sectors.momentum_sector[idx]);
            sector_rows.push_back({fmt::format("{}", sector), fmt::format("{}", pip), fmt::format("{}", pim)});
        }
        Log::print_yield_summary_table("Per-Sector Counts (post-cut)", {"Sector", "π⁺", "π⁻"}, sector_rows);

        return StatusCode::SUCCESS();
    }

   private:
    FRAMEWORK_REFLECT_FRIEND;  // let refl-cpp reflect the private ServiceRef members

    Cutflow m_cutflow_piplus;
    Cutflow m_cutflow_piminus;
    Cutflow m_cutflow_piplus_low;
    Cutflow m_cutflow_piplus_high;
    Cutflow m_cutflow_piminus_low;
    Cutflow m_cutflow_piminus_high;

    /// One region's cutflow, plus its two train-Q2 halves (filled only when train_q2_split is set).
    struct RegionCutflows {
        Cutflow all;
        Cutflow low;
        Cutflow high;
        explicit RegionCutflows(const std::string& base) : all(base), low(base + " (train Q² < split)"), high(base + " (train Q² >= split)") {}
    };
    RegionCutflows m_cf_piplus_fd{"π⁺ Selection FD"};
    RegionCutflows m_cf_piplus_cd{"π⁺ Selection CD"};
    RegionCutflows m_cf_piminus_fd{"π⁻ Selection FD"};
    RegionCutflows m_cf_piminus_cd{"π⁻ Selection CD"};

    /// Send a candidate through the cutflow of its own region (FD or CD), and its train-Q2 half if split.
    auto evaluate_region_cutflows(const PionCandidate& c, RegionCutflows& fd, RegionCutflows& cd, bool do_split, bool low_q2) const -> void {
        RegionCutflows* r = c.is_forward_detector ? &fd : (c.is_central_detector ? &cd : nullptr);
        if (!r) return;
        (void)evaluate_cutflow(c, r->all);
        if (do_split) (void)evaluate_cutflow(c, low_q2 ? r->low : r->high);
    }

    std::atomic<size_t> m_piplus_pcal_nan{0};
    std::atomic<size_t> m_piminus_pcal_nan{0};
    std::atomic<size_t> m_piplus_forward{0};
    std::atomic<size_t> m_piplus_central{0};
    std::atomic<size_t> m_piplus_other{0};
    std::atomic<size_t> m_piminus_forward{0};
    std::atomic<size_t> m_piminus_central{0};
    std::atomic<size_t> m_piminus_other{0};

    ServiceRef<HistogramService>    m_hist;
    ServiceRef<VzCorrectorService>  m_vz_corrector;

    NTupleWriter<PionNTupleData> m_ntuple_piplus{"pion_plus"};
    NTupleWriter<PionNTupleData> m_ntuple_piminus{"pion_minus"};

    // Forward-detector histograms (prefix "/Pion/Pi{Plus,Minus}/Forward"). The
    // member name reproduces the original leaf; titles carry the species label.
    // Pure H*Auto aggregate so register_fields()/Boost.PFR walks it cleanly; the
    // runtime-named per-sector histograms live in a separate, non-reflected
    // struct (ForwardSectorHistograms) booked by book_sector_histograms().
    template <PionSpecies Sp>
    struct ForwardHistograms {
        static constexpr std::string_view L = pion_label<Sp>;

        H1Auto momentum{std::string(L) + " Forward Momentum;Momentum [GeV/c];Counts", 0.0, 11.0, 100};
        H1Auto theta{std::string(L) + " Forward #theta;#theta [deg];Counts", 0.0, 180.0, 180};
        H1Auto phi{std::string(L) + " Forward #phi;#phi [deg];Counts", -180.0, 180.0, 360};
        H1Auto vz{std::string(L) + " Forward v_{z};v_{z} [cm];Events", -40, 40, 200};
        H1Auto chi2pid{std::string(L) + " Forward #chi^{2}_{PID};#chi^{2};Events", -10, 10, 200};
        H1Auto beta{std::string(L) + " Forward #beta;#beta;Events", 0.7, 1.05, 100};

        H1Auto momentum_precut{std::string(L) + " Forward Momentum (pre-cut);Momentum [GeV/c];Counts", 0.0, 11.0, 100};
        H1Auto theta_precut{std::string(L) + " Forward #theta (pre-cut);#theta [deg];Counts", 0.0, 180.0, 180};
        H1Auto phi_precut{std::string(L) + " Forward #phi (pre-cut);#phi [deg];Counts", -180.0, 180.0, 360};
        H1Auto vz_precut{std::string(L) + " Forward v_{z} (pre-cut);v_{z} [cm];Events", -40, 40, 200};
        H1Auto chi2pid_precut{std::string(L) + " Forward #chi^{2}_{PID} (pre-cut);#chi^{2};Events", -10, 10, 200};
        H1Auto delta_t_precut{std::string(L) + " Forward #Deltat (pre-cut);#Deltat [ns];Events", -2, 2, 200};
        // Vz with the same VzCorrectorService pion correction used by the FD Vz cut (filled only when the service is present)
        H1Auto vz_corr_precut{std::string(L) + " Forward corrected v_{z} (pre-cut);v_{z} corrected [cm];Events", -20, 5, 500};
        H2Auto vz_corr_vs_sector{std::string(L) + " Forward corrected v_{z} vs sector (pre-cut);Sector;v_{z} corrected [cm]", 0.5, 6.5, 6, -20, 5, 500};
        // corrected Vz vs theta, phi and p, before any pion cut (same pion correction as the FD Vz cut)
        H2Auto vz_corr_vs_theta{std::string(L) + " Forward corrected v_{z} vs #theta (pre-cut);#theta [deg];v_{z} corrected [cm]", 0, 45, 90, -20, 5, 200};
        H2Auto vz_corr_vs_phi{std::string(L) + " Forward corrected v_{z} vs #phi (pre-cut);#phi [deg];v_{z} corrected [cm]", -180, 180, 180, -20, 5, 200};
        H2Auto vz_corr_vs_p{std::string(L) + " Forward corrected v_{z} vs p (pre-cut);p [GeV/c];v_{z} corrected [cm]", 0, 8, 80, -20, 5, 200};

        H1Auto pcal_lv_precut{std::string(L) + " Forward PCAL lv (pre-cut);lv [cm];Events", 0, 450, 200};
        H1Auto pcal_lw_precut{std::string(L) + " Forward PCAL lw (pre-cut);lw [cm];Events", 0, 450, 200};
        H2Auto pcal_lw_vs_lv{std::string(L) + " Forward PCAL lw vs lv (pre-cut);lv [cm];lw [cm]", 0, 450, 200, 0, 450, 200};

        H2Auto beta_vs_p{std::string(L) + " Forward #beta vs p;p [GeV/c];#beta", 0, 10, 100, 0.7, 1.05, 100};
        H2Auto delta_t_vs_p{std::string(L) + " Forward #Deltat vs p;p [GeV/c];#Deltat [ns]", 0, 10, 100, -2, 2, 1000};
        H2Auto p_vs_theta{std::string(L) + " Forward p vs #theta", 0, 50, 200, 0, 10, 200};

        H2Auto chi2pid_vs_p{std::string(L) + " Forward #chi^{2}_{PID} vs p;p [GeV/c];#chi^{2}_{PID}", 0, 10, 100, -10, 10, 100};
        H2Auto vz_vs_theta{std::string(L) + " Forward v_{z} vs #theta;#theta [deg];v_{z} [cm]", 0, 45, 90, -40, 40, 100};
        // raw Vz vs phi and vs p, before any pion cut (for the Vz vs angle / momentum figures)
        H2Auto vz_vs_phi{std::string(L) + " Forward v_{z} vs #phi (pre-cut);#phi [deg];v_{z} [cm]", -180, 180, 180, -20, 5, 200};
        H2Auto vz_vs_p{std::string(L) + " Forward v_{z} vs p (pre-cut);p [GeV/c];v_{z} [cm]", 0, 8, 80, -20, 5, 200};
        H2Auto delta_t_vs_theta{std::string(L) + " Forward #Deltat vs #theta;#theta [deg];#Deltat [ns]", 0, 45, 90, -2, 2, 100};
        H2Auto delta_t_vs_p_precut{std::string(L) + " Forward #Deltat vs p (pre-cut);p [GeV/c];#Deltat [ns]", 0, 10, 100, -2, 2, 1000};

        H2Auto beta_diff_vs_p{std::string(L) + " Forward #Delta#beta vs p;p [GeV/c];#beta_{meas} - #beta_{exp}", 0, 10, 100, -0.1, 0.1, 200};
        H1Auto tof_mass2{std::string(L) + " Forward TOF m^{2};m^{2} [GeV^{2}];Events", -0.5, 1.5, 200};
        H1Auto tof_mass2_precut{std::string(L) + " Forward TOF m^{2} (pre-cut);m^{2} [GeV^{2}];Events", -0.5, 1.5, 200};
    };

    // Per-sector (S1..S6) forward histograms. Their ROOT names are built at
    // runtime, so they cannot be reflected; kept OUT of the register_fields()
    // structs and booked by hand in book_sector_histograms().
    struct ForwardSectorHistograms {
        std::array<std::unique_ptr<H1<>>, 6> momentum_sector = {};
        std::array<std::unique_ptr<H1<>>, 6> theta_sector = {};
        std::array<std::unique_ptr<H2<>>, 6> delta_t_vs_p_sector = {};
        std::array<std::unique_ptr<H2<>>, 6> delta_t_vs_p_precut_sector = {};
        // CD pions (booked under ".../Central/VzCells"): raw Vz, p, theta per phi cell, for the CD Vz correction fit.
        // Cell = (FD-like sector s = 1..6, i.e. the 60 deg phi slice centred at 0, 60, 120, 180, -120, -60 deg,
        //         10 deg phi bin i = 0..5 within it), the same cell layout as the FD pion correction.
        std::array<std::unique_ptr<H3<>>, 36> cd_vz_p_theta = {};
    };

    // Central-detector histograms (prefix "/Pion/Pi{Plus,Minus}/Central").
    template <PionSpecies Sp>
    struct CentralHistograms {
        static constexpr std::string_view L = pion_label<Sp>;

        H1Auto momentum{std::string(L) + " Central Momentum;Momentum [GeV/c];Counts", 0.0, 11.0, 100};
        H1Auto theta{std::string(L) + " Central #theta;#theta [deg];Counts", 0.0, 180.0, 180};
        H1Auto phi{std::string(L) + " Central #phi;#phi [deg];Counts", -180.0, 180.0, 360};
        H1Auto vz{std::string(L) + " Central v_{z};v_{z} [cm];Events", -40, 40, 200};
        H1Auto chi2pid{std::string(L) + " Central #chi^{2}_{PID};#chi^{2};Events", -30, 30, 600};
        H2Auto chi2pid_vs_p{std::string(L) + " Central #chi^{2}_{PID} vs p;p [GeV/c];#chi^{2}_{PID}", 0, 3, 60, -30, 30, 300};
        H1Auto momentum_fine{std::string(L) + " Central Momentum (fine);Momentum [GeV/c];Counts", 0.0, 3.0, 300};
        H1Auto beta{std::string(L) + " Central #beta;#beta;Events", 0.0, 1.2, 100};
        H1Auto delta_t{std::string(L) + " Central #Deltat;#Deltat [ns];Events", -2, 2, 200};
        H2Auto beta_vs_p{std::string(L) + " Central #beta vs p;p [GeV/c];#beta", 0, 10, 100, 0.0, 1.2, 100};
        H2Auto delta_t_vs_p{std::string(L) + " Central #Deltat vs p;p [GeV/c];#Deltat [ns]", 0, 10, 100, -2, 2, 1000};
        H2Auto p_vs_theta{std::string(L) + " Central p vs #theta;#theta [deg];p [GeV/c]", 0, 140, 200, 0, 5, 200};
        H2Auto vz_vs_theta{std::string(L) + " Central v_{z} vs #theta;#theta [deg];v_{z} [cm]", 0, 140, 140, -40, 40, 200};
        H2Auto vz_vs_phi{std::string(L) + " Central v_{z} vs #phi;#phi [deg];v_{z} [cm]", -180, 180, 180, -40, 40, 200};
        // raw Vz vs p, before any pion cut (for the Vz vs angle / momentum figures)
        H2Auto vz_vs_p{std::string(L) + " Central v_{z} vs p (pre-cut);p [GeV/c];v_{z} [cm]", 0, 3, 60, -20, 5, 200};
        // CD Vz with the CD pion correction (raw Vz where it is not loaded, e.g. LD2), before any pion cut
        H1Auto vz_corr{std::string(L) + " Central v_{z} with the CD pion correction (pre-cut);v_{z} corrected [cm];Events", -20, 5, 200};
        H2Auto vz_corr_vs_theta{std::string(L) + " Central v_{z} with the CD pion correction vs #theta (pre-cut);#theta [deg];v_{z} corrected [cm]", 0, 140, 140, -20, 5, 200};
        H2Auto vz_corr_vs_phi{std::string(L) + " Central v_{z} with the CD pion correction vs #phi (pre-cut);#phi [deg];v_{z} corrected [cm]", -180, 180, 180, -20, 5, 200};
        H2Auto vz_corr_vs_p{std::string(L) + " Central v_{z} with the CD pion correction vs p (pre-cut);p [GeV/c];v_{z} corrected [cm]", 0, 3, 60, -20, 5, 200};
        // Delta-Vz from the corrected vertices (electron correction, CD pion correction), as used by the CD Delta-Vz cut
        H1Auto delta_vz_corr{std::string(L) + " Central #Deltav_{z} corrected = v_{z}^{corr}(e^{-}) - v_{z}^{corr}(#pi);#Deltav_{z} [cm];Events", -20, 20, 400};
        H1Auto delta_vz_corr_vzcut{std::string(L) + " Central #Deltav_{z} corrected (e - #pi), after the v_{z} cut;#Deltav_{z} [cm];Events", -20, 20, 400};
        H1Auto delta_vz_corr_dvzcut{std::string(L) + " Central #Deltav_{z} corrected (e - #pi), after the v_{z} and #Deltav_{z} cuts;#Deltav_{z} [cm];Events", -20, 20, 400};
        H1Auto delta_vz{std::string(L) + " Central #Deltav_{z} = v_{z}(e^{-}) - v_{z}(#pi);#Deltav_{z} [cm];Events", -20, 20, 400};
        H1Auto delta_vz_up{std::string(L) + " Central #Deltav_{z} (e - #pi), #pi v_{z} < -5.5 cm;#Deltav_{z} [cm];Events", -20, 20, 400};
        H1Auto delta_vz_down{std::string(L) + " Central #Deltav_{z} (e - #pi), #pi v_{z} #geq -5.5 cm;#Deltav_{z} [cm];Events", -20, 20, 400};
        // Delta-Vz after the CD Vz cut (for the CD Delta-Vz windows); up / down split at pion Vz = -5.5 cm
        H1Auto delta_vz_vzcut{std::string(L) + " Central #Deltav_{z} (e - #pi), after the v_{z} cut;#Deltav_{z} [cm];Events", -20, 20, 400};
        H1Auto delta_vz_vzcut_up{std::string(L) + " Central #Deltav_{z} (e - #pi), after the v_{z} cut, #pi v_{z} < -5.5 cm;#Deltav_{z} [cm];Events", -20, 20, 400};
        H1Auto delta_vz_vzcut_down{std::string(L) + " Central #Deltav_{z} (e - #pi), after the v_{z} cut, #pi v_{z} #geq -5.5 cm;#Deltav_{z} [cm];Events", -20, 20, 400};
        H1Auto delta_vz_dvzcut{std::string(L) + " Central #Deltav_{z} (e - #pi), after the v_{z} and #Deltav_{z} cuts;#Deltav_{z} [cm];Events", -20, 20, 400};
        H1Auto cvt_phi12{std::string(L) + " Central #phi at CVT layer 12;#phi [deg];Events", 0, 360, 360};
        H1Auto cvt_phi12_after_cvt_fiducial{std::string(L) + " Central #phi at CVT layer 12 (after CVT fiducial);#phi [deg];Events", 0, 360, 360};
        H2Auto cvt_phi12_vs_p{std::string(L) + " Central #phi at CVT layer 12 vs p;#phi [deg];p [GeV/c]", 0, 360, 360, 0, 3, 60};
        H2Auto cvt_phi12_vs_pt{std::string(L) + " Central #phi at CVT layer 12 vs p_{T};#phi [deg];p_{T} [GeV/c]", 0, 360, 360, 0, 2, 100};
        H2Auto phi_vs_pt{std::string(L) + " Central #phi vs p_{T};#phi [deg];p_{T} [GeV/c]", -180, 180, 360, 0, 2, 100};
        // CVT track chi2/NDF vs REC::Traj edge per CVT layer, before the CVT fiducial cut (for the edge cut)
        H2Auto cvt_chi2ndf_vs_edge_l1{std::string(L) + " Central CVT #chi^{2}/NDF vs edge, layer 1;edge [cm];#chi^{2}/NDF", -2, 10, 120, 0, 50, 250};
        H2Auto cvt_chi2ndf_vs_edge_l3{std::string(L) + " Central CVT #chi^{2}/NDF vs edge, layer 3;edge [cm];#chi^{2}/NDF", -2, 10, 120, 0, 50, 250};
        H2Auto cvt_chi2ndf_vs_edge_l5{std::string(L) + " Central CVT #chi^{2}/NDF vs edge, layer 5;edge [cm];#chi^{2}/NDF", -2, 10, 120, 0, 50, 250};
        H2Auto cvt_chi2ndf_vs_edge_l7{std::string(L) + " Central CVT #chi^{2}/NDF vs edge, layer 7;edge [cm];#chi^{2}/NDF", -2, 10, 120, 0, 50, 250};
        H2Auto cvt_chi2ndf_vs_edge_l12{std::string(L) + " Central CVT #chi^{2}/NDF vs edge, layer 12;edge [cm];#chi^{2}/NDF", -2, 10, 120, 0, 50, 250};

        H1Auto momentum_postcut{std::string(L) + " Central Momentum (post-cut);Momentum [GeV/c];Counts", 0.0, 11.0, 100};
        H1Auto theta_postcut{std::string(L) + " Central #theta (post-cut);#theta [deg];Counts", 0.0, 180.0, 180};
        H1Auto phi_postcut{std::string(L) + " Central #phi (post-cut);#phi [deg];Counts", -180.0, 180.0, 360};
        H1Auto vz_postcut{std::string(L) + " Central v_{z} (post-cut);v_{z} [cm];Events", -40, 40, 200};
        H2Auto delta_t_vs_p_postcut{std::string(L) + " Central #Deltat vs p (post-cut);p [GeV/c];#Deltat [ns]", 0, 10, 100, -2, 2, 1000};
    };

    // N-1 histograms (prefix "/Pion/Pi{Plus,Minus}/Forward/NMinus1").
    template <PionSpecies Sp>
    struct NMinus1Histograms {
        static constexpr std::string_view L = pion_label<Sp>;

        H1Auto chi2pid{std::string(L) + " Forward #chi^{2}_{PID} (N-1);#chi^{2};Events", -10, 10, 200};
        H1Auto momentum{std::string(L) + " Forward Momentum (N-1);Momentum [GeV/c];Counts", 0.0, 11.0, 100};
        H1Auto vz{std::string(L) + " Forward v_{z} (N-1);v_{z} [cm];Events", -40, 40, 200};
        H2Auto delta_t_vs_p{std::string(L) + " Forward #Deltat vs p (N-1);p [GeV/c];#Deltat [ns]", 0, 10, 100, -2, 2, 200};
        H2Auto beta_vs_p{std::string(L) + " Forward #beta vs p (N-1);p [GeV/c];#beta", 0, 10, 100, 0.7, 1.05, 100};
    };

    ForwardHistograms<PionSpecies::Plus>   h_piplus_fwd;
    CentralHistograms<PionSpecies::Plus>   h_piplus_central;
    NMinus1Histograms<PionSpecies::Plus>   h_piplus_nm1;
    ForwardHistograms<PionSpecies::Minus>  h_piminus_fwd;
    CentralHistograms<PionSpecies::Minus>  h_piminus_central;
    NMinus1Histograms<PionSpecies::Minus>  h_piminus_nm1;
    ForwardSectorHistograms                h_piplus_sectors;
    ForwardSectorHistograms                h_piminus_sectors;

    /// Pass cand through the cutflow stages, incrementing counters and
    /// returning whether all enabled cuts pass. Expressed as a short-circuit
    /// chain of Cutflow::check (same names/order/predicates/flags as before:
    /// each stage counts only when reached and only when its cut passes).
    auto evaluate_cutflow(const PionCandidate& c, Cutflow& cf) const -> bool {
        cf.pass("All Pions");
        return cf.check("Detector Region", m_config.enable_detector_region_cut, [&] { return c.is_forward_detector || (c.is_central_detector && m_config.enable_central_pions); })
            && cf.check("Chi2 PID", m_config.enable_chi2pid_cut, [&] { return c.passes_chi2pid; })
            && cf.check("Momentum", m_config.enable_momentum_cut, [&] { return c.passes_momentum; })
            && cf.check("Delta-t", m_config.enable_delta_t_cut, [&] { return !(c.is_forward_detector || c.is_central_detector) || c.passes_delta_t; })
            && cf.check("DC Fiducial", m_config.enable_fiducial_cuts, [&] { return !c.is_forward_detector || c.passes_dc_fiducial; })
            && cf.check("CVT Fiducial", m_config.enable_cvt_fiducial, [&] { return !c.is_central_detector || c.passes_cvt_fiducial; })
            && cf.check("Vertex Z", m_config.enable_vz_cut, [&] { return c.passes_vz; })
            && cf.check("Delta Vz", m_config.enable_delta_vz_cut, [&] { return c.passes_delta_vz; });
    }

    /// Book the per-sector (S1..S6) forward histograms by hand: their ROOT names
    /// are built at runtime, so register_fields() cannot derive them.
    auto book_sector_histograms(ForwardSectorHistograms& h, const std::string& fwd, const std::string& label) -> void {
        auto* svc = m_hist.get();
        for (int sector = 1; sector <= 6; ++sector) {
            std::string sec_suffix = fmt::format("_S{}", sector);
            h.momentum_sector[sector - 1] = std::make_unique<H1<>>(mh::regular(0.0, 11.0, 100));
            svc->register_hist(fwd + "/momentum" + sec_suffix, std::string{fmt::format("{} Forward Momentum (Sector {})", label, sector)} + ";Momentum [GeV/c];Counts", *h.momentum_sector[sector - 1]);
            h.theta_sector[sector - 1] = std::make_unique<H1<>>(mh::regular(0.0, 180.0, 180));
            svc->register_hist(fwd + "/theta" + sec_suffix, std::string{fmt::format("{} Forward #theta (Sector {})", label, sector)} + ";#theta [deg];Counts", *h.theta_sector[sector - 1]);
            h.delta_t_vs_p_sector[sector - 1] = std::make_unique<H2<>>(mh::regular(0, 10, 100), mh::regular(-2, 2, 200));
            svc->register_hist(fwd + "/delta_t_vs_p" + sec_suffix, fmt::format("{} Forward #Deltat vs p (Sector {});p [GeV/c];#Deltat [ns]", label, sector), *h.delta_t_vs_p_sector[sector - 1]);
            h.delta_t_vs_p_precut_sector[sector - 1] = std::make_unique<H2<>>(mh::regular(0, 10, 100), mh::regular(-2, 2, 200));
            svc->register_hist(fwd + "/delta_t_vs_p_precut" + sec_suffix, fmt::format("{} Forward #Deltat vs p pre-cut (Sector {});p [GeV/c];#Deltat [ns]", label, sector), *h.delta_t_vs_p_precut_sector[sector - 1]);
        }
        // CD Vz correction input: Vz -13 to 0 cm (200 bins), p 0.2 to 3.0 GeV (0.4 GeV bins), theta 35 to 125 deg (2 deg bins)
        const std::string central = fwd.substr(0, fwd.rfind('/')) + "/Central/VzCells";
        for (int sector = 1; sector <= 6; ++sector) {
            for (int iphi = 0; iphi < 6; ++iphi) {
                auto& slot = h.cd_vz_p_theta[(sector - 1) * 6 + iphi];
                slot = std::make_unique<H3<>>(mh::regular(-13.0, 0.0, 200), mh::regular(0.2, 3.0, 7), mh::regular(35.0, 125.0, 45));
                svc->register_hist(central + fmt::format("/vz_p_theta_s{}_ph{}", sector, iphi),
                                   fmt::format("{} Central v_{{z}}, p, #theta (phi slice {}, phi bin {}, pre-cut);v_{{z}} [cm];p [GeV/c];#theta [deg]", label, sector, iphi),
                                   *slot);
            }
        }
    }

    /// CD pion phi cell, same layout as the FD pion Vz correction: slice s = 1..6 is the 60 deg phi range centred
    /// at 0, 60, 120, 180, -120, -60 deg; bin i = 0..5 is the 10 deg bin within it (local phi from -30 to 30 deg).
    static auto cd_phi_cell(double phi_deg) -> std::pair<int, int> {
        const int k = static_cast<int>(std::floor((phi_deg + 30.0) / 60.0));
        const int s = ((k % 6) + 6) % 6 + 1;
        constexpr std::array<double, 6> centre = {0.0, 60.0, 120.0, 180.0, -120.0, -60.0};
        const double local = std::fmod(phi_deg - centre[s - 1] + 540.0, 360.0) - 180.0;
        const int i = std::clamp(static_cast<int>(std::floor((local + 30.0) / 10.0)), 0, 5);
        return {s, i};
    }

    auto build_pion_candidates(const std::vector<Particle>& pions, double start_time, bool is_piplus, double electron_vz, double electron_vz_corr) -> std::vector<PionCandidate> {
        std::vector<PionCandidate> candidates;
        if (pions.empty()) return candidates;

        for (const auto& pion : pions) {
            if (is_piplus && pion.pdg() != PIDs::PIPLUS) continue;
            if (!is_piplus && pion.pdg() != PIDs::PIMINUS) continue;

            PionCandidate cand;
            cand.pion = pion;
            cand.p = pion.p();
            cand.theta = pion.theta();
            cand.phi = pion.phi();
            cand.vz = pion.vz();
            cand.vx = pion.vx();
            cand.vy = pion.vy();
            cand.chi2pid = pion.chi2pid();
            cand.beta = pion.beta();

            cand.is_forward_detector = CandidateUtils::is_forward_detector(pion.status());
            cand.is_central_detector = CandidateUtils::is_central_detector(pion.status());
            if (is_piplus) {
                if (cand.is_forward_detector) m_piplus_forward++;
                else if (cand.is_central_detector) m_piplus_central++;
                else m_piplus_other++;
            } else {
                if (cand.is_forward_detector) m_piminus_forward++;
                else if (cand.is_central_detector) m_piminus_central++;
                else m_piminus_other++;
            }

            if (cand.is_forward_detector) {
                ScintillatorBank scintillator = pion.scintillator();
                cand.sector = scintillator.sector;
                cand.tof_time = scintillator.time;
                cand.tof_path = scintillator.path;
                cand.has_ftof = scintillator.path > 0;  // false when there is no FTOF hit (path NaN)
            } else if (cand.is_central_detector) {
                // CTOF hit (NaN time/path when there is none, which leaves delta_t = 0)
                const CTOFBank ctof = read_CTOF_bank(*pion.event(), pion.index());
                cand.tof_time = ctof.time;
                cand.tof_path = ctof.path;
                cand.has_ctof = ctof.found && ctof.path > 0;
            }

            auto timing = CandidateUtils::compute_timing(cand.p, Constants::PIMASS, cand.beta, cand.tof_time, cand.tof_path, start_time);
            cand.beta_expected = timing.beta_expected;
            cand.delta_t = timing.delta_t;
            cand.tof_mass2 = timing.tof_mass2;
            cand.beta_diff = timing.beta_diff;

            auto calo = pion.calo();
            auto traj = pion.traj();

            cand.pcal_lv = calo.pcal_lv;
            cand.pcal_lw = calo.pcal_lw;
            if (cand.is_forward_detector && (std::isnan(cand.pcal_lv) || std::isnan(cand.pcal_lw))) {
                if (is_piplus) m_piplus_pcal_nan++;
                else m_piminus_pcal_nan++;
            }

            const Target foil = foil_target(cand.vz);
            cand.delta_vz = electron_vz - cand.vz;
            // CD pions: Vz with the CD pion correction (raw where it is not loaded); Delta-Vz from the corrected vertices
            cand.vz_corr = (cand.is_central_detector && m_vz_corrector)
                ? m_vz_corrector->corrected_vz_pion_cd(cand.vz, cand.p, cand.theta, cand.phi, is_piplus) : cand.vz;
            cand.delta_vz_corr = cand.is_central_detector ? electron_vz_corr - cand.vz_corr : cand.delta_vz;
            cand.passes_dc_fiducial = pass_dc_fiducial_cut(traj, is_piplus);
            cand.passes_cvt_fiducial = true;
            if (cand.is_central_detector) {
                const CVTTrajBank cvt = read_CVTTraj_bank(*pion.event(), pion.index());
                cand.passes_cvt_fiducial = pass_cvt_fiducial_cut(cvt, is_piplus);
                cand.cvt_phi12 = cvt_phi_layer12(cvt);
                cand.cvt_edge = {cvt.layer1_edge, cvt.layer3_edge, cvt.layer5_edge, cvt.layer7_edge, cvt.layer12_edge};
                for (const auto& trk : bankdefs::read_REC_Track_rows(*pion.event(), pion.index())) {
                    if (trk.detector != CVT) continue;
                    if (trk.NDF > 0) cand.cvt_chi2ndf = trk.chi2 / trk.NDF;
                    break;  // first CVT track of this particle
                }
            }
            cand.passes_chi2pid = pass_chi2pid_cut(cand.chi2pid, cand.is_central_detector);
            cand.passes_momentum = pass_momentum_cut(cand.p, cand.is_central_detector);
            cand.passes_vz = pass_vz_cut(cand, is_piplus);
            // Delta-Vz: CD |Delta-Vz| < 20 cm (as RG-A, FD and CD hadrons) on the corrected vertices (electron correction,
            // CD pion correction) and, on CxC / CuSn, electron and pion in the same foil (corrected Vz, split at -5.5 cm);
            // FD the common-note windows on raw vertices. Both false if electron_vz is NaN.
            const bool solid = (m_config.target == Target::CxC || m_config.target == Target::CuSn);
            const bool same_foil = !solid || ((electron_vz_corr < -5.5) == (cand.vz_corr < -5.5));
            cand.passes_delta_vz = cand.is_central_detector ? (std::abs(cand.delta_vz_corr) < 20.0 && same_foil)
                                                            : delta_vz_window(is_piplus, foil).contains(cand.delta_vz);
            // Delta-t: a pion with no TOF hit (FTOF in the FD, CTOF in the CD) is rejected.
            cand.passes_delta_t = cand.is_central_detector
                ? pass_cd_delta_t_cut(cand, is_piplus, m_config.delta_t_sigma)
                : (cand.has_ftof && pass_delta_t_cut(cand.p, cand.delta_t, is_piplus, m_config.delta_t_sigma, foil));

            candidates.push_back(std::move(cand));
        }

        return candidates;
    }

    // The π⁺ and π⁻ histogram structs are distinct template instantiations (so
    // each can carry its own species label as a compile-time title and stay a
    // PFR-walkable aggregate with no base class). The fill helpers are therefore
    // templated on the concrete struct types and dispatched by is_piplus.
    template <typename FwdH, typename CentralH>
    auto fill_pre_cut_histograms_impl(const std::vector<PionCandidate>& candidates, FwdH& fwd, CentralH& central, ForwardSectorHistograms& sec, bool is_piplus) -> void {
        for (const auto& cand : candidates) {
            if (cand.is_forward_detector) {
                fwd.momentum_precut.fill(cand.p);
                fwd.theta_precut.fill(cand.theta);
                fwd.phi_precut.fill(cand.phi);
                fwd.vz_precut.fill(cand.vz);
                fwd.chi2pid_precut.fill(cand.chi2pid);
                if (cand.delta_t != 0.0) fwd.delta_t_precut.fill(cand.delta_t);
                if (m_vz_corrector && cand.sector >= 1 && cand.sector <= 6) {
                    const double vzc = m_vz_corrector->corrected_vz_pion(cand.vz, cand.p, cand.theta, cand.phi, cand.sector, is_piplus);
                    fwd.vz_corr_precut.fill(vzc);
                    fwd.vz_corr_vs_sector.fill(static_cast<double>(cand.sector), vzc);
                    fwd.vz_corr_vs_theta.fill(cand.theta, vzc);
                    fwd.vz_corr_vs_phi.fill(cand.phi, vzc);
                    fwd.vz_corr_vs_p.fill(cand.p, vzc);
                }
                fwd.pcal_lv_precut.fill(cand.pcal_lv);
                fwd.pcal_lw_precut.fill(cand.pcal_lw);
                fwd.pcal_lw_vs_lv.fill(cand.pcal_lv, cand.pcal_lw);
                fwd.chi2pid_vs_p.fill(cand.p, cand.chi2pid);
                fwd.vz_vs_theta.fill(cand.theta, cand.vz);
                fwd.vz_vs_phi.fill(cand.phi, cand.vz);
                fwd.vz_vs_p.fill(cand.p, cand.vz);
                if (cand.delta_t != 0.0) fwd.delta_t_vs_theta.fill(cand.theta, cand.delta_t);
                if (cand.delta_t != 0.0) fwd.delta_t_vs_p_precut.fill(cand.p, cand.delta_t);
                if (cand.sector >= 1 && cand.sector <= 6) {
                    int idx = cand.sector - 1;
                    if (cand.delta_t != 0.0) sec.delta_t_vs_p_precut_sector[idx]->fill(cand.p, cand.delta_t);
                }

                fwd.beta_diff_vs_p.fill(cand.p, cand.beta_diff);
                fwd.tof_mass2_precut.fill(cand.tof_mass2);
            }

            if (cand.is_central_detector) {
                central.momentum.fill(cand.p);
                central.momentum_fine.fill(cand.p);
                central.chi2pid_vs_p.fill(cand.p, cand.chi2pid);
                central.vz_vs_phi.fill(cand.phi, cand.vz);
                const double pt = cand.p * std::sin(cand.theta * M_PI / 180.0);
                central.phi_vs_pt.fill(cand.phi, pt);
                central.theta.fill(cand.theta);
                central.phi.fill(cand.phi);
                central.vz.fill(cand.vz);
                central.chi2pid.fill(cand.chi2pid);
                central.beta.fill(cand.beta);
                if (cand.delta_t != 0.0) central.delta_t.fill(cand.delta_t);
                central.beta_vs_p.fill(cand.p, cand.beta);
                if (cand.delta_t != 0.0) central.delta_t_vs_p.fill(cand.p, cand.delta_t);
                central.p_vs_theta.fill(cand.theta, cand.p);
                central.vz_vs_theta.fill(cand.theta, cand.vz);
                central.vz_vs_p.fill(cand.p, cand.vz);
                {
                    const auto [s_cell, i_cell] = cd_phi_cell(cand.phi);
                    sec.cd_vz_p_theta[(s_cell - 1) * 6 + i_cell]->fill(cand.vz, cand.p, cand.theta);
                }
                central.vz_corr.fill(cand.vz_corr);
                central.vz_corr_vs_theta.fill(cand.theta, cand.vz_corr);
                central.vz_corr_vs_phi.fill(cand.phi, cand.vz_corr);
                central.vz_corr_vs_p.fill(cand.p, cand.vz_corr);
                if (!std::isnan(cand.delta_vz)) {
                    central.delta_vz.fill(cand.delta_vz);
                    (cand.vz < -5.5 ? central.delta_vz_up : central.delta_vz_down).fill(cand.delta_vz);
                    if (cand.passes_vz) {
                        central.delta_vz_vzcut.fill(cand.delta_vz);
                        (cand.vz < -5.5 ? central.delta_vz_vzcut_up : central.delta_vz_vzcut_down).fill(cand.delta_vz);
                        if (cand.passes_delta_vz) central.delta_vz_dvzcut.fill(cand.delta_vz);
                    }
                }
                if (!std::isnan(cand.delta_vz_corr)) {
                    central.delta_vz_corr.fill(cand.delta_vz_corr);
                    if (cand.passes_vz) {
                        central.delta_vz_corr_vzcut.fill(cand.delta_vz_corr);
                        if (cand.passes_delta_vz) central.delta_vz_corr_dvzcut.fill(cand.delta_vz_corr);
                    }
                }
                if (!std::isnan(cand.cvt_phi12)) {
                    central.cvt_phi12.fill(cand.cvt_phi12);
                    central.cvt_phi12_vs_p.fill(cand.cvt_phi12, cand.p);
                    central.cvt_phi12_vs_pt.fill(cand.cvt_phi12, pt);
                    if (cand.passes_cvt_fiducial) central.cvt_phi12_after_cvt_fiducial.fill(cand.cvt_phi12);
                }
                if (!std::isnan(cand.cvt_chi2ndf)) {
                    const std::array h_edge{&central.cvt_chi2ndf_vs_edge_l1, &central.cvt_chi2ndf_vs_edge_l3, &central.cvt_chi2ndf_vs_edge_l5, &central.cvt_chi2ndf_vs_edge_l7, &central.cvt_chi2ndf_vs_edge_l12};
                    for (std::size_t k = 0; k < cand.cvt_edge.size(); ++k)
                        if (!std::isnan(cand.cvt_edge[k])) h_edge[k]->fill(cand.cvt_edge[k], cand.cvt_chi2ndf);
                }
            }
        }
    }

    auto fill_pre_cut_histograms(const std::vector<PionCandidate>& candidates, bool is_piplus) -> void {
        if (is_piplus) fill_pre_cut_histograms_impl(candidates, h_piplus_fwd, h_piplus_central, h_piplus_sectors, true);
        else           fill_pre_cut_histograms_impl(candidates, h_piminus_fwd, h_piminus_central, h_piminus_sectors, false);
    }

    template <typename FwdH, typename CentralH>
    auto fill_post_cut_histograms_impl(const std::vector<PionCandidate>& candidates, FwdH& fwd, CentralH& central, ForwardSectorHistograms& sec) -> void {
        for (const auto& cand : candidates) {
            if (!cand.passes_all_cuts) continue;
            if (cand.is_central_detector) {
                central.momentum_postcut.fill(cand.p);
                central.theta_postcut.fill(cand.theta);
                central.phi_postcut.fill(cand.phi);
                central.vz_postcut.fill(cand.vz);
                if (cand.delta_t != 0.0) central.delta_t_vs_p_postcut.fill(cand.p, cand.delta_t);
                continue;
            }
            if (!cand.is_forward_detector) continue;
            fwd.momentum.fill(cand.p);
            fwd.theta.fill(cand.theta);
            fwd.phi.fill(cand.phi);
            fwd.vz.fill(cand.vz);
            fwd.chi2pid.fill(cand.chi2pid);
            fwd.beta.fill(cand.beta);
            fwd.beta_vs_p.fill(cand.p, cand.beta);
            if (cand.delta_t != 0.0) fwd.delta_t_vs_p.fill(cand.p, cand.delta_t);
            fwd.p_vs_theta.fill(cand.theta, cand.p);
            fwd.tof_mass2.fill(cand.tof_mass2);
            if (cand.sector >= 1 && cand.sector <= 6) {
                int idx = cand.sector - 1;
                sec.momentum_sector[idx]->fill(cand.p);
                sec.theta_sector[idx]->fill(cand.theta);
                if (cand.delta_t != 0.0) sec.delta_t_vs_p_sector[idx]->fill(cand.p, cand.delta_t);
            }
        }
    }

    auto fill_post_cut_histograms(const std::vector<PionCandidate>& candidates, bool is_piplus) -> void {
        if (is_piplus) fill_post_cut_histograms_impl(candidates, h_piplus_fwd, h_piplus_central, h_piplus_sectors);
        else           fill_post_cut_histograms_impl(candidates, h_piminus_fwd, h_piminus_central, h_piminus_sectors);
    }

    auto fill_ntuple(const std::vector<PionCandidate>& candidates, bool is_piplus) -> void {
        auto& ntuple = is_piplus ? m_ntuple_piplus : m_ntuple_piminus;
        for (const auto& cand : candidates) {
            if (!cand.passes_all_cuts) continue;
            ntuple.data().from(cand);
            ntuple.fill();  // self-gates when the writer is disabled
        }
    }

    auto passes_all_except_pion(const PionCandidate& c, int skip) const -> bool {
        bool pass_det = (skip == 0) || !m_config.enable_detector_region_cut || c.is_forward_detector || (c.is_central_detector && m_config.enable_central_pions);
        bool pass_fid = (skip == 1) || !m_config.enable_fiducial_cuts || !c.is_forward_detector || c.passes_dc_fiducial;
        bool pass_chi2 = (skip == 2) || !m_config.enable_chi2pid_cut || c.passes_chi2pid;
        bool pass_mom = (skip == 3) || !m_config.enable_momentum_cut || c.passes_momentum;
        bool pass_vz = (skip == 4) || !m_config.enable_vz_cut || c.passes_vz;
        bool pass_dt = (skip == 5) || !m_config.enable_delta_t_cut || !(c.is_forward_detector || c.is_central_detector) || c.passes_delta_t;
        bool pass_dvz = (skip == 6) || !m_config.enable_delta_vz_cut || c.passes_delta_vz;
        bool pass_cvt = (skip == 7) || !m_config.enable_cvt_fiducial || !c.is_central_detector || c.passes_cvt_fiducial;
        return pass_det && pass_fid && pass_chi2 && pass_mom && pass_vz && pass_dt && pass_dvz && pass_cvt;
    }

    template <typename NM1H>
    auto fill_nminus1_histograms_impl(const std::vector<PionCandidate>& candidates, NM1H& nm1) -> void {
        for (const auto& cand : candidates) {
            if (!cand.is_forward_detector) continue;
            if (passes_all_except_pion(cand, 2)) nm1.chi2pid.fill(cand.chi2pid);
            if (passes_all_except_pion(cand, 3)) nm1.momentum.fill(cand.p);
            if (passes_all_except_pion(cand, 4)) nm1.vz.fill(cand.vz);
            if (passes_all_except_pion(cand, 5)) {
                if (cand.delta_t != 0.0) nm1.delta_t_vs_p.fill(cand.p, cand.delta_t);
                nm1.beta_vs_p.fill(cand.p, cand.beta);
            }
        }
    }

    auto fill_nminus1_histograms(const std::vector<PionCandidate>& candidates, bool is_piplus) -> void {
        if (is_piplus) fill_nminus1_histograms_impl(candidates, h_piplus_nm1);
        else           fill_nminus1_histograms_impl(candidates, h_piminus_nm1);
    }

    auto collect_passing_particles(const std::vector<PionCandidate>& candidates) -> std::vector<Particle> {
        std::vector<Particle> selected;
        for (const auto& cand : candidates) {
            if (cand.passes_all_cuts) selected.push_back(cand.pion);
        }
        return selected;
    }

    auto collect_passing_cumulative(const std::vector<PionCandidate>& candidates, int max_step) const -> std::vector<Particle> {
        std::vector<Particle> selected;
        for (const auto& cand : candidates) {
            if (!cand.is_forward_detector) continue;
            if (max_step >= 1 && m_config.enable_fiducial_cuts && !cand.passes_dc_fiducial) continue;
            if (max_step >= 2 && m_config.enable_chi2pid_cut && !cand.passes_chi2pid) continue;
            if (max_step >= 3 && m_config.enable_momentum_cut && !cand.passes_momentum) continue;
            if (max_step >= 4 && m_config.enable_vz_cut && !cand.passes_vz) continue;
            if (max_step >= 5 && m_config.enable_delta_vz_cut && !cand.passes_delta_vz) continue;
            if (max_step >= 6 && m_config.enable_delta_t_cut && cand.is_forward_detector && !cand.passes_delta_t) continue;
            selected.push_back(cand.pion);
        }
        return selected;
    }

    static auto delta_t_mean(double p, double a, double b, double c) -> double {
        return a * p * p + b * p + c;
    }

    // σ(p) = sqrt(σ0² + (k/p)²) + c_σ·p — physically motivated timing-resolution model:
    // σ0 is the intrinsic detector resolution, (k/p) the multiple-scattering /
    // nuclear-interaction contribution that dominates at low momentum, and c_σ·p
    // a small linear high-p term.
    static auto delta_t_sigma(double p, double sigma0, double k, double c_sigma) -> double {
        const double inv_p = k / p;
        return std::sqrt(sigma0 * sigma0 + inv_p * inv_p) + c_sigma * p;
    }

    struct DeltaTCoefficients {
        std::array<double, 3> mean;   // (a_μ, b_μ, c_μ)
        std::array<double, 3> sigma;  // (σ0, k, c_σ)
    };

    struct VzCutRange {
        double min;
        double max;
        [[nodiscard]] auto contains(double vz) const -> bool { return vz >= min && vz <= max; }
    };

    /// Target whose per-target parameters apply to this pion. For the two-foil CuSn
    /// configuration the foil is chosen from the raw vertex (Cu upstream near -8 cm,
    /// Sn downstream near -3 cm; boundary at -5.5 cm). Every other target maps to itself.
    auto foil_target(double vz) const -> Target {
        if (m_config.target == Target::CuSn) return vz < -5.5 ? Target::Cu : Target::Sn;
        return m_config.target;
    }

    /// Delta-t centroid and resolution coefficients, per target and torus polarity:
    /// OB and IB values of the common note (Sec. 5.1).
    auto get_piplus_delta_t_coefficients(Target t) const -> DeltaTCoefficients {
        if (m_config.polarity == Polarity::Outbending) {
            switch (t) {
                case Target::CxC: return {{ 0.001103, -0.011081,  0.046219}, {0.075224, 0.054430, -0.000447}};
                case Target::Cu:  return {{ 0.001381, -0.013593,  0.049945}, {0.072581, 0.059173,  0.000113}};
                case Target::Sn:  return {{ 0.001150, -0.010677,  0.041478}, {0.076579, 0.050554, -0.000595}};
                default:          return {{ 0.000944, -0.010445,  0.046100}, {0.076738, 0.054354, -0.000929}};  // LD2
            }
        }
        switch (t) {
            case Target::CxC: return {{-0.001542,  0.009979, -0.054565}, {0.088016, 0.119062, -0.003361}};
            case Target::Cu:  return {{-0.001792,  0.011443, -0.052059}, {0.087525, 0.118368, -0.003076}};
            case Target::Sn:  return {{-0.001860,  0.012422, -0.059442}, {0.089254, 0.123236, -0.003298}};
            default:          return {{-0.001731,  0.011267, -0.054537}, {0.085218, 0.120109, -0.003085}};  // LD2
        }
    }

    auto get_piminus_delta_t_coefficients(Target t) const -> DeltaTCoefficients {
        if (m_config.polarity == Polarity::Outbending) {
            switch (t) {
                case Target::CxC: return {{-0.001866,  0.010890, -0.026872}, {0.078231, 0.118102, -0.000447}};
                case Target::Cu:  return {{-0.001433,  0.008117, -0.022846}, {0.076203, 0.117692,  0.000187}};
                case Target::Sn:  return {{-0.001777,  0.010759, -0.029889}, {0.075510, 0.120755,  0.000220}};
                default:          return {{-0.001640,  0.009816, -0.025958}, {0.080510, 0.118046, -0.001205}};  // LD2
            }
        }
        switch (t) {
            case Target::CxC: return {{ 0.000399, -0.006449,  0.004927}, {0.074921, 0.056532, -0.000445}};
            case Target::Cu:  return {{ 0.000546, -0.007970,  0.012212}, {0.078201, 0.054772, -0.001775}};
            case Target::Sn:  return {{ 0.001120, -0.010184,  0.008613}, {0.080358, 0.050856, -0.001380}};
            default:          return {{ 0.000405, -0.006009,  0.004971}, {0.076147, 0.054397, -0.001330}};  // LD2
        }
    }

    /// Delta-Vz = Vz(e-) - Vz(pi) window [cm]. A complete config override wins (all targets);
    /// otherwise the OB / IB mu +- 3 sigma windows of the common note (Sec. 5.3).
    auto delta_vz_window(bool is_piplus, Target t) const -> VzCutRange {
        const double lo = is_piplus ? m_config.delta_vz_piplus_min : m_config.delta_vz_piminus_min;
        const double hi = is_piplus ? m_config.delta_vz_piplus_max : m_config.delta_vz_piminus_max;
        if (!std::isnan(lo) && !std::isnan(hi)) return {lo, hi};
        if (m_config.polarity != Polarity::Outbending) {
            if (is_piplus) {
                switch (t) {
                    case Target::CxC: return {-2.26, 3.93};
                    case Target::Cu:  return {-2.40, 4.15};
                    case Target::Sn:  return {-2.38, 4.02};
                    default:          return {-2.71, 4.45};  // LD2
                }
            }
            switch (t) {
                case Target::CxC: return {-2.53, 2.77};
                case Target::Cu:  return {-2.69, 2.92};
                case Target::Sn:  return {-2.56, 2.81};
                default:          return {-2.77, 2.98};  // LD2
            }
        }
        if (is_piplus) {
            switch (t) {
                case Target::CxC: return {-3.98, 2.30};
                case Target::Cu:  return {-3.95, 2.26};
                case Target::Sn:  return {-3.93, 2.30};
                default:          return {-3.99, 2.29};  // LD2
            }
        }
        switch (t) {
            case Target::CxC: return {-3.81, 4.19};
            case Target::Cu:  return {-3.82, 4.21};
            case Target::Sn:  return {-3.60, 3.94};
            default:          return {-3.85, 4.21};  // LD2
        }
    }


    /// Vz cut on the raw vertex, for tracks that do not go through the VzCorrectorService (CD pions,
    /// or FD pions when the service is absent). LD2 (and any other target): [-15, 5] cm. CxC / CuSn:
    /// inside either foil window of the FD pion Voigt windows (mu +- 3 sigma_eff, common note Sec. 5.2)
    /// for this species and polarity; Cu: upstream window only; Sn: downstream window only.
    auto pass_raw_vz_cut(double vz, bool is_piplus) const -> bool {
        const Target t = m_config.target;
        if (t != Target::CxC && t != Target::CuSn && t != Target::Cu && t != Target::Sn) return VzCutRange{-15.0, 5.0}.contains(vz);
        const auto w = VzCorrectorService::pion_voigt_window(t, m_config.polarity, is_piplus);
        constexpr double n_sigma = 3.0;
        const bool in_up   = std::abs(vz - w.mu_hi) < n_sigma * w.sigma_hi;  // hi = upstream (Cu / C1)
        const bool in_down = std::abs(vz - w.mu_lo) < n_sigma * w.sigma_lo;  // lo = downstream (Sn / C2)
        if (t == Target::Cu) return in_up;
        if (t == Target::Sn) return in_down;
        return in_up || in_down;
    }

    /// DC fiducial threshold [cm] for region 1, 2 or 3: the config value if set, else the common-note value
    /// (Sec. 5.4) for this charge and polarity.
    auto dc_threshold(bool is_piplus, int region) const -> double {
        const double cfg[2][3] = {{m_config.dc_piminus_r1_min, m_config.dc_piminus_r2_min, m_config.dc_piminus_r3_min},
                                  {m_config.dc_piplus_r1_min,  m_config.dc_piplus_r2_min,  m_config.dc_piplus_r3_min}};
        const double v = cfg[is_piplus ? 1 : 0][region - 1];
        if (!std::isnan(v)) return v;
        static constexpr double ob_piminus[3] = {2.125, 3.625, 9.625};
        static constexpr double ob_piplus[3]  = {3.75,  3.88,  5.54};
        static constexpr double ib_piminus[3] = {3.62,  4.62,  6.12};
        static constexpr double ib_piplus[3]  = {3.875, 4.375, 2.625};
        const bool ob = (m_config.polarity == Polarity::Outbending);
        const double* t = ob ? (is_piplus ? ob_piplus : ob_piminus) : (is_piplus ? ib_piplus : ib_piminus);
        return t[region - 1];
    }

    auto pass_dc_fiducial_cut(const DCTrajBank& traj, bool is_piplus) const -> bool {
        return traj.region1_edge > dc_threshold(is_piplus, 1) && traj.region2_edge > dc_threshold(is_piplus, 2)
            && traj.region3_edge > dc_threshold(is_piplus, 3);
    }

    /// Q2 as computed in RGDSidisWagon: q = k - k', Q2 = -q^2, with k = (0, 0, E, E), E = train_beam_energy,
    /// and k' = (px, py, pz, sqrt(p^2 + m_e^2)) from REC::Particle (no corrections), m_e = 0.000511 GeV.
    auto train_q2(const Particle& e) const -> double {
        constexpr double m_e = 0.000511;
        const double E = m_config.train_beam_energy;
        const double ee = std::sqrt(e.px() * e.px() + e.py() * e.py() + e.pz() * e.pz() + m_e * m_e);
        const double qx = -e.px(), qy = -e.py(), qz = E - e.pz(), qe = E - ee;
        return -(qe * qe - qx * qx - qy * qy - qz * qz);
    }

    /// phi = atan2(y, x) of the CVT layer-12 trajectory point, in [0, 360) deg; NaN if there is none.
    static auto cvt_phi_layer12(const CVTTrajBank& traj) -> double {
        if (!(traj.layers_found & (1u << 12))) return std::numeric_limits<double>::quiet_NaN();
        double phi = std::atan2(traj.layer12_y, traj.layer12_x) * (180.0 / M_PI);
        if (phi < 0) phi += 360.0;
        return phi;
    }

    /// CVT fiducial cut for CD pions. Edge: as Iguana clas12::rga::FiducialFilterPass2 (values from its
    /// Config.yaml): edge > 0 in CVT layers 1, 3, 5, 7, 12, a layer with no trajectory point passes.
    /// Phi: at layer 12, phi = atan2(y, x) in [0, 360) deg must be outside the open intervals of the pion's
    /// charge. These replace the RG-A gaps (25, 40), (143, 158), (265, 280): they are the dips in phi at layer 12
    /// of CD pions before any pion cut in the RG-D SIDIS-train runs (cd_check/cvt_dip_figs.py, all p, half-depth
    /// range), as the union over LD2, CxC, CuSn x OB, IB, rounded outward to 0.1 deg; OB with 3 runs per target
    /// (v5.17). pi+ 121.8-131.7 found in 4 of the 6 configurations (not OB LD2, IB CuSn), pi+ 266.8-286.6 in 5
    /// (not IB CuSn).
    static auto pass_cvt_fiducial_cut(const CVTTrajBank& traj, bool is_piplus) -> bool {
        constexpr double edge_min = 0.0;
        const std::array<std::pair<int, float>, 5> edges = {{{1, traj.layer1_edge}, {3, traj.layer3_edge}, {5, traj.layer5_edge}, {7, traj.layer7_edge}, {12, traj.layer12_edge}}};
        for (const auto& [layer, edge] : edges) {
            if (!(traj.layers_found & (1u << layer))) continue;  // layer missing: pass
            if (!(edge > edge_min)) return false;
        }
        if (traj.layers_found & (1u << 12)) {
            static constexpr std::array<std::pair<double, double>, 3> phi_windows_piminus = {{{11.2, 28.4}, {135.0, 151.8}, {258.5, 271.7}}};
            static constexpr std::array<std::pair<double, double>, 4> phi_windows_piplus = {{{26.7, 38.9}, {121.8, 131.7}, {150.0, 165.3}, {266.8, 286.6}}};
            const double phi = cvt_phi_layer12(traj);
            const auto in_window = [phi](const auto& windows) {
                for (const auto& [lo, hi] : windows) {
                    if (phi > lo && phi < hi) return true;
                }
                return false;
            };
            if (is_piplus ? in_window(phi_windows_piplus) : in_window(phi_windows_piminus)) return false;
        }
        return true;
    }

    /// CD value if set, else the FD value.
    static auto cd_value(double cd, double fd) -> double { return std::isnan(cd) ? fd : cd; }

    auto pass_chi2pid_cut(double chi2pid, bool is_central) const -> bool {
        const double lo = is_central ? cd_value(m_config.cd_chi2pid_min, m_config.chi2pid_min) : m_config.chi2pid_min;
        const double hi = is_central ? cd_value(m_config.cd_chi2pid_max, m_config.chi2pid_max) : m_config.chi2pid_max;
        return lo < chi2pid && chi2pid < hi;
    }

    auto pass_momentum_cut(double p, bool is_central) const -> bool {
        const double lo = is_central ? cd_value(m_config.cd_momentum_min, m_config.momentum_min) : m_config.momentum_min;
        const double hi = is_central ? cd_value(m_config.cd_momentum_max, m_config.momentum_max) : m_config.momentum_max;
        return p > lo && p < hi;
    }

    auto pass_vz_cut(const PionCandidate& cand, bool is_piplus) const -> bool {
        // Forward-detector tracks with a valid sector go through the
        // per-event pion Vz correction and the pion windows (or the
        // legacy LD2 window when the corrector is configured for LD2).
        if (cand.is_forward_detector && cand.sector >= 1 && cand.sector <= 6 && m_vz_corrector) {
            return m_vz_corrector->pass_vz_cut_pion(cand.vz, cand.p, cand.theta, cand.phi, cand.sector, is_piplus);
        }
        // Central pions with the CD pion correction loaded: corrected Vz with the pion windows.
        if (cand.is_central_detector && m_vz_corrector && m_vz_corrector->cd_pion_loaded(is_piplus)) {
            return m_vz_corrector->pass_vz_cut_pion_cd(cand.vz, cand.p, cand.theta, cand.phi, is_piplus);
        }
        // Otherwise (LD2, no CD correction, unknown region): raw Vz with the FD pion windows (pass_raw_vz_cut).
        return pass_raw_vz_cut(cand.vz, is_piplus);
    }

    auto pass_delta_t_cut(const double p, const double delta_t, bool is_piplus, double n_sigma, Target foil) const -> bool {
        auto coeffs = is_piplus ? get_piplus_delta_t_coefficients(foil) : get_piminus_delta_t_coefficients(foil);
        double mean  = delta_t_mean (p, coeffs.mean[0],  coeffs.mean[1],  coeffs.mean[2]);
        double sigma = delta_t_sigma(p, coeffs.sigma[0], coeffs.sigma[1], coeffs.sigma[2]);
        double cut_low  = mean - n_sigma * sigma;
        double cut_high = mean + n_sigma * sigma;
        return cut_low < delta_t && delta_t < cut_high;
    }


    /// CD Delta-t (CTOF) coefficients per species, target and polarity: Eqs. 11/12 of the common note fitted to
    /// CD pions before any pion cut in the RG-D SIDIS-train runs, 0.2 < p < 2.5 GeV (cd_check/cd_dt_figs.py,
    /// cd_dt_params.csv, per-bin fit range mu +- 1.5 sigma). OB sets from 3 runs per target (v5.17), IB sets unchanged.
    /// One CuSn set for both foils. Target Cu or Sn alone uses the CuSn set.
    struct CDDeltaT {
        DeltaTCoefficients c;
        double p_freeze;  ///< above this p, mu and sigma are taken at p_freeze
    };
    auto get_cd_delta_t(bool is_piplus) const -> CDDeltaT {
        const bool ob = (m_config.polarity == Polarity::Outbending);
        const Target t = m_config.target;
        const bool ld2 = (t == Target::LD2), cxc = (t == Target::CxC);  // else CuSn set
        if (ob) {
            if (is_piplus) {
                if (ld2) return {{{ 0.008076, -0.074198,  0.054853}, { 0.099575,  0.037766, -0.015690}}, 2.5};
                if (cxc) return {{{ 0.013261, -0.080597,  0.057282}, { 0.099960,  0.040303, -0.018553}}, 2.5};
                return          {{{ 0.015687, -0.087135,  0.055221}, { 0.087076,  0.044969, -0.009080}}, 2.5};
            }
            if (ld2) return {{{ 0.001972, -0.058507,  0.041105}, { 0.124426,  0.023234, -0.033814}}, 2.5};
            if (cxc) return {{{ 0.008059, -0.065956,  0.043258}, { 0.124129,  0.024537, -0.035400}}, 2.5};
            return          {{{ 0.005213, -0.060948,  0.034102}, { 0.125338,  0.024732, -0.037068}}, 2.5};
        }
        if (is_piplus) {
            if (ld2) return {{{ 0.005618, -0.061334,  0.015798}, {0.099199, 0.032707, -0.020142}}, 2.5};
            if (cxc) return {{{ 0.028783, -0.110341,  0.038808}, {0.107214, 0.044962, -0.025687}}, 2.5};
            return          {{{ 0.027916, -0.127374,  0.051609}, {0.000360, 0.063691,  0.029629}}, 2.5};
        }
        if (ld2) return {{{-0.000441, -0.047268,  0.005417}, {0.118532, 0.020039, -0.034641}}, 2.5};
        if (cxc) return {{{ 0.000893, -0.051579,  0.004782}, {0.149283, 0.024102, -0.062933}}, 2.0};  // sigma(p) <= 0 from 2.38 GeV
        return          {{{ 0.008150, -0.073567,  0.010076}, {0.104364, 0.044104, -0.010893}}, 2.5};
    }

    /// CD Delta-t cut: mu(p) +- n_sigma sigma(p) with p frozen at p_freeze above it (2.5 GeV; 2.0 GeV for IB CxC pi-).
    /// A CD pion without a CTOF hit is rejected.
    auto pass_cd_delta_t_cut(const PionCandidate& cand, bool is_piplus, double n_sigma) const -> bool {
        if (!cand.has_ctof) return false;
        const auto cd = get_cd_delta_t(is_piplus);
        const double p = std::min(cand.p, cd.p_freeze);
        const double mean  = delta_t_mean (p, cd.c.mean[0],  cd.c.mean[1],  cd.c.mean[2]);
        const double sigma = delta_t_sigma(p, cd.c.sigma[0], cd.c.sigma[1], cd.c.sigma[2]);
        return mean - n_sigma * sigma < cand.delta_t && cand.delta_t < mean + n_sigma * sigma;
    }

    static auto format_sigma_label(double sigma) -> std::string { return fmt::format("sigma_{:.1f}", sigma); }
    static auto format_sigma_key(const std::string& base, double sigma) -> std::string { return fmt::format("{}_{}", base, format_sigma_label(sigma)); }

    auto collect_passing_with_sigma(const std::vector<PionCandidate>& candidates, bool is_piplus, double n_sigma) -> std::vector<Particle> {
        std::vector<Particle> selected;
        for (const auto& cand : candidates) {
            bool scan_passes_delta_t = cand.is_central_detector ? pass_cd_delta_t_cut(cand, is_piplus, n_sigma)
                                                                : (cand.has_ftof && pass_delta_t_cut(cand.p, cand.delta_t, is_piplus, n_sigma, foil_target(cand.vz)));
            bool passes_detector_region = !m_config.enable_detector_region_cut || cand.is_forward_detector || (cand.is_central_detector && m_config.enable_central_pions);
            bool passes_fiducial = !m_config.enable_fiducial_cuts || !cand.is_forward_detector || cand.passes_dc_fiducial;
            bool passes_cvt_fiducial = !m_config.enable_cvt_fiducial || !cand.is_central_detector || cand.passes_cvt_fiducial;
            bool passes_timing = !m_config.enable_delta_t_cut || ((cand.is_forward_detector || cand.is_central_detector) ? scan_passes_delta_t : true);
            bool passes_all = passes_detector_region && passes_fiducial && passes_cvt_fiducial && (!m_config.enable_chi2pid_cut || cand.passes_chi2pid) && (!m_config.enable_momentum_cut || cand.passes_momentum) && (!m_config.enable_vz_cut || cand.passes_vz) && (!m_config.enable_delta_vz_cut || cand.passes_delta_vz) && passes_timing;
            if (passes_all) selected.push_back(cand.pion);
        }
        return selected;
    }
};

}  // namespace algorithms

REFL_AUTO(type(algorithms::PionSelectionAlg), field(m_hist), field(m_vz_corrector))
