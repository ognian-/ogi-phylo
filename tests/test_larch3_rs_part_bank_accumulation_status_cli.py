#!/usr/bin/env python3
"""App318 originals: passive status rows over real resident bank operations.

ROOT executes this file after source-first and original commits. The held wire
encoder and literal input fixture are reused; no producer or sampling predictor
is imported as an expected-result oracle. RNG boundaries below are literals.
"""
import argparse
from pathlib import Path
import subprocess
import tempfile

import rs_part_bank_accumulate_oracle as held

TAG = "rs_part_bank_accumulation_status"
KEYS = {"bank_generation", "bank_version", "configured", "current", "rng",
        "draws", "min_leaves", "max_leaves", "basis_version", "metadata_only"}
FIRST = 4354685564936845354
SECOND = 8709371129873690708
MIB = 1 << 20
LIMITS = ("--memory-bytes", str(64*MIB), "--aggregate-bytes", str(768*MIB),
          "--controller-bytes", str(64*MIB), "--score-bytes", str(16*MIB),
          "--output-bytes", str(32*MIB), "--merge-bytes", str(32*MIB),
          "--seed-bytes", str(8*MIB), "--working-bytes", str(8*MIB),
          "--max-node-site-work", "1000000000", "--tile-sites", "3")
CALLS = RETURNED = VERIFIED = 0


def require(value, message):
    if not value:
        raise AssertionError(message)


def invoke(program, backend="chain", workers=1, success=True):
    global CALLS, RETURNED
    CALLS += 1
    print(f"accumulation_status_cli_attempt={CALLS}", flush=True)
    actual = subprocess.run([str(OPTIONS.larch3), *LIMITS, "--storage", backend,
                             "--workers", str(workers)], input=program, text=True,
                            capture_output=True, timeout=90)
    RETURNED += 1
    print(f"accumulation_status_cli_returned={RETURNED} exit={actual.returncode}", flush=True)
    actual.attempt = CALLS
    require(actual.returncode == (0 if success else 1), actual.stdout+actual.stderr)
    require(not actual.stderr if success else bool(actual.stderr), actual.stdout+actual.stderr)
    for marker in ("ownership imbalance", "AddressSanitizer", "LeakSanitizer", "runtime error:"):
        require(marker not in actual.stderr, actual.stderr)
    return actual


def verified(actual):
    global VERIFIED
    VERIFIED += 1
    print(f"accumulation_status_cli_verified={actual.attempt}", flush=True)


def rows(actual):
    result = []
    for line in actual.stdout.splitlines():
        if not line.startswith(TAG+" "):
            continue
        words = line.split()
        require(words[:2] == [TAG, "bank"], line)
        pairs = [word.split("=", 1) for word in words[2:]]
        require(all(len(pair) == 2 for pair in pairs), line)
        require(len(pairs) == len({pair[0] for pair in pairs}), "duplicate key: "+line)
        require({pair[0] for pair in pairs} == KEYS, "status schema: "+line)
        row = {key: int(value) for key, value in pairs}
        require(all(0 <= value <= (1 << 64)-1 for value in row.values()), line)
        require(row["bank_generation"] > 0 and row["metadata_only"] == 1, line)
        require(row["configured"] in (0, 1) and row["current"] in (0, 1), line)
        require(row["current"] == int(bool(row["configured"]) and row["bank_version"] == row["basis_version"]), line)
        result.append(row)
    return result


def expect(row, version, configured, current, rng=0, draws=0, low=0, high=0, basis=0):
    expected = dict(bank_version=version, configured=configured, current=current,
                    rng=rng, draws=draws, min_leaves=low, max_leaves=high,
                    basis_version=basis, metadata_only=1)
    require({key: row[key] for key in expected} == expected, (row, expected))


def encode(path, tree, masks):
    path.write_bytes(held.whole.wire.encode(tree, masks))


def fixture(root):
    data = held.fixture("single")
    carrier, donor = root/"carrier.pb", root/"donor.pb"
    encode(carrier, data["tree"], data["masks"])
    a, b, c, d, e, f, g, h = ("acc-single-"+letter for letter in "abcdefgh")
    # Same PRIMARY {a,b} and six-leaf band {c..h}; change only a triple.
    donor_tree = ((a, b), (((c, e), d), ((f, g), h)))
    encode(donor, donor_tree, data["masks"])
    return carrier, donor


def load(path, name):
    return f'load(raw,"{path}");rs_fold_input({name},raw);drop(raw);'


def bank(path):
    return load(path, "carrier")+'rs_part_bank_begin(bank,carrier,clade("acc-single-a",2));'


def status():
    return TAG+"(bank);"


def start(seed=0, low=6, high=6):
    return f'rs_part_bank_accumulation_begin(bank,{seed},2,{low},{high});'


def next_(loci):
    return f'rs_part_bank_accumulation_next(bank,{loci});'


def empty(actual):
    inventory = [line for line in actual.stdout.splitlines() if line.startswith("objects ")]
    require(bool(inventory), actual.stdout)
    tail = inventory[-1]
    fields = dict(word.split("=", 1) for word in tail.split() if "=" in word)
    for key in ("graphs", "folds", "has_part_bank", "private_owned_bytes", "private_reserved_bytes"):
        require(fields.get(key) == "0", tail)


def lifecycle(root, carrier, donor, backend, workers):
    program = bank(carrier)+status()
    program += 'const seed=0*1979;const draws=1+1;const low=3+3;const high=low+0;'
    program += 'rs_part_bank_accumulation_begin(bank,seed,draws,low,high);'+status()+next_(0)+status()
    program += 'rs_part_bank_add_chart(bank,carrier,6,6);'+status()
    program += load(donor, "donor")+'rs_part_bank_add_chart(bank,donor,6,6);'+status()+status()
    program += start(23, 100, 100)+status()+next_(3)+status()
    program += 'rs_part_bank_retire(bank);rs_drop(carrier);rs_drop(donor);objects;'
    actual = invoke(program, backend, workers)
    observed = rows(actual)
    require(len(observed) == 8, actual.stdout)
    expect(observed[0], 1, 0, 0)
    for row in observed[1:4]:
        expect(row, 1, 1, 1, 0, 2, 6, 6, 1)
    for row in observed[4:6]:
        expect(row, 2, 1, 0, 0, 2, 6, 6, 1)
    for row in observed[6:]:
        expect(row, 2, 1, 1, 23, 2, 100, 100, 2)
    require(len({row["bank_generation"] for row in observed}) == 1, observed)
    empty(actual)
    verified(actual)


def stale_zero(root, carrier, donor):
    forbidden = root/"after-stale.bank"
    program = bank(carrier)+start()+load(donor, "donor")
    program += 'rs_part_bank_add_chart(bank,donor,6,6);'+status()+next_(0)
    program += f'rs_part_bank_checkpoint(bank,"{forbidden}",accumulation);'
    actual = invoke(program, success=False)
    observed = rows(actual)
    require(len(observed) == 1, actual.stdout)
    expect(observed[0], 2, 1, 0, 0, 2, 6, 6, 1)
    require("stop=stale" in actual.stdout and not forbidden.exists(), actual.stdout)
    verified(actual)


def persistence(root, carrier):
    middle, final, resumed, family = (root/name for name in ("middle.bank", "final.bank", "resumed.bank", "family.bank"))
    program = bank(carrier)+start()+next_(1)+status()
    program += f'rs_part_bank_checkpoint(bank,"{middle}",accumulation);'+status()
    program += f'rs_part_bank_checkpoint(bank,"{family}");'+next_(1)+status()
    program += f'rs_part_bank_checkpoint(bank,"{final}",accumulation);rs_part_bank_retire(bank);rs_drop(carrier);objects;'
    actual = invoke(program)
    observed = rows(actual)
    require(len(observed) == 3, actual.stdout)
    for row in observed[:2]:
        expect(row, 3, 1, 1, FIRST, 2, 6, 6, 3)
    require(observed[0] == observed[1], observed)
    last = observed[2]
    require(last["rng"] == SECOND and last["current"] == 1 and last["basis_version"] == last["bank_version"], last)
    empty(actual)
    verified(actual)
    restored = invoke(f'rs_part_bank_restore(bank,"{middle}");'+status()+next_(1)+status()+
                      f'rs_part_bank_checkpoint(bank,"{resumed}",accumulation);rs_part_bank_retire(bank);objects;', "cdra", 4)
    restored_rows = rows(restored)
    require(len(restored_rows) == 2, restored.stdout)
    expect(restored_rows[0], 3, 1, 1, FIRST, 2, 6, 6, 3)
    require({key: value for key, value in restored_rows[1].items() if key != "bank_generation"} ==
            {key: value for key, value in last.items() if key != "bank_generation"}, (last, restored_rows))
    require(resumed.read_bytes() == final.read_bytes(), "restored/uninterrupted wire4 mismatch")
    empty(restored)
    verified(restored)
    legacy = invoke(f'rs_part_bank_restore(bank,"{family}");'+status()+'rs_part_bank_retire(bank);objects;')
    legacy_rows = rows(legacy)
    require(len(legacy_rows) == 1, legacy.stdout)
    expect(legacy_rows[0], 3, 0, 0)
    empty(legacy)
    verified(legacy)


def grammar_and_dispatch(root, carrier):
    forbidden = root/"must-not-save.pb"
    invalid = [TAG+'();', TAG+'(bank,1);', TAG+'(1);', TAG+'("bank");', TAG+'(bank+0);',
               'const early=later;'+status()+'const later=1;']
    for source in invalid:
        actual = invoke(bank(carrier)+source+f'rs_part_bank_checkpoint(bank,"{forbidden}");', success=False)
        require(not rows(actual) and not forbidden.exists(), actual.stdout)
        # Whole-submission rejection precedes the real load/dispatch boundary.
        require("load raw " not in actual.stdout and "rs_part_bank_begin bank " not in actual.stdout, actual.stdout)
        verified(actual)
    actual = invoke(TAG+'(missing);', success=False)
    require(not rows(actual), actual.stdout)
    verified(actual)


def main():
    global OPTIONS
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS = parser.parse_args()
    OPTIONS.larch3 = OPTIONS.larch3.resolve()
    with tempfile.TemporaryDirectory(prefix="ogi-accumulation-status-cli-") as directory:
        root = Path(directory)
        carrier, donor = fixture(root)
        lifecycle(root, carrier, donor, "chain", 1)
        lifecycle(root, carrier, donor, "cdra", 4)
        stale_zero(root, carrier, donor)
        persistence(root, carrier)
        grammar_and_dispatch(root, carrier)
    require(CALLS == RETURNED == VERIFIED == 13, (CALLS, RETURNED, VERIFIED))
    print(f"PASS accumulation status CLI attempted={CALLS} returned={RETURNED} verified={VERIFIED}")


if __name__ == "__main__":
    main()
