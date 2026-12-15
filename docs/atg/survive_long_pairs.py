"""Replay a d1 receipt copy after dropping evidence unrelated to its winning pair floor."""

import argparse
from pathlib import Path

import frontier_natural as base


def reduced(path):
    with path.open() as f:
        line = next(f)
        h = base.fields(line)
        assert h["lower_phase"] == "cheap"
        assert int(h["distinct_floor"]) + int(h["pair_count"]) == int(h["lower_bound"])
        assert h["refinement_rows"] == "0"
        words = line.split()
        found = False
        for index, word in enumerate(words):
            tag = word.split("=", 1)[0]
            if tag == "structural_rows":
                found = True
            if found:
                words[index] = (
                    tag + "=" + ("1" if tag.endswith("_denominator") else "0")
                )
            if tag == "reprice_rows":
                break
        assert found and tag == "reprice_rows"
        rest = [
            s
            for s in f
            if not s.startswith(
                (
                    "topology_certify_structural_",
                    "topology_certify_weight_",
                    "topology_certify_reprice",
                )
            )
        ]
    return [" ".join(words) + "\n", *rest]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("dest", type=Path)
    args = parser.parse_args()
    root = args.dest.resolve()
    spec = base.read(root / "PLAN.json")
    base.require(
        all(
            base.pin(Path(file)) == expected for file, expected in spec["pins"].items()
        ),
        "changed inputs",
    )
    d1 = spec["tasks"]["series/d1"]
    run = root / "runs/series/d1/run/proof-000000"
    receipt = reduced(run / "proof.txt")
    pairs = [i for i, s in enumerate(receipt) if s.startswith("topology_certify_pair ")]
    assert len(pairs) == 179
    for variant in ("reduced", "missing", "unsupported"):
        out = root / "pair-control" / variant
        out.mkdir(parents=True, exist_ok=True)
        copy = receipt.copy()
        if variant == "missing":
            del copy[pairs[0]]
        elif variant == "unsupported":
            del copy[pairs[-1]]
            copy[0] = (
                copy[0]
                .replace("pair_count=179 ", "pair_count=178 ")
                .replace("pair_rows=179 ", "pair_rows=178 ")
            )
        for file in ("source.pb", "witness.pb", "verify.l3", "proof.txt"):
            data = (
                "".join(copy).encode()
                if file == "proof.txt"
                else (run / file).read_bytes()
            )
            if (out / file).exists():
                assert (out / file).read_bytes() == data
            else:
                (out / file).write_bytes(data)
        for phase in ("replay", "legacy"):
            task = {
                "cpu": d1["cpu"],
                phase: [
                    d1[phase][5],
                    "--script-mode",
                    "submission",
                    "--script",
                    "verify.l3",
                ],
            }
            meta = out / (phase + ".json")
            if not meta.exists():
                base.store(meta, base.invoke(out, phase, task))
            lines = (out / (phase + ".stdout")).read_text().splitlines()
            result = base.fields(
                next(s for s in lines if s.startswith("topology_verify S "))
            )
            if variant == "reduced":
                assert (
                    result["status"] == "verified"
                    and int(result["lower_bound"]) == 5113
                    and int(result["upper_bound"]) == 12533
                )
            else:
                assert result["status"] == "invalid" and result["accepted"] == "0"
            print(
                variant,
                phase,
                result["status"],
                result["work"],
                result["lower_bound"],
                flush=True,
            )


if __name__ == "__main__":
    main()
