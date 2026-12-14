"""Offline disjoint shell packing on native panel projections. Standard library only."""

import argparse
import subprocess
import sys
import tempfile
from collections import defaultdict
from hashlib import sha256
from heapq import heapify, heappop, heappush
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
PANEL = ROOT.parent / "ogi-phylo-results/topology-native-port.XbBPZMJT/panel-private-qualified"
sys.path.insert(0, str(ROOT / "tests/topology_certify"))
from replay import check_identity, native, parse_tree, receipt


def panel_case(path):
    header, records = receipt((path / "certify.stdout").read_text())
    source = native(path / "source.pb")
    obs = parse_tree(source, records["topology_certify_choice"] or None, header["source_sha256"])[0]
    check_identity(header, obs, source.reference, source.reference_id)
    excluded = {term["site"] for term in records["topology_certify_site"]}
    # A sparse non-reference allele has one of the four nonzero masks 1,2,4,8.
    # Row () is the fixed unary ancestor.
    rows = {tuple(16 * site + mask for site, mask in row) for row in obs.values()} | {()}
    return header, records, sorted(rows), excluded


def indices(mask):
    while mask:
        b = mask & -mask
        yield b.bit_length() - 1
        mask ^= b


def near(rows, limit):
    """Emit bitsets of earlier neighbors at each positive distance, exactly.

    For a fixed row i, start each lane j at |j|. Subtract one for each common
    site and one for each identical (site,allele). Adding |i| gives Hamming
    distance. Parallel subtraction uses XOR and borrow. Arithmetic mod 2**k
    suffices because the final distances and all queried bins are < 2**k.
    """
    bits = defaultdict(int)
    for i, x in enumerate(rows):
        for a in x:
            bits[a] |= 1 << i
            bits[a & ~15] |= 1 << i
    k = max(limit, 2 * max(map(len, rows))).bit_length()
    base = [sum(1 << j for j, x in enumerate(rows) if len(x) >> b & 1) for b in range(k)]
    for i, x in enumerate(rows):
        cols = base.copy()
        for a in x:
            for borrow in (bits[a], bits[a & ~15]):
                b = 0
                while borrow and b < k:
                    cols[b] ^= borrow
                    borrow &= cols[b]
                    b += 1
        matches = []
        for dist in range(1, limit + 1):
            m = (1 << i) - 1
            for b, c in enumerate(cols):
                m = m & c if (dist - len(x)) >> b & 1 else m & ~c
                if not m:
                    break
            matches.append(m)
        yield matches


class Layer:
    """Contract odd-threshold edges and remember potential even contacts."""

    def __init__(self):
        self.owner = []
        self.members = {}
        self.edges = []

    def add(self, i, closer, touching):
        self.owner.append(i)
        self.members[i] = 1 << i
        a = i
        while closer:
            b = self.owner[(closer & -closer).bit_length() - 1]
            if self.members[a].bit_count() < self.members[b].bit_count():
                a, b = b, a
            moved = self.members.pop(b)
            for x in indices(moved):
                self.owner[x] = a
            self.members[a] |= moved
            closer &= ~self.members[a]
        touching &= ~self.members[a]
        while touching:
            b = self.owner[(touching & -touching).bit_length() - 1]
            self.edges.append((a, b))
            touching &= ~self.members[b]

    def graph(self):
        adj = {v: set() for v in self.members}
        for u, v in self.edges:
            a, b = self.owner[u], self.owner[v]
            if a != b:
                adj[a].add(b)
                adj[b].add(a)
        return adj


def independent(graph):
    # A maximal set is sufficient. No maximum-size claim.
    blocked = set()
    for x in sorted(graph, key=lambda a: (len(graph[a]), a)):
        if x not in blocked:
            yield x
            blocked.update(graph[x])


def dynamic_independent(graph):
    remaining = {v: len(adj) for v, adj in graph.items()}
    heap = [(d, v) for v, d in remaining.items()]
    heapify(heap)
    while heap:
        degree, v = heappop(heap)
        if remaining.get(v) != degree:
            continue
        yield v
        for x in sorted(graph[v] | {v}):
            if remaining.pop(x, None) is None:
                continue
            for y in graph[x]:
                if y in remaining:
                    remaining[y] -= 1
                    heappush(heap, (remaining[y], y))


def pack(rows, radius):
    layers = [Layer() for _ in range(radius)]
    for i, bins in enumerate(near(rows, radius * 2)):
        closer = 0
        for layer, odd, even in zip(layers, bins[::2], bins[1::2], strict=True):
            closer |= odd
            layer.add(i, closer, even)
            closer |= even
    result = []
    for layer in layers:
        if len(layer.members) == 1:
            break
        graph = layer.graph()
        picks = max(list(independent(graph)), list(dynamic_independent(graph)), key=len)
        result.append((layer, picks))
    return result


def summarize(rows, layers):
    digest = sha256()
    for r, (layer, picks) in enumerate(layers, 1):
        chosen = set(picks)
        for i, group in enumerate(layer.owner):
            if group in chosen:
                digest.update(f"{r} {i} {group}\n".encode())
    counts = [len(picks) for layer, picks in layers]
    return (
        len(rows),
        len(layers[0][0].members) if layers else 1,
        ",".join(map(str, counts)) or "-",
        len(rows) - 1 + sum(counts),
        digest.hexdigest(),
    )


def proof_input(rows, layers):
    yield f"{len(rows)} {len(layers)}\n"
    selected = [(layer.owner, set(picks)) for layer, picks in layers]
    for i, row in enumerate(rows):
        labels = (o[i] + 1 if o[i] in chosen else 0 for o, chosen in selected)
        yield " ".join(map(str, (len(row), *row, *labels))) + "\n"


def verify_startmat(panel, header, records, excluded, floor):
    """Combine the standalone retained proof with a fresh native replay."""
    root = panel.parent.parent
    binary = root / "topology-certify.lD1gEaw1/release/larch3"
    if (
        sha256(binary.read_bytes()).hexdigest()
        != "7fdf260da3d87e74702f7ced561ac21c41fce3090cd184c8f01a0ca312aae93c"
    ):
        raise ValueError("unexpected verifier build")
    (complement,) = records["topology_certify_complement_components"]
    if not complement["complete"] or len(excluded) != header["complement_site_rows"]:
        raise ValueError("missing complementary proof")
    owners = [panel / "startmat", panel.parent / "panel-literal-repaired/startmat-witness"]
    for i, directory in enumerate(owners):
        alt, evidence = receipt((directory / "certify.stdout").read_text())
        if any(alt[k] != header[k] for k in ("observations_sha256", "reference_sha256")):
            raise ValueError("different named observations")
        if {s["site"] for s in evidence["topology_certify_site"]} != excluded or (
            evidence["topology_certify_complement_components"] != [complement]
        ):
            raise ValueError("different complementary proof")
        script = 'load(S,"source.pb");\n' + ('load(W,"witness.pb");\n' if i else "")
        script += (
            "topology_verify(S,"
            + ("W," if i else "")
            + '"certify.stdout",120000000000,4294967296,120000);\n'
        )
        with tempfile.TemporaryDirectory() as work:
            path = Path(work) / "check.l3"
            path.write_text(script)
            replay = subprocess.run(
                [binary, "--workers", "1", "--script-mode", "submission", "--script", path],
                cwd=directory,
                text=True,
                capture_output=True,
                check=True,
            )
        (line,) = [s for s in replay.stdout.splitlines() if s.startswith("topology_verify S ")]
        fields = dict(x.split("=", 1) for x in line.split()[2:])
        if fields["status"] != "verified" or any(
            fields[k] != "1" for k in ("accepted", "lower_available", "upper_available")
        ):
            raise ValueError("native replay failed")
        lower = floor + complement["lower"]
        if not int(fields["lower_bound"]) <= lower <= int(fields["upper_bound"]):
            raise ValueError("inconsistent endpoints")
        print(
            f"{directory.name} native {fields['lower_bound']} research {floor} + "
            f"{complement['lower']} = {lower} upper {fields['upper_bound']}",
            file=sys.stderr,
        )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--panel", type=Path, default=PANEL)
    parser.add_argument("--check", type=Path, help="path to compiled check_shells.cpp")
    parser.add_argument(
        "--combine", action="store_true", help="also replay both Startmat native proofs"
    )
    parser.add_argument("--export", type=Path, help="directory for temporary verification streams")
    parser.add_argument("cases", nargs="*", default=[f"d{i}" for i in range(1, 11)] + ["startmat"])
    args = parser.parse_args()
    if args.combine and (not args.check or "startmat" not in args.cases):
        parser.error("--combine needs --check and the startmat case")
    print("case\tdomain\tgenotypes\tcomponents\tpicks_by_radius\tfloor\tshell_sha256")
    for case in args.cases:
        h, records, full, excluded = panel_case(args.panel / case)
        for domain in ("full", "retained"):
            if not excluded and domain == "retained":
                continue
            rows = (
                full
                if domain == "full"
                else sorted({tuple(a for a in x if a // 16 not in excluded) for x in full})
            )
            layers = pack(rows, 12 if len(rows) > 2000 else min(512, max(map(len, rows))))
            summary = summarize(rows, layers)
            if args.check or args.export:
                proof = "".join(proof_input(rows, layers))
                if args.export:
                    (args.export / f"{case}.{domain}.txt").write_text(proof)
                if args.check:
                    result = subprocess.run(
                        [args.check], input=proof, text=True, stdout=subprocess.PIPE, check=True
                    )
                    if int(result.stdout) != summary[3]:
                        raise ValueError(f"{case} {domain} independent shell value differs")
            print(case, domain, *summary, sep="\t", flush=True)
            if args.combine and case == "startmat" and domain == "retained":
                verify_startmat(args.panel.resolve(), h, records, excluded, summary[3])


if __name__ == "__main__":
    main()
