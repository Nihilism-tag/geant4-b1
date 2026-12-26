// B1 recording lab: common ntuple IDs and a checked ROOT backend.
#ifndef B1Analysis_h
#define B1Analysis_h 1

#include "G4RootAnalysisManager.hh"
#include "G4Exception.hh"

namespace B1Analysis {
  enum Table { Events = 0, Steps = 1 };
  using Manager = G4RootAnalysisManager;

  inline void Check(G4bool ok, const char* operation)
  {
    if (!ok) G4Exception("B1Analysis", "B1IO001", FatalException, operation);
  }
}

#endif
