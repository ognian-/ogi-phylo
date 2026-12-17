"""Pay a disjoint high-index shard of the registered requests on additional cores.

The full dispatcher later validates each exact call and reads its receipt. No new
requests or changes to the eventual table are allowed here.
"""

import argparse
from pathlib import Path
from unittest.mock import patch

import foundry_panel_runs as runs
from frontier_actions import require
from geo_actions import affinity
from memory_panel_runs import lanes
from reach_panel_runs import pin


def run(root, cpus, start, end):
    tasks = []
    for label in ("controls", "guided"):
        pin(root / "panel" / (label + "-launch.json"))

        def collect(t, _, pay):
            tasks.extend(
                (item, pay) for item in t if start <= int(item[0]["case"][-3:]) < end
            )
            raise StopIteration

        with patch.object(runs, "lanes", collect):
            try:
                runs.launch(root, cpus, label, False)
            except StopIteration:
                pass

    def dispatch(pair, cpu):
        item, pay = pair
        case = item[0]["case"]
        folder = root / "panel/branches" / case / item[1]
        require(not folder.exists(), "shard overlap")
        return pay(item, cpu)

    print(start, end, len(tasks), flush=True)
    lanes(sorted(tasks, key=lambda item: item[0][0]["case"]), cpus, dispatch)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("start", type=int)
    p.add_argument("end", type=int)
    p.add_argument("--cpus", required=True)
    a = p.parse_args()
    run(a.q.resolve(), affinity(a.cpus), a.start, a.end)
