// B1 recording lab: named ntuple/column IDs, event vector buffers, and checked ROOT I/O.
#ifndef B1Analysis_h
#define B1Analysis_h 1

#include "G4Exception.hh"
#include "G4RootAnalysisManager.hh"

#include <vector>

namespace B1Analysis {
  using Manager = G4RootAnalysisManager;

  enum Table : G4int {
    Events = 0,
    Steps  = 1
  };

  // Scalar columns of `events` (followed by bound std::vector branches).
  enum EventCol : G4int {
    kEvRunId = 0,
    kEvEventId,
    kEvNSteps,
    kEvEdepMeV
  };

  // Columns of `steps` (one row per step whose PreStepPoint is inside Shape2).
  enum StepCol : G4int {
    kStRunId = 0,
    kStEventId,
    kStTrackId,
    kStParentId,
    kStStepNo,
    kStPdg,
    kStPreXmm,
    kStPreYmm,
    kStPreZmm,
    kStPostXmm,
    kStPostYmm,
    kStPostZmm,
    kStPreTns,
    kStPreKeMeV,
    kStPostKeMeV,
    kStEdepMeV,
    kStPreStatus,
    kStPostStatus,
    kStProcess,
    kStCreator
  };

  // Bound to `events` vector branches; cleared at the start of every event.
  struct EventStepVectors {
    std::vector<int>    track_id;
    std::vector<int>    parent_id;
    std::vector<int>    pdg;
    std::vector<double> pre_x_mm;
    std::vector<double> pre_y_mm;
    std::vector<double> pre_z_mm;
    std::vector<double> pre_t_ns;
    std::vector<double> edep_MeV;

    void Clear()
    {
      track_id.clear();
      parent_id.clear();
      pdg.clear();
      pre_x_mm.clear();
      pre_y_mm.clear();
      pre_z_mm.clear();
      pre_t_ns.clear();
      edep_MeV.clear();
    }
  };

  inline void Check(G4bool ok, const char* operation)
  {
    if (!ok) G4Exception("B1Analysis", "B1IO001", FatalException, operation);
  }
}

#endif
