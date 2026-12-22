"""Reproduce B19 display checks. Arguments are LARCH3 NEW_WORK_DIR [LARCH_DATA]."""
import csv
import json
import sys
from pathlib import Path

import b16_context as oracle
from b16_context import b14, count, samples

MODES = {"B16": (), "live": ("--stream-suffix",), "batch": ("--batch-suffix",)}


def main(binary, work, data):
    work.mkdir()
    with (work / "display.tsv").open("w") as stream:
        table = csv.writer(stream, delimiter="\t", lineterminator="\n")
        fields = ("max_prefix", "states", "products", "gates")
        extra = ("probes removed transitions inside_work outside_work arithmetic_work omitted_tables "
                 "skipped_columns suffix_peak_bytes suffix_allocated_peak suffix_before_eviction "
                 "suffix_retired_bytes frontier_peak_bytes evictions").split()
        table.writerow(["sample", "mode", "pass", "support_rows", *fields, *extra,
                        "work", "peak_bytes", "elapsed_ns", "verify_work",
                        "verify_peak_bytes", "verify_elapsed_ns"])
        for name, g, source, expected, tips, identity in samples(data, work):
            print(name, flush=True)
            truth = None
            for turn, modes in enumerate((MODES, reversed(MODES))):
                for mode in modes:
                    args = [*identity, "--contexts", "--generators", *MODES[mode], "--support"]
                    out = work / f"{name}-{mode}-{turn}"
                    result = b14.measure(binary, source, out, args, False)
                    count.check_result(out, source, expected, tips, True)
                    replay = b14.measure(binary, source, out, args, True)
                    saved = json.loads((out / "RESULT.json").read_bytes())
                    stats = saved["contexts"]
                    assert not stats["fallback"]
                    actual = (tuple(saved[k] for k in fields), (out / "contexts.tsv").read_bytes())
                    if truth is None:
                        truth = actual
                    assert actual == truth
                    table.writerow([name, mode, turn, len(expected[2]), *actual[0],
                                    *(stats.get(k, 0) for k in extra),
                                    *(x[k] for x in (result, replay)
                                      for k in ("work", "peak_bytes", "elapsed_ns"))])
                    stream.flush()
    # Reuse the full B16 hostile, seeded exact-enumeration and late fallback suite.
    base = oracle.Suite
    for name in ("live", "batch"):
        class Suite(base):
            def __init__(self, binary, folder, generators):
                super().__init__(binary, folder, generators)
                if generators:
                    self.args += MODES[name]
        oracle.Suite = Suite
        (work / name).mkdir()
        oracle.controls(binary, work / name)


if __name__ == "__main__":
    if not __debug__:
        sys.exit("assertions required")
    main(Path(sys.argv[1]).resolve(strict=True), Path(sys.argv[2]),
         Path(sys.argv[3]).resolve(strict=True) if len(sys.argv) > 3 else None)
