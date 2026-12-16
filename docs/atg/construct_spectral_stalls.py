"""Descriptive delayed enrichment check over the four policy rosters."""

import sys
from pathlib import Path

from construct_spectral import ARMS, SEED
from construct_spectral_grade import extract
from frontier_actions import digest, require


def inspect(q):
    pred = extract(
        q / "spectral/predictions.tsv", ("case", "candidate_id", "method", "model")
    )
    for seed in range(SEED - 3, SEED + 1):
        path = q / f"policy/{seed}/history.tsv"
        rows = extract(path, ("case", "candidate_id", "method"))
        require(len(rows) == 64 * len(ARMS), "incomplete panel")
        stalled = [r for r in rows.values() if r["arrival"] == r["search2"]]
        require(
            all(int(r["arrival"]) > int(r["search3"]) for r in stalled), "late stall"
        )
        print(
            seed,
            len(stalled),
            len({r["case"] for r in stalled}),
            sum(int(r["arrival"]) - int(r["score"]) for r in stalled),
            digest(path),
        )
        if seed == SEED:
            for key, r in rows.items():
                if int(pred[(*key, "direct")]["moves"]) == 0:
                    require(r in stalled, "different trajectory")
                    print(
                        key,
                        *(
                            r[k]
                            for k in (
                                "arrival",
                                "search1",
                                "search2",
                                "search3",
                                "search4",
                            )
                        ),
                    )


if __name__ == "__main__":
    inspect(Path(sys.argv[1]))
