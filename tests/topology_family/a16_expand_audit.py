"""Recount a native d10 grammar without retaining its millions of rules.

python3 -B tests/topology_family/a16_expand_audit.py RESULTS_ROOT DIR [DIR ...]
The named grammar and one physical witness are checked independently.
This checks the emitted language. Exhaustiveness of nominations is separate.
"""

import json
from hashlib import sha256
from pathlib import Path
from sys import argv

from a13_response_junction import Fitch
from a15_founder import Experiment, check
from a15_founder_native import read
from signals import measurements


def recount(e, folder):
    result = json.loads((folder / "RESULT.json").read_text())
    witness = folder / result["witness"]
    check(sha256(witness.read_bytes()).hexdigest() == result["witness_sha256"], "changed witness")
    score, _, present, _ = measurements(witness, e.ranks, e.identity, e.columns)
    check(score == result["score"] and len(present) == 2 * e.n - 1, "wrong witness")
    e.verify({score: [present - e.tips.keys() - {e.full}]})

    name = witness.stem
    if name == "closure":
        ledger = read(folder / "iterations.tsv")[-1]
    else:
        ledger, = (r for r in read(folder / "expansion.tsv") if r["panel"] == name)
    check(result["mask_order"] == list(e.names), "wrong named ranks")
    # Constant sites always return their observed mask and zero cost.
    f = Fitch([col for col in e.columns if len(set(col)) > 1])
    rows = []
    used = bytearray()
    last, total, roots, contained, rules = 0, 0, 0, 0, 0
    digest = sha256()
    with (folder / f"{name}.tsv").open("rb") as stream:
        header = next(stream)
        check(header == b"state\tmask\tnamed_count\tchildren\n", "wrong grammar header")
        digest.update(header)
        for i, line in enumerate(stream):
            digest.update(line)
            state, mask, count, children = line.rstrip(b"\n").split(b"\t")
            m = int(mask, 16)
            check(i == int(state) and last <= m <= e.full and m, "wrong label or order")
            if m != last:
                last, keys = m, set()
            matches = False
            if children == b"-":
                value = 1
                key = f.leaves[m], 0
                matches = True
            else:
                value, key, links = 0, None, set()
                for token in children.split(b","):
                    x, y = map(int, token.split(b"/"))
                    check(0 <= x < i and 0 <= y < i and (x, y) not in links, "bad production")
                    links.add((x, y))
                    a, p, c, u, left = rows[x]
                    b, q, d, v, right = rows[y]
                    check(a < b and not a & b and a | b == m, "wrong split")
                    z, change = f.join(p, q)
                    actual = z, c + d + change
                    check(key is None or actual == key, "changed response")
                    key = actual
                    value += u * v
                    used[x] = used[y] = 1
                    matches |= left and right and m in present
                rules += len(links)
            check(key not in keys and value == int(count), "duplicate state or wrong count")
            keys.add(key)
            rows.append((m, *key, value, matches))
            used.append(m == e.full)
            if m == e.full:
                check(key[1] + f.join(key[0], f.leaves[0])[1] == score, "wrong rooted price")
                roots += 1
                total += value
                contained += matches

    # Every nonroot must be referenced. Acyclicity implies root reachability.
    check(all(used) and contained == 1, "unreachable states or absent witness")
    check((score, total, len(rows), rules, roots) == tuple(int(ledger[k]) for k in
          ("best", "optimum", "live_states", "live_rules", "roots")), "wrong ledger")
    check(total == int(result["named_count"]), "wrong headline count")
    print(folder.name, result["founders"], score, total, len(rows), rules, roots,
          digest.hexdigest(), result["witness_sha256"], sep="\t", flush=True)


if __name__ == "__main__":
    experiment = Experiment(Path(argv[1]))
    print("case\tfounders\tscore\tcount\tstates\trules\troots\tgrammar_sha256\twitness_sha256")
    for folder in argv[2:]:
        recount(experiment, Path(folder))
