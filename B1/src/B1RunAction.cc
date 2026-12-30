//
// ********************************************************************
// * License and Disclaimer                                           *
// *                                                                  *
// * The  Geant4 software  is  copyright of the Copyright Holders  of *
// * the Geant4 Collaboration.  It is provided  under  the terms  and *
// * conditions of the Geant4 Software License,  included in the file *
// * LICENSE and available at  http://cern.ch/geant4/license .  These *
// * include a list of copyright holders.                             *
// *                                                                  *
// * Neither the authors of this software system, nor their employing *
// * institutes,nor the agencies providing financial support for this *
// * work  make  any representation or  warranty, express or implied, *
// * regarding  this  software system or assume any liability for its *
// * use.  Please see the license in the file  LICENSE  and URL above *
// * for the full disclaimer and the limitation of liability.         *
// *                                                                  *
// * This  code  implementation is the result of  the  scientific and *
// * technical work of the GEANT4 collaboration.                      *
// * By using,  copying,  modifying or  distributing the software (or *
// * any work based  on the software)  you  agree  to acknowledge its *
// * use  in  resulting  scientific  publications,  and indicate your *
// * acceptance of all terms of the Geant4 Software license.          *
// ********************************************************************
//
//
/// \file B1RunAction.cc
/// \brief Implementation of the B1RunAction class

#include "B1RunAction.hh"
#include "B1Analysis.hh"
#include "G4Version.hh"
#include <string>
#include "B1PrimaryGeneratorAction.hh"
#include "B1DetectorConstruction.hh"
// #include "B1Run.hh"

#include "G4RunManager.hh"
#include "G4Run.hh"
#include "G4AccumulableManager.hh"
#include "G4LogicalVolumeStore.hh"
#include "G4LogicalVolume.hh"
#include "G4UnitsTable.hh"
#include "G4SystemOfUnits.hh"

//....oooOO0OOooo........oooOO0OOooo........oooOO0OOooo........oooOO0OOooo......

B1RunAction::B1RunAction()
: G4UserRunAction(),
  fEdep(0.),
  fEdep2(0.)
{ 
  // add new units for dose
  // 
  const G4double milligray = 1.e-3*gray;
  const G4double microgray = 1.e-6*gray;
  const G4double nanogray  = 1.e-9*gray;  
  const G4double picogray  = 1.e-12*gray;
   
  new G4UnitDefinition("milligray", "milliGy" , "Dose", milligray);
  new G4UnitDefinition("microgray", "microGy" , "Dose", microgray);
  new G4UnitDefinition("nanogray" , "nanoGy"  , "Dose", nanogray);
  new G4UnitDefinition("picogray" , "picoGy"  , "Dose", picogray); 

  // Register accumulable to the accumulable manager
  G4AccumulableManager* accumulableManager = G4AccumulableManager::Instance();
  accumulableManager->RegisterAccumulable(fEdep);
  accumulableManager->RegisterAccumulable(fEdep2);

  // B1 recording lab: book once; column IDs are checked against B1Analysis enums.
  auto* out = B1Analysis::Manager::Instance();
  B1Analysis::Check(out->CreateNtuple("events", "One row per event (scalars + step vectors)") == B1Analysis::Events,
                    "Cannot create events ntuple");
  B1Analysis::Check(out->CreateNtupleIColumn("run_id") == B1Analysis::kEvRunId, "run_id col");
  B1Analysis::Check(out->CreateNtupleIColumn("event_id") == B1Analysis::kEvEventId, "event_id col");
  B1Analysis::Check(out->CreateNtupleIColumn("n_steps") == B1Analysis::kEvNSteps, "n_steps col");
  B1Analysis::Check(out->CreateNtupleDColumn("edep_MeV") == B1Analysis::kEvEdepMeV, "edep_MeV col");
  // Vector branches: filled by pushing to fStepBuf, flushed automatically on AddNtupleRow(Events).
  out->CreateNtupleIColumn("step_track_id", fStepBuf.track_id);
  out->CreateNtupleIColumn("step_parent_id", fStepBuf.parent_id);
  out->CreateNtupleIColumn("step_pdg", fStepBuf.pdg);
  out->CreateNtupleDColumn("step_pre_x_mm", fStepBuf.pre_x_mm);
  out->CreateNtupleDColumn("step_pre_y_mm", fStepBuf.pre_y_mm);
  out->CreateNtupleDColumn("step_pre_z_mm", fStepBuf.pre_z_mm);
  out->CreateNtupleDColumn("step_pre_t_ns", fStepBuf.pre_t_ns);
  out->CreateNtupleDColumn("step_edep_MeV", fStepBuf.edep_MeV);
  out->FinishNtuple();

  B1Analysis::Check(out->CreateNtuple("steps", "All steps with PreStepPoint inside Shape2") == B1Analysis::Steps,
                    "Cannot create steps ntuple");
  B1Analysis::Check(out->CreateNtupleIColumn("run_id") == B1Analysis::kStRunId, "st run_id col");
  B1Analysis::Check(out->CreateNtupleIColumn("event_id") == B1Analysis::kStEventId, "st event_id col");
  B1Analysis::Check(out->CreateNtupleIColumn("track_id") == B1Analysis::kStTrackId, "st track_id col");
  B1Analysis::Check(out->CreateNtupleIColumn("parent_id") == B1Analysis::kStParentId, "st parent_id col");
  B1Analysis::Check(out->CreateNtupleIColumn("step_no") == B1Analysis::kStStepNo, "st step_no col");
  B1Analysis::Check(out->CreateNtupleIColumn("pdg") == B1Analysis::kStPdg, "st pdg col");
  B1Analysis::Check(out->CreateNtupleDColumn("pre_x_mm") == B1Analysis::kStPreXmm, "st pre_x col");
  B1Analysis::Check(out->CreateNtupleDColumn("pre_y_mm") == B1Analysis::kStPreYmm, "st pre_y col");
  B1Analysis::Check(out->CreateNtupleDColumn("pre_z_mm") == B1Analysis::kStPreZmm, "st pre_z col");
  B1Analysis::Check(out->CreateNtupleDColumn("post_x_mm") == B1Analysis::kStPostXmm, "st post_x col");
  B1Analysis::Check(out->CreateNtupleDColumn("post_y_mm") == B1Analysis::kStPostYmm, "st post_y col");
  B1Analysis::Check(out->CreateNtupleDColumn("post_z_mm") == B1Analysis::kStPostZmm, "st post_z col");
  B1Analysis::Check(out->CreateNtupleDColumn("pre_t_ns") == B1Analysis::kStPreTns, "st pre_t col");
  B1Analysis::Check(out->CreateNtupleDColumn("pre_ke_MeV") == B1Analysis::kStPreKeMeV, "st pre_ke col");
  B1Analysis::Check(out->CreateNtupleDColumn("post_ke_MeV") == B1Analysis::kStPostKeMeV, "st post_ke col");
  B1Analysis::Check(out->CreateNtupleDColumn("edep_MeV") == B1Analysis::kStEdepMeV, "st edep col");
  B1Analysis::Check(out->CreateNtupleIColumn("pre_status") == B1Analysis::kStPreStatus, "st pre_status col");
  B1Analysis::Check(out->CreateNtupleIColumn("post_status") == B1Analysis::kStPostStatus, "st post_status col");
  B1Analysis::Check(out->CreateNtupleSColumn("process") == B1Analysis::kStProcess, "st process col");
  B1Analysis::Check(out->CreateNtupleSColumn("creator") == B1Analysis::kStCreator, "st creator col");
  out->FinishNtuple();
}

//....oooOO0OOooo........oooOO0OOooo........oooOO0OOooo........oooOO0OOooo......

B1RunAction::~B1RunAction()
{
#if G4VERSION_NUMBER < 1100
  delete B1Analysis::Manager::Instance();
#endif
}

//....oooOO0OOooo........oooOO0OOooo........oooOO0OOooo........oooOO0OOooo......

void B1RunAction::BeginOfRunAction(const G4Run* run)
{
  const G4String name = "b1_run" + std::to_string(run->GetRunID()) + ".root";
  B1Analysis::Check(B1Analysis::Manager::Instance()->OpenFile(name), "OpenFile failed");

  // inform the runManager to save random number seed
  G4RunManager::GetRunManager()->SetRandomNumberStore(false);

  // reset accumulables to their initial values
  G4AccumulableManager* accumulableManager = G4AccumulableManager::Instance();
  accumulableManager->Reset();

}

//....oooOO0OOooo........oooOO0OOooo........oooOO0OOooo........oooOO0OOooo......

void B1RunAction::EndOfRunAction(const G4Run* run)
{
  // Also close on workers that happened to process no events.
  auto* out = B1Analysis::Manager::Instance();
  B1Analysis::Check(out->Write(), "Write failed");
  B1Analysis::Check(out->CloseFile(), "CloseFile failed");

  G4int nofEvents = run->GetNumberOfEvent();
  if (nofEvents == 0) return;

  // Merge accumulables 
  G4AccumulableManager* accumulableManager = G4AccumulableManager::Instance();
  accumulableManager->Merge();

  // Compute dose = total energy deposit in a run and its variance
  //
  G4double edep  = fEdep.GetValue();
  G4double edep2 = fEdep2.GetValue();
  
  G4double rms = edep2 - edep*edep/nofEvents;
  if (rms > 0.) rms = std::sqrt(rms); else rms = 0.;  

  const B1DetectorConstruction* detectorConstruction
   = static_cast<const B1DetectorConstruction*>
     (G4RunManager::GetRunManager()->GetUserDetectorConstruction());
  G4double mass = detectorConstruction->GetScoringVolume()->GetMass();
  G4double dose = edep/mass;
  G4double rmsDose = rms/mass;

  // Run conditions
  //  note: There is no primary generator action object for "master"
  //        run manager for multi-threaded mode.
  const B1PrimaryGeneratorAction* generatorAction
   = static_cast<const B1PrimaryGeneratorAction*>
     (G4RunManager::GetRunManager()->GetUserPrimaryGeneratorAction());
  G4String runCondition;
  if (generatorAction)
  {
    const G4ParticleGun* particleGun = generatorAction->GetParticleGun();
    runCondition += particleGun->GetParticleDefinition()->GetParticleName();
    runCondition += " of ";
    G4double particleEnergy = particleGun->GetParticleEnergy();
    runCondition += G4BestUnit(particleEnergy,"Energy");
  }
        
  // Print
  //  
  if (IsMaster()) {
    G4cout
     << G4endl
     << "--------------------End of Global Run-----------------------";
  }
  else {
    G4cout
     << G4endl
     << "--------------------End of Local Run------------------------";
  }
  
  G4cout
     << G4endl
     << " The run consists of " << nofEvents << " "<< runCondition
     << G4endl
     << " Cumulated dose per run, in scoring volume : " 
     << G4BestUnit(dose,"Dose") << " rms = " << G4BestUnit(rmsDose,"Dose")
     << G4endl
     << "------------------------------------------------------------"
     << G4endl
     << G4endl;
}

//....oooOO0OOooo........oooOO0OOooo........oooOO0OOooo........oooOO0OOooo......

void B1RunAction::AddEdep(G4double edep)
{
  fEdep  += edep;
  fEdep2 += edep*edep;
}


//....oooOO0OOooo........oooOO0OOooo........oooOO0OOooo........oooOO0OOooo......

