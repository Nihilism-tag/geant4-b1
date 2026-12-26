"""Cross-check one complete, unbiased B1 run using PyROOT. No row-order assumption."""
import argparse
import math
from collections import defaultdict
from pathlib import Path


def require(condition, message):
    if not condition:
        raise ValueError(message)


def read_tree(file, name, columns):
    tree = file.Get(name)
    require(tree and tree.InheritsFrom("TTree"), f"Missing TTree: {name}")
    for field in columns.split():
        require(tree.GetLeaf(field), f"Missing field: {name}.{field}")
    return tree


def check(file, run, expected, show):
    events = read_tree(file, "events", "run_id event_id n_steps edep_MeV")
    steps = read_tree(file, "steps", "run_id event_id track_id parent_id step_no pdg "
                                    "pre_ke_MeV post_ke_MeV edep_MeV")
    # Start with events: a valid event can have no step inside Shape2.
    totals = {}
    for row in events:
        key = (row.run_id, row.event_id)
        require(key not in totals, f"Duplicate event {key}")
        require(math.isfinite(row.edep_MeV) and row.edep_MeV >= 0, f"Bad energy {key}")
        totals[key] = (row.n_steps, row.edep_MeV)
    require(set(totals) == {(run, i) for i in range(expected)},
            f"Expected run {run}, IDs 0..{expected-1}; found {len(totals)} event keys")

    deposits = defaultdict(list)
    seen = set()
    for row in steps:
        key = (row.run_id, row.event_id)
        step = (*key, row.track_id, row.step_no)
        require(key in totals, f"Orphan step {step}")
        require(step not in seen, f"Duplicate step {step}")
        require(row.track_id > 0 and row.step_no > 0 and row.parent_id >= 0, f"Bad ID {step}")
        seen.add(step)
        energies = (row.pre_ke_MeV, row.post_ke_MeV, row.edep_MeV)
        require(all(math.isfinite(e) and e >= 0 for e in energies), f"Bad energy {step}")
        deposits[key].append(row.edep_MeV)
        if row.event_id == show:
            print(f"track={row.track_id} parent={row.parent_id} step={row.step_no} "
                  f"pdg={row.pdg} K={row.pre_ke_MeV:.9g}->{row.post_ke_MeV:.9g} "
                  f"edep={row.edep_MeV:.9g} MeV")

    max_error = 0.0
    for key, (count, energy) in totals.items():
        values = deposits[key]
        require(count == len(values), f"{key}: n_steps={count} vs {len(values)} rows")
        summed = math.fsum(values)
        require(math.isclose(summed, energy, rel_tol=1e-12, abs_tol=1e-12),
                f"{key}: step sum {summed} vs event {energy} MeV")
        max_error = max(max_error, abs(summed - energy))
        if key[1] == show:
            print(f"{key}: n_steps={count}, sum={summed:.12g}, event={energy:.12g} MeV")
    empty = sum(n == 0 for n, e in totals.values())
    crossed = sum(n > 0 and e == 0 for n, e in totals.values())
    positive = sum(e > 0 for n, e in totals.values())
    print(f"PASS run={run} events={len(totals)} steps={len(seen)} "
          f"no_step={empty} steps_but_zero={crossed} positive={positive} "
          f"sum_MeV={math.fsum(e for n, e in totals.values()):.12g} "
          f"max_abs_diff_MeV={max_error:.6g}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("file", type=Path)
    parser.add_argument("--events", type=int, required=True, help="Expected /run/beamOn count")
    parser.add_argument("--run", type=int, default=0)
    parser.add_argument("--show", type=int, help="Print steps for this event ID")
    args = parser.parse_args()
    if args.events <= 0 or (args.show is not None and not 0 <= args.show < args.events):
        parser.error("Invalid event count or event ID")
    if not args.file.is_file():
        parser.error(f"Missing ROOT file: {args.file}")
    import ROOT
    file = ROOT.TFile.Open(str(args.file), "READ")
    if not file or file.IsZombie():
        parser.error(f"Cannot read {args.file}")
    try:
        check(file, args.run, args.events, args.show)
    except ValueError as exc:
        parser.error(str(exc))
    finally:
        file.Close()


if __name__ == "__main__":
    main()
