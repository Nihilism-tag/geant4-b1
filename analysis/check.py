"""Cross-check one complete, unbiased B1 run using PyROOT.
Verifies `events` scalars, `events` vector branches, and flat `steps` rows against each other.
"""
import argparse
import math
from collections import defaultdict
from pathlib import Path

STATUS_NAMES = {
    0: "World",
    1: "GeomBnd",
    2: "AtRest",
    3: "AlongStep",
    4: "PostStep",
    5: "UserLim",
    6: "ExclProc",
    7: "Undef",
}


def require(condition, message):
    if not condition:
        raise ValueError(message)


def read_tree(file, name, columns):
    tree = file.Get(name)
    require(tree and tree.InheritsFrom("TTree"), f"Missing TTree: {name}")
    for field in columns.split():
        require(tree.GetBranch(field) or tree.GetLeaf(field), f"Missing field: {name}.{field}")
    return tree


def check(file, run, expected, show):
    events = read_tree(
        file,
        "events",
        "run_id event_id n_steps edep_MeV "
        "step_track_id step_parent_id step_pdg "
        "step_pre_x_mm step_pre_y_mm step_pre_z_mm step_pre_t_ns step_edep_MeV",
    )
    steps = read_tree(
        file,
        "steps",
        "run_id event_id track_id parent_id step_no pdg "
        "pre_x_mm pre_y_mm pre_z_mm post_x_mm post_y_mm post_z_mm pre_t_ns "
        "pre_ke_MeV post_ke_MeV edep_MeV pre_status post_status process creator",
    )

    # Start with events: a valid event can have no step inside Shape2 (empty vectors).
    totals = {}
    vec_records = {}
    for row in events:
        key = (row.run_id, row.event_id)
        require(key not in totals, f"Duplicate event {key}")
        require(math.isfinite(row.edep_MeV) and row.edep_MeV >= 0, f"Bad energy {key}")
        vecs = [
            list(row.step_track_id),
            list(row.step_parent_id),
            list(row.step_pdg),
            list(row.step_pre_x_mm),
            list(row.step_pre_y_mm),
            list(row.step_pre_z_mm),
            list(row.step_pre_t_ns),
            list(row.step_edep_MeV),
        ]
        require(all(len(v) == row.n_steps for v in vecs), f"{key}: vector length mismatch vs n_steps={row.n_steps}")
        vec_sum = math.fsum(vecs[7])
        require(math.isclose(vec_sum, row.edep_MeV, rel_tol=1e-12, abs_tol=1e-12),
                f"{key}: vector edep sum {vec_sum} vs event {row.edep_MeV} MeV")
        totals[key] = (row.n_steps, row.edep_MeV)
        vec_records[key] = list(zip(*vecs))

    require(set(totals) == {(run, i) for i in range(expected)},
            f"Expected run {run}, IDs 0..{expected-1}; found {len(totals)} event keys")

    deposits = defaultdict(list)
    flat_records = defaultdict(list)
    seen = set()
    for row in steps:
        key = (row.run_id, row.event_id)
        step = (*key, row.track_id, row.step_no)
        require(key in totals, f"Orphan step {step}")
        require(step not in seen, f"Duplicate step {step}")
        require(row.track_id > 0 and row.step_no > 0 and row.parent_id >= 0, f"Bad ID {step}")
        seen.add(step)
        nums = (
            row.pre_x_mm, row.pre_y_mm, row.pre_z_mm,
            row.post_x_mm, row.post_y_mm, row.post_z_mm,
            row.pre_t_ns, row.pre_ke_MeV, row.post_ke_MeV, row.edep_MeV,
        )
        require(all(math.isfinite(x) for x in nums), f"Non-finite value {step}")
        require(row.pre_t_ns >= 0 and row.pre_ke_MeV >= 0 and row.post_ke_MeV >= 0 and row.edep_MeV >= 0,
                f"Negative energy/time {step}")
        require(0 <= row.pre_status <= 7 and 0 <= row.post_status <= 7, f"Bad step status {step}")
        proc = str(row.process)
        creator = str(row.creator)
        require(bool(proc) and bool(creator), f"Empty process/creator {step}")
        deposits[key].append(row.edep_MeV)
        flat_records[key].append((
            row.track_id, row.parent_id, row.pdg,
            row.pre_x_mm, row.pre_y_mm, row.pre_z_mm, row.pre_t_ns, row.edep_MeV,
        ))
        if row.event_id == show:
            pre_s = STATUS_NAMES[row.pre_status]
            post_s = STATUS_NAMES[row.post_status]
            print(
                f"track={row.track_id} parent={row.parent_id}({creator}) step={row.step_no} "
                f"pdg={row.pdg} z={row.pre_z_mm:.2f}->{row.post_z_mm:.2f}mm t={row.pre_t_ns:.3f}ns "
                f"K={row.pre_ke_MeV:.6g}->{row.post_ke_MeV:.6g} edep={row.edep_MeV:.6g} MeV "
                f"[{pre_s}->{post_s}:{proc}]"
            )

    max_error = 0.0
    for key, (count, energy) in totals.items():
        values = deposits[key]
        require(count == len(values), f"{key}: n_steps={count} vs {len(values)} rows")
        require(len(vec_records[key]) == len(flat_records[key]), f"{key}: vec vs flat len mismatch")
        for a, b in zip(vec_records[key], flat_records[key]):
            require(a[:3] == b[:3] and all(math.isclose(x, y, rel_tol=1e-12, abs_tol=1e-12) for x, y in zip(a[3:], b[3:])),
                    f"{key}: vector branch disagrees with steps tree: {a} vs {b}")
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
