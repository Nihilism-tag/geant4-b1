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
/// \file B1SteppingAction.cc
/// \brief Implementation of the B1SteppingAction class

#include "B1SteppingAction.hh"
#include "B1EventAction.hh"
#include "B1DetectorConstruction.hh"

#include "B1Analysis.hh"
#include "G4Run.hh"
#include "G4Track.hh"
#include "G4ParticleDefinition.hh"
#include "G4VProcess.hh"
#include "G4SystemOfUnits.hh"
#include "G4Step.hh"
#include "G4Event.hh"
#include "G4RunManager.hh"
#include "G4LogicalVolume.hh"

//....oooOO0OOooo........oooOO0OOooo........oooOO0OOooo........oooOO0OOooo......

B1SteppingAction::B1SteppingAction(B1EventAction* eventAction)
: G4UserSteppingAction(),
  fEventAction(eventAction),
  fScoringVolume(0)
{}

//....oooOO0OOooo........oooOO0OOooo........oooOO0OOooo........oooOO0OOooo......

B1SteppingAction::~B1SteppingAction()
{}

//....oooOO0OOooo........oooOO0OOooo........oooOO0OOooo........oooOO0OOooo......

void B1SteppingAction::UserSteppingAction(const G4Step* step)
{
  if (!fScoringVolume) { 
    const B1DetectorConstruction* detectorConstruction
      = static_cast<const B1DetectorConstruction*>
        (G4RunManager::GetRunManager()->GetUserDetectorConstruction());
    fScoringVolume = detectorConstruction->GetScoringVolume();   
  }

  // get volume of the current step
  G4LogicalVolume* volume 
    = step->GetPreStepPoint()->GetTouchableHandle()
      ->GetVolume()->GetLogicalVolume();
      
  // check if we are in scoring volume
  if (volume != fScoringVolume) return;

  // collect energy deposited in this step
  const G4double edepStep = step->GetTotalEnergyDeposit();
  const auto* pre   = step->GetPreStepPoint();
  const auto* post  = step->GetPostStepPoint();
  const auto* track = step->GetTrack();

  const G4ThreeVector prePosMm  = pre->GetPosition() / mm;
  const G4ThreeVector postPosMm = post->GetPosition() / mm;
  const G4double preTimeNs = pre->GetGlobalTime() / ns;
  const G4int trackId  = track->GetTrackID();
  const G4int parentId = track->GetParentID();
  const G4int pdg      = track->GetDefinition()->GetPDGEncoding();

  fEventAction->RecordStep(trackId, parentId, pdg, prePosMm, preTimeNs, edepStep);

  const auto* stepProc    = post->GetProcessDefinedStep();
  const auto* creatorProc = track->GetCreatorProcess();
  const G4String procName    = stepProc    ? stepProc->GetProcessName()    : G4String("none");
  const G4String creatorName = creatorProc ? creatorProc->GetProcessName() : G4String("primary");

  // Record this step with explicit Pre/Post quantities and process metadata.
  auto* out = B1Analysis::Manager::Instance();
  const auto id = B1Analysis::Steps;
  const auto* rm = G4RunManager::GetRunManager();
  B1Analysis::Check(
    out->FillNtupleIColumn(id, B1Analysis::kStRunId, rm->GetCurrentRun()->GetRunID()) &&
    out->FillNtupleIColumn(id, B1Analysis::kStEventId, rm->GetCurrentEvent()->GetEventID()) &&
    out->FillNtupleIColumn(id, B1Analysis::kStTrackId, trackId) &&
    out->FillNtupleIColumn(id, B1Analysis::kStParentId, parentId) &&
    out->FillNtupleIColumn(id, B1Analysis::kStStepNo, track->GetCurrentStepNumber()) &&
    out->FillNtupleIColumn(id, B1Analysis::kStPdg, pdg) &&
    out->FillNtupleDColumn(id, B1Analysis::kStPreXmm, prePosMm.x()) &&
    out->FillNtupleDColumn(id, B1Analysis::kStPreYmm, prePosMm.y()) &&
    out->FillNtupleDColumn(id, B1Analysis::kStPreZmm, prePosMm.z()) &&
    out->FillNtupleDColumn(id, B1Analysis::kStPostXmm, postPosMm.x()) &&
    out->FillNtupleDColumn(id, B1Analysis::kStPostYmm, postPosMm.y()) &&
    out->FillNtupleDColumn(id, B1Analysis::kStPostZmm, postPosMm.z()) &&
    out->FillNtupleDColumn(id, B1Analysis::kStPreTns, preTimeNs) &&
    out->FillNtupleDColumn(id, B1Analysis::kStPreKeMeV, pre->GetKineticEnergy() / MeV) &&
    out->FillNtupleDColumn(id, B1Analysis::kStPostKeMeV, post->GetKineticEnergy() / MeV) &&
    out->FillNtupleDColumn(id, B1Analysis::kStEdepMeV, edepStep / MeV) &&
    out->FillNtupleIColumn(id, B1Analysis::kStPreStatus, static_cast<G4int>(pre->GetStepStatus())) &&
    out->FillNtupleIColumn(id, B1Analysis::kStPostStatus, static_cast<G4int>(post->GetStepStatus())) &&
    out->FillNtupleSColumn(id, B1Analysis::kStProcess, procName) &&
    out->FillNtupleSColumn(id, B1Analysis::kStCreator, creatorName) &&
    out->AddNtupleRow(id), "Cannot record step");
}

//....oooOO0OOooo........oooOO0OOooo........oooOO0OOooo........oooOO0OOooo......

