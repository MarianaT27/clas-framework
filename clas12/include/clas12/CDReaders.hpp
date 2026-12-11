#pragma once

// Central Detector (CD) readers for REC::Scintillator (CTOF) and REC::Traj (CVT).
//
// Hand-written, not generated: scripts/gen_bankdefs.py allows one physics view per
// bank, and REC::Scintillator / REC::Traj already have their FD views (FTOF and DC)
// in clas12/bankdefs/generated_readers.hpp.

#include <cmath>
#include <limits>

#include <clas12/Detectors.hpp>
#include <clas12/bankdefs/REC_Scintillator.hpp>
#include <clas12/bankdefs/REC_Traj.hpp>
#include <clas12/framework/core/Event.hpp>

/// CTOF hit of one particle: the first REC::Scintillator row with detector == CTOF.
struct CTOFBank {
    bool  found = false;
    int   component = 0;
    float energy = std::numeric_limits<float>::quiet_NaN();
    float time = std::numeric_limits<float>::quiet_NaN();
    float path = std::numeric_limits<float>::quiet_NaN();
};

inline auto read_CTOF_bank(framework::Event& event, int pindex) -> CTOFBank {
    CTOFBank result;
    event.for_rows_with_pindex<bankdefs::REC_Scintillator>(pindex, [&](auto r) {
        if (result.found || r.detector() != CTOF) return;
        result.found = true;
        result.component = r.component();
        result.energy = r.energy();
        result.time = r.time();
        result.path = r.path();
    });
    return result;
}

/// CVT trajectory of one particle at the layers used by the RG-A pass-2 fiducial cut
/// (Iguana clas12::rga::FiducialFilterPass2): edge at layers 1, 3, 5, 7, 12, and the
/// position at layer 12. `layers_found` has bit L set when layer L has a REC::Traj row.
struct CVTTrajBank {
    unsigned layers_found = 0;
    float layer1_edge = std::numeric_limits<float>::quiet_NaN();
    float layer3_edge = std::numeric_limits<float>::quiet_NaN();
    float layer5_edge = std::numeric_limits<float>::quiet_NaN();
    float layer7_edge = std::numeric_limits<float>::quiet_NaN();
    float layer12_edge = std::numeric_limits<float>::quiet_NaN();
    float layer12_x = std::numeric_limits<float>::quiet_NaN();
    float layer12_y = std::numeric_limits<float>::quiet_NaN();
    float layer12_z = std::numeric_limits<float>::quiet_NaN();
};

inline auto read_CVTTraj_bank(framework::Event& event, int pindex) -> CVTTrajBank {
    CVTTrajBank result;
    event.for_rows_with_pindex<bankdefs::REC_Traj>(pindex, [&](auto r) {
        if (r.detector() != CVT) return;
        if (r.layer() >= 1 && r.layer() <= 12) result.layers_found |= (1u << r.layer());
        switch (r.layer()) {
            case CVT1: result.layer1_edge = r.edge(); break;
            case CVT3: result.layer3_edge = r.edge(); break;
            case CVT5: result.layer5_edge = r.edge(); break;
            case CVT7: result.layer7_edge = r.edge(); break;
            case CVT12:
                result.layer12_edge = r.edge();
                result.layer12_x = r.x();
                result.layer12_y = r.y();
                result.layer12_z = r.z();
                break;
            default: break;
        }
    });
    return result;
}
