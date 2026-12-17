"""Append zero-mass exploratory pairs or triples and ask the released verifier to certify all terms."""

import argparse
import json
from pathlib import Path

from alternatives_dual import save
from bundles_integer_audit import replay
from construct_records import require
from reach_records import attach_weights
from response_proof import audit
from turns_triple_receipt import attach_triples


def pair_receipt(source, pairs):
    lines = source.splitlines(True)
    (begin,) = [i for i, z in enumerate(lines) if z.startswith("topology_certify S ")]
    (end,) = [i for i, z in enumerate(lines) if z.startswith("topology_certify_end S ")]
    count = int(lines[begin].split(" hybrid_rows=")[1].split()[0])
    start = end - count
    pos = next((i for i in range(start, end) if " kind=g " in lines[i]), end)
    items = []
    for bonus, i, j in pairs:
        require(i < j and bonus > 0, "pair")
        items.append(
            f"topology_certify_hybrid S ordinal={pos - start + len(items)} kind=r index={bonus} n=0 d=1 terms={i}:{j}\n"
        )
    for i in range(pos, end):
        lines[i] = lines[i].replace(
            f"ordinal={i - start} ", f"ordinal={i - start + len(items)} "
        )
    lines[begin] = lines[begin].replace(
        f"hybrid_rows={count} ", f"hybrid_rows={count + len(items)} "
    )
    lines[pos:pos] = items
    return "".join(lines)


def verify(old, offers, out):
    base = old / "triples/pass3"
    source = (base / "proof.txt").read_text()
    n = int(source.split(" weight_rows=")[1].split()[0])
    extra = {}
    triples = []
    pairs = []
    for term in offers:
        if len(term) == 2:
            group, cost = term
            require(
                extra.setdefault(tuple(group), cost) == cost and cost > 0,
                "positive primitive",
            )
            continue
        groups, ds, r = term
        ids = []
        for part, cost in zip(groups, ds, strict=True):
            support = tuple(part)
            require(
                extra.setdefault(support, cost) == cost and cost > 0, "unambiguous cost"
            )
            ids.append(n + list(extra).index(support))
        if len(ids) == 2:
            pairs.append([r, *sorted(ids)])
        else:
            triples.append([r, *sorted(ids), 0, 1])
    require(len(triples) + len(pairs) > 0, "offers")
    receipt = pair_receipt(
        attach_triples(attach_weights(source, extra, n), triples), pairs
    )
    out.mkdir(exist_ok=False, parents=True)
    (out / "proof.txt").write_text(receipt)
    for name in ["source.pb", "verify.l3"]:
        (out / name).write_bytes((base / name).read_bytes())
    report = replay(out, old / "release/install/bin/larch3")
    grade = audit(out / "source.pb", out / "proof.txt")
    require(
        grade["lower"] == int(report["receipt"]["lower_bound"]) == 627,
        "prior verification",
    )
    save(
        out / "check.json",
        dict(
            report,
            audit=grade,
            weights=len(extra),
            triples=len(triples),
            pairs=len(pairs),
        ),
    )
    print(
        "verified",
        out.name,
        len(extra),
        len(triples),
        len(pairs),
        report["receipt"]["work"],
        flush=True,
    )


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("parent", type=Path)
    p.add_argument("out", type=Path)
    p.add_argument("offers", type=Path, nargs="+")
    a = p.parse_args()
    verify(a.parent, [r for f in a.offers for r in json.loads(f.read_bytes())], a.out)
