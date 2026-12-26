"""Independently validate synthetic traces with a Python completion-time replay."""
import argparse
import csv
import json
import statistics
import subprocess
from pathlib import Path

POLICIES = ("FCFS", "SPT", "EDD")
SCENARIOS = {
    "light": (25, 30, 0, 0),
    "heavy": (40, 3, 0, 0),
    "breakdown": (40, 4, 30, 50),
    "max_lots": (100, 2, 40, 200),
}


def replay(work, policy, bd_start, bd_dur):
    """Completion timestamps and available tools avoid duplicating the C++ tick decrement."""
    stop = bd_start + bd_dur
    remaining_stage = {lot: 0 for lot in work}
    ready = {lot: vals[0] for lot, vals in work.items()}
    free_at = {(stage, tool): 0 for stage in range(3) for tool in range(2)}
    operations = []
    horizon = max(x[0] for x in work.values()) + sum(sum(x[2]) for x in work.values()) + bd_dur + 1000
    for tick in range(horizon):
        for stage in range(3):
            for tool in range(2):
                affected = (stage, tool) == (1, 0)
                if free_at[stage, tool] > tick or (affected and bd_start <= tick < stop):
                    continue
                candidates = [lot for lot in work if remaining_stage[lot] == stage and ready[lot] <= tick]
                if not candidates:
                    continue

                def priority(lot):
                    arr, due, dur = work[lot]
                    if policy == "FCFS":
                        return ready[lot], arr, lot
                    if policy == "SPT":
                        return dur[stage], ready[lot], lot
                    return due, ready[lot], lot

                lot = min(candidates, key=priority)
                required = work[lot][2][stage]
                end = tick + required
                if affected and bd_dur and tick < bd_start < end:
                    end += bd_dur
                operations.append((lot, stage, tool, tick, end, required))
                free_at[stage, tool] = end
                ready[lot] = end
                remaining_stage[lot] += 1
        if len(operations) == 3 * len(work):
            return sorted(operations)
    raise AssertionError("Reference scheduler exceeded conservative horizon")


def check(exe, seed, n, gap, bs, bd):
    raw = subprocess.check_output(
        [str(exe), *map(str, (seed, n, gap, bs, bd))], text=True, timeout=15
    )
    rows = list(csv.reader(raw.splitlines()))
    assert len(rows) == len(POLICIES) * (4 * n + 1)
    widths = {"OP": 8, "LOT": 6, "SUMMARY": 8}
    assert all(len(r) >= 2 and r[0] in widths and len(r) == widths[r[0]] and r[1] in POLICIES for r in rows)
    result, common_work = {}, None
    for policy in POLICIES:
        ops = [tuple(map(int, r[2:])) for r in rows if r[:2] == ["OP", policy]]
        lot_rows = [tuple(map(int, r[2:])) for r in rows if r[:2] == ["LOT", policy]]
        lots = {r[0]: r[1:] for r in lot_rows}
        summaries = [r for r in rows if r[:2] == ["SUMMARY", policy]]
        assert len(ops) == 3 * n and len(lot_rows) == n and len(summaries) == 1
        assert set(lots) == set(range(n))
        assert all(0 <= l < n and 0 <= s < 3 and 0 <= k < 2 and 0 <= a < z and 4 <= req <= 20
                   for l, s, k, a, z, req in ops)
        by = {(l, s): (k, a, z, req) for l, s, k, a, z, req in ops}
        assert set(by) == {(l, s) for l in lots for s in range(3)}
        work = {l: (ar, due, tuple(by[l, s][3] for s in range(3)))
                for l, (ar, co, due) in lots.items()}
        assert work[0][0] == 0
        assert all(1 <= work[l][0] - work[l - 1][0] <= gap for l in range(1, n))
        assert all(5 <= due - ar - sum(durs) <= 30 for ar, due, durs in work.values())
        assert common_work is None or common_work == work
        common_work = work
        # Checks dispatch tie-breaking, occupancy, start times, work conservation,
        # precedence and exact pause/resume against a separate implementation.
        assert sorted(ops) == replay(work, policy, bs, bd), (seed, policy, "reference trace mismatch")
        paused = 0
        for l, s, k, a, z, req in ops:
            down = max(0, min(z, bs + bd) - max(a, bs)) if (s, k) == (1, 0) else 0
            assert z - a - down == req
            assert not ((s, k) == (1, 0) and bs <= a < bs + bd)
            paused += down
            ar, co, due = lots[l]
            assert a >= (ar if s == 0 else by[l, s - 1][2])
            assert s != 2 or z == co
        makespan = max(co for ar, co, due in lots.values())
        flow = statistics.mean(co - ar for ar, co, due in lots.values())
        tard = statistics.mean(max(0, co - due) for ar, co, due in lots.values())
        late = sum(co > due for ar, co, due in lots.values())
        summary = summaries[0]
        assert int(summary[2]) == n and int(summary[3]) == makespan
        assert abs(float(summary[4]) - flow) < .011 and abs(float(summary[5]) - tard) < .011
        assert int(summary[6]) == late and int(summary[7]) == paused
        result[policy] = {
            'makespan': makespan, 'mean_flow': flow, 'mean_tardiness': tard,
            'late_fraction': late / n, 'throughput': n / makespan, 'paused_ticks': paused,
        }
    return result, raw


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--exe", type=Path, required=True, help="Path to simulator_v2 executable")
    ap.add_argument("--output", type=Path, help="Optional destination for aggregate JSON")
    ap.add_argument("--baseline", type=Path, help="Optional expected aggregate JSON")
    args = ap.parse_args()
    if not __debug__:
        raise RuntimeError("Run validation without Python -O")
    exe = args.exe.resolve(strict=True)
    allres, runs, ops = {}, 0, 0
    for name, params in SCENARIOS.items():
        vals = []
        for seed in range(20):
            result, _ = check(exe, seed, *params)
            vals.append(result)
            runs += 1
            ops += params[0] * 3 * 3
        allres[name] = {
            policy: {metric: round(statistics.mean(x[policy][metric] for x in vals), 4)
                     for metric in vals[0][policy]}
            for policy in POLICIES
        }
    out = {"scenario_count": runs, "operations_checked": ops, "policies": allres}
    _, raw = check(exe, 7, 40, 4, 30, 50)
    _, again = check(exe, 7, 40, 4, 30, 50)
    assert raw == again
    # Additional valid extremes (not folded into reported 80 design scenarios).
    check(exe, 0xffffffff, 1, 1, 0, 200)
    check(exe, 0, 1, 30, 500, 0)
    invalid = [(), ("0", "0", "3", "10", "10"), ("-1", "3", "3", "10", "10"),
               ("4294967296", "3", "3", "10", "10"), ("1", "101", "3", "10", "10"),
               ("1", "3", "0", "10", "10"), ("1", "3", "31", "10", "10"),
               ("1", "3", "3", "501", "10"), ("1", "3", "3", "10", "201"),
               ("1x", "3", "3", "10", "10")]
    for bad in invalid:
        assert subprocess.run([str(exe), *bad], capture_output=True, timeout=5).returncode != 0
    if args.baseline:
        expected = json.loads(args.baseline.read_text(encoding="utf-8"))
        assert out == expected, "Aggregate differs from recorded synthetic baseline"
    if args.output:
        args.output.write_text(json.dumps(out, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(out, indent=2))
    print(f"PASS: {runs} scenarios, {ops:,} operations, independent reference replay, "
          "common inputs, exact pauses, metrics, deterministic replay and bounds")


if __name__ == "__main__":
    main()
