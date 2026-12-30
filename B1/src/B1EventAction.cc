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
/// \file B1EventAction.cc
/// \brief Implementation of the B1EventAction class

#include "B1EventAction.hh"
#include "B1RunAction.hh"

#include "B1Analysis.hh"
#include "G4Run.hh"
#include "G4SystemOfUnits.hh"
#include "G4Event.hh"
#include "G4RunManager.hh"

//....oooOO0OOooo........oooOO0OOooo........oooOO0OOooo........oooOO0OOooo......

B1EventAction::B1EventAction(B1RunAction* runAction)
: G4UserEventAction(),
  fRunAction(runAction),
  fEdep(0.),
  fNSteps(0)
{} 

//....oooOO0OOooo........oooOO0OOooo........oooOO0OOooo........oooOO0OOooo......

B1EventAction::~B1EventAction()
{}

//....oooOO0OOooo........oooOO0OOooo........oooOO0OOooo........oooOO0OOooo......

void B1EventAction::BeginOfEventAction(const G4Event*)
{    
  fEdep = 0.;
  fNSteps = 0;
  fRunAction->StepBuffers().Clear();
}

//....oooOO0OOooo........oooOO0OOooo........oooOO0OOooo........oooOO0OOooo......

void B1EventAction::RecordStep(G4int trackId, G4int parentId, G4int pdg,
                               const G4ThreeVector& prePosMm, G4double preTimeNs,
                               G4double edep)
{
  AddEdep(edep);
  auto& buf = fRunAction->StepBuffers();
  buf.track_id.push_back(trackId);
  buf.parent_id.push_back(parentId);
  buf.pdg.push_back(pdg);
  buf.pre_x_mm.push_back(prePosMm.x());
  buf.pre_y_mm.push_back(prePosMm.y());
  buf.pre_z_mm.push_back(prePosMm.z());
  buf.pre_t_ns.push_back(preTimeNs);
  buf.edep_MeV.push_back(edep / MeV);
}

//....oooOO0OOooo........oooOO0OOooo........oooOO0OOooo........oooOO0OOooo......

void B1EventAction::EndOfEventAction(const G4Event* event)
{
  // Keep the denominator: even a no-step event gets one row (with empty step vectors).
  auto* out = B1Analysis::Manager::Instance();
  const auto id = B1Analysis::Events;
  const auto run = G4RunManager::GetRunManager()->GetCurrentRun()->GetRunID();
  B1Analysis::Check(
    out->FillNtupleIColumn(id, B1Analysis::kEvRunId, run) &&
    out->FillNtupleIColumn(id, B1Analysis::kEvEventId, event->GetEventID()) &&
    out->FillNtupleIColumn(id, B1Analysis::kEvNSteps, fNSteps) &&
    out->FillNtupleDColumn(id, B1Analysis::kEvEdepMeV, fEdep / MeV) &&
    out->AddNtupleRow(id), "Cannot record event");

  // accumulate statistics in run action
  fRunAction->AddEdep(fEdep);
}

//....oooOO0OOooo........oooOO0OOooo........oooOO0OOooo........oooOO0OOooo......
