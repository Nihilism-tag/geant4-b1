"""Explore a B1 ROOT output directly with PyROOT.

Demonstrates:
1. Run-level physics summary (process counts, boundary entries/exits, edep vs dKE bias).
2. O(1) event access via `events` vector branches (`events.GetEntry(event_id)`).
3. Full Pre/Post/Process step trace for a chosen event from `steps`.
"""
import argparse
import math
from collections import Counter
from pathlib import Path

STATUS = {
    0: "World",
    1: "GeomBnd",
    2: "AtRest",
    3: "AlongStep",
    4: "PostStep",
    5: "UserLim",
    6: "ExclProc",
    7: "Undef",
}
PDG = {22: "gamma", 11: "e-", -11: "e+", 2212: "p", 2112: "n", 0: "geantino"}


def fmt_pdg(pdg):
    return PDG.get(pdg, str(pdg))


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("file", type=Path)
    ap.add_argument("--event", type=int, default=14, help="Event ID to inspect in detail")
    args = ap.parse_args()
    if not args.file.is_file():
        ap.error(f"Missing ROOT file: {args.file}")

    import ROOT
    f = ROOT.TFile.Open(str(args.file), "READ")
    if not f or f.IsZombie():
        ap.error(f"Cannot read {args.file}")
    events = f.Get("events")
    steps = f.Get("steps")

    n_ev = events.GetEntries()
    no_step = zero_edep = pos_edep = 0
    edep_all = []
    for row in events:
        edep_all.append(row.edep_MeV)
        if row.n_steps == 0:
            no_step += 1
        elif row.edep_MeV == 0.0:
            zero_edep += 1
        else:
            pos_edep += 1

    proc_counts = Counter()
    creator_counts = Counter()
    entries_bnd = exits_bnd = 0
    sum_edep_steps = 0.0
    sum_dke_steps = 0.0
    ev_rows = []
    for row in steps:
        proc_counts[str(row.process)] += 1
        creator_counts[str(row.creator)] += 1
        if row.pre_status == 1:
            entries_bnd += 1
        if row.post_status == 1:
            exits_bnd += 1
        sum_edep_steps += row.edep_MeV
        sum_dke_steps += row.pre_ke_MeV - row.post_ke_MeV
        if row.event_id == args.event:
            ev_rows.append((
                row.track_id, row.parent_id, row.step_no, row.pdg,
                row.pre_x_mm, row.pre_y_mm, row.pre_z_mm,
                row.post_x_mm, row.post_y_mm, row.post_z_mm,
                row.pre_t_ns, row.pre_ke_MeV, row.post_ke_MeV, row.edep_MeV,
                row.pre_status, row.post_status, str(row.process), str(row.creator),
            ))

    total_edep = math.fsum(edep_all)
    print(f"=== Run summary: {args.file} ===")
    print(f"Events: {n_ev}  (no_step={no_step}, crossed_zero_edep={zero_edep}, positive_edep={pos_edep})")
    print(f"Geometric acceptance (n_steps > 0): {(n_ev - no_step)/n_ev:.1%}")
    print(f"Mean edep (all {n_ev} events): {total_edep/n_ev:.6f} MeV")
    if pos_edep:
        print(f"Mean edep (only {pos_edep} positive events): {total_edep/pos_edep:.6f} MeV")
    print(f"Total edep across run: {sum_edep_steps:.6f} MeV  |  Naive sum(Pre-KE - Post-KE): {sum_dke_steps:.6f} MeV"
          + (f" ({sum_dke_steps/sum_edep_steps:.2f}x)" if sum_edep_steps > 0 else ""))
    print(f"Boundary steps inside Shape2: pre=GeomBnd {entries_bnd}, post=GeomBnd {exits_bnd}")
    print("Top PostStep processes:", ", ".join(f"{k}={v}" for k, v in proc_counts.most_common(8)))
    print("Track creators:        ", ", ".join(f"{k}={v}" for k, v in creator_counts.most_common(8)))

    if 0 <= args.event < n_ev:
        events.GetEntry(args.event)
        print(f"\n=== O(1) vector read via events.GetEntry({args.event}) ===")
        print(f"run={events.run_id} event={events.event_id} n_steps={events.n_steps} "
              f"edep={events.edep_MeV:.6f} MeV  len(step_edep_MeV)={len(events.step_edep_MeV)}")
        if len(events.step_edep_MeV):
            print("step_pdg:     ", list(events.step_pdg))
            print("step_pre_z_mm:", [round(z, 2) for z in events.step_pre_z_mm])
            print("step_edep_MeV:", [round(e, 6) for e in events.step_edep_MeV])

        print(f"\n=== Detailed Pre/Post trace from `steps` for Event {args.event} ===")
        if not ev_rows:
            print("(no step with PreStepPoint in Shape2)")
        else:
            print(f"{'Trk.Stp':<8} {'Par':>3} {'Pdg':<6} {'Creator':<10} {'z(mm) Pre->Post':<17} "
                  f"{'t(ns)':>6} {'KE(MeV) Pre->Post':<20} {'edep':>9}  {'Pre->Post status : process'}")
            for r in ev_rows:
                t, p, sn, pdg, x0, y0, z0, x1, y1, z1, tm, k0, k1, ed, s0, s1, proc, cr = r
                print(
                    f"{t}.{sn:<6} {p:>3} {fmt_pdg(pdg):<6} {cr:<10} "
                    f"{z0:6.2f} -> {z1:6.2f}  {tm:6.3f} "
                    f"{k0:8.5f} -> {k1:8.5f} {ed:9.6f}  "
                    f"{STATUS[s0]}->{STATUS[s1]} : {proc}"
                )
    f.Close()


if __name__ == "__main__":
    main()
