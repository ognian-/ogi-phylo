#!/usr/bin/env python3
"""Check captured native grammar union choices and describe their provenance.

Usage: python3 tools/grammar_union_fingerprint.py CAPTURE_DIR OUTPUT.json

Read the native command-level captures, not an optimizer's whole candidate
population. Selected-edge origin counts describe checked input preimages.
They do not imply a coherent parse in either input or assign causal score gain.
"""

import argparse
from collections import Counter, defaultdict
from dataclasses import dataclass
from hashlib import sha256
from io import BytesIO
import json
from pathlib import Path
import re
import sys

from scored_spr_evidence import fields


DOMAINS = ("node", "group", "edge")
ORIGINS = ("old_only", "donor_only", "shared")


def natural(value):
    if not value.isascii() or not value.isdecimal() or len(value) > 20:
        raise ValueError(f"not an unsigned decimal: {value!r}")
    result = int(value)
    if result >= 1 << 64:
        raise ValueError(f"out of unsigned 64-bit range: {value!r}")
    return result


def read_bounded(path, limit):
    with path.open("rb") as stream:
        payload = stream.read(limit + 1)
    if len(payload) > limit:
        raise ValueError(f"capture exceeds byte limit: {path}")
    return payload


def tsv(payload, max_records):
    for line_number, line in enumerate(BytesIO(payload), 1):
        if line_number > max_records:
            raise ValueError("capture exceeds record limit")
        row = line.rstrip(b"\r\n").decode("utf-8").split("\t")
        if any(not word for word in row):
            raise ValueError(f"empty column on capture line {line_number}")
        yield row


def record(row):
    values = {}
    for token in row[1:]:
        key, equals, value = token.partition("=")
        if not equals or not key or key in values:
            raise ValueError(f"invalid or duplicate metadata entry: {token!r}")
        values[key] = value
    return values


def score(metadata, total="TOTAL", ua="actual_ua"):
    value, boundary = natural(metadata[total]), natural(metadata[ua])
    if boundary > value:
        raise ValueError("UA contribution exceeds TOTAL")
    return {"TOTAL": value, "actual_ua": boundary}


def flag(metadata, key):
    value = natural(metadata[key])
    if value not in (0, 1):
        raise ValueError(f"invalid boolean {key}")
    return bool(value)


def counters(metadata, keys):
    return {key: natural(metadata[key]) for key in keys if key in metadata}


@dataclass
class Native:
    sha256: str
    names: list
    edges: list
    reference: bytes
    reference_id: bytes
    groups: list
    root: int

    def extents(self):
        return dict(node=len(self.names), group=sum(map(len, self.groups)), edge=len(self.edges))

    def observations(self):
        return {name for group in self.names for name in group}

    def tree(self, chosen, intern=None):
        """Independently check a coherent Source edge selection and hash its shape."""
        children = defaultdict(dict)
        incoming = set()
        visited_edges = set()
        for edge_id in chosen:
            if edge_id >= len(self.edges) or edge_id in visited_edges:
                raise ValueError("selected edge is missing or repeated")
            visited_edges.add(edge_id)
            parent, group, child = self.edges[edge_id]
            if child in incoming or group in children[parent] or child == self.root:
                raise ValueError("selection repeats a parent group, child, or the UA")
            children[parent][group] = child
            incoming.add(child)
        order = [self.root]
        for node in order:
            selected = children.get(node, {})
            if selected.keys() != self.groups[node]:
                raise ValueError("selection omits a required child group")
            order.extend(selected.values())
            if len(order) > len(self.names):
                raise ValueError("selection is not a rooted TREE")
        if set(order) != incoming | {self.root}:
            raise ValueError("selection has disconnected edges")
        leaves = Counter(name for node in order for name in self.names[node])
        if set(leaves) != self.observations() or any(n != 1 for n in leaves.values()):
            raise ValueError("selection changes or repeats named observations")
        shapes, counts, exact = {}, {}, {}
        if intern is None:
            intern = {}
        for node in reversed(order):
            member = list(children.get(node, {}).values())
            aliases = self.names[node]
            counts[node] = len(aliases) + sum(counts[child] for child in member)
            key = (aliases, tuple(sorted(exact[child] for child in member)))
            exact[node] = intern.setdefault(key, len(intern))
            digest = sha256(b"branch" if member else b"observed")
            digest.update(len(aliases).to_bytes(8, "big"))
            digest.update(len(member).to_bytes(8, "big"))
            for alias in aliases:
                digest.update(len(alias).to_bytes(8, "big"))
                digest.update(alias)
            for value in sorted(shapes[child] for child in member):
                digest.update(value)
            shapes[node] = digest.digest()
        return shapes, counts, len(leaves), exact[self.root]


def read_graph(payload, max_records):
    """Read just the dense native topology, leaf aliases and fixed reference."""
    names, edges = [], []
    reference = reference_id = None
    for field, entry in fields(payload):
        if field == 1:
            layout = {}
            for key, value in fields(entry):
                if key in (1, 2, 3, 4):
                    if key in layout or not isinstance(value, int):
                        raise ValueError("invalid native edge coordinate")
                    layout[key] = value
            if layout[1] != len(edges):
                raise ValueError("native captured edge IDs are not dense and ordered")
            edges.append((layout.get(2, 0), layout.get(3, 0), layout.get(4, 0)))
        elif field == 2:
            alias = []
            node_id = None
            for key, value in fields(entry):
                if key == 1:
                    if node_id is not None or not isinstance(value, int):
                        raise ValueError("duplicate node ID field")
                    node_id = value
                elif key == 2:
                    if not isinstance(value, bytes):
                        raise ValueError("invalid native sample name field")
                    alias.append(value)
            if node_id != len(names) or any(not name for name in alias) or len(set(alias)) != len(alias):
                raise ValueError("invalid dense node ID or named aliases")
            names.append(tuple(sorted(alias)))
        elif field == 3:
            if reference_id is not None or not isinstance(entry, bytes):
                raise ValueError("duplicate reference identifier")
            reference_id = entry
        elif field == 4:
            if reference is not None or not isinstance(entry, bytes):
                raise ValueError("duplicate reference sequence")
            reference = entry
        if len(names) + len(edges) > max_records:
            raise ValueError("native artifact exceeds entity limit")
    if not reference:
        raise ValueError("native capture lacks an original reference")
    groups, incoming = [set() for _ in names], set()
    for parent, group, child in edges:
        if parent >= len(names) or child >= len(names) or parent == child:
            raise ValueError("bad native edge endpoints")
        groups[parent].add(group)
        incoming.add(child)
    roots = set(range(len(names))) - incoming
    if len(roots) != 1 or any(bool(aliases) == bool(groups[i]) for i, aliases in enumerate(names)):
        raise ValueError("bad native root or observed/internal node inventory")
    root = roots.pop()
    if len(groups[root]) != 1:
        raise ValueError("native source lacks a single UA child group")
    return Native(sha256(payload).hexdigest(), names, edges, reference, reference_id or b"", groups, root)


@dataclass
class Capture:
    folder: Path
    max_bytes: int
    max_records: int

    def path(self, name):
        if Path(name).name != name or name in {"", ".", ".."}:
            raise ValueError(f"not a capture-local artifact name: {name!r}")
        path = self.folder / name
        if path.is_symlink():
            raise ValueError(f"artifact is a symbolic link: {name!r}")
        return path

    def payload(self, name):
        return read_bounded(self.path(name), self.max_bytes)

    def graph(self, name):
        return read_graph(self.payload(name), self.max_records)

    def command(self, kind, number):
        name = f"{kind}-{number}.tsv"
        payload = self.payload(name)
        rows = iter(tsv(payload, self.max_records))
        head = next(rows, ())
        if not head or head[0] != kind:
            raise ValueError(f"wrong command kind in {name}")
        metadata = record(head)
        if natural(metadata["id"]) != number:
            raise ValueError(f"command ID disagrees with file name: {name}")
        return metadata, rows, sha256(payload).hexdigest()

    def ids(self, kind):
        names = []
        for p in self.folder.glob(f"{kind}-*.tsv"):
            match = re.fullmatch(rf"{kind}-(0|[1-9][0-9]*)\.tsv", p.name)
            if match:
                names.append(natural(match[1]))
                if len(names) > self.max_records:
                    raise ValueError("capture exceeds command limit")
        return sorted(names)


def same_inputs(output, *inputs, allow_reference_id_projection=False):
    observations = output.observations()
    for graph in inputs:
        projected = allow_reference_id_projection and not output.reference_id
        if (graph.reference != output.reference or graph.observations() != observations or
                (graph.reference_id != output.reference_id and not projected)):
            raise ValueError("captured input, donor, or output changes named observations or reference")


def origin_label(old, donor):
    if old and donor:
        return "shared"
    if old:
        return "old_only"
    if donor:
        return "donor_only"
    raise ValueError("output entity has no old or donor preimage")


def origins(rows):
    table = {domain: [] for domain in DOMAINS}
    maps = {side: [] for side in ("old_edge", "donor_edge")}
    for row in rows:
        if row[0] in maps:
            if len(row) != 3:
                raise ValueError("invalid projected input edge row")
            local_id, output_id = map(natural, row[1:])
            lookup = maps[row[0]]
            if local_id != len(lookup):
                raise ValueError("input edge mapping omits, duplicates, or reorders IDs")
            lookup.append(output_id)
            continue
        if len(row) != 4 or row[0] not in table:
            raise ValueError("invalid union origin row")
        values = table[row[0]]
        local_id, old, donor = map(natural, row[1:])
        if local_id != len(values):
            raise ValueError("union origins omit, duplicate, or reorder entity IDs")
        values.append((origin_label(old, donor), old, donor))
    return table, maps


def projected_counts(source, after, edges):
    """Derive topological node/group preimages from actual projected edge IDs."""
    if source is None:
        if edges:
            raise ValueError("old edge mapping present without an old Source")
        return {domain: Counter() for domain in DOMAINS}
    if len(edges) != len(source.edges):
        raise ValueError("an input has missing projected edges")
    nodes, groups = {}, {}
    for (parent, group, child), output_id in zip(source.edges, edges):
        if output_id >= len(after.edges):
            raise ValueError("projected edge is absent from the captured union")
        new_parent, new_group, new_child = after.edges[output_id]
        if (nodes.setdefault(parent, new_parent) != new_parent or
            nodes.setdefault(child, new_child) != new_child or
            groups.setdefault((parent, group), (new_parent, new_group)) != (new_parent, new_group)):
            raise ValueError("input edge maps disagree on a node or group projection")
    if len(nodes) != len(source.names) or nodes.get(source.root) != after.root or any(
        source.names[old] != after.names[new] for old, new in nodes.items()
    ):
        raise ValueError("input edge map changes its UA or named node")
    flattened = {(node, group): index for index, (node, group) in enumerate(
        (node, group) for node, keys in enumerate(after.groups) for group in sorted(keys))}
    return {"node": Counter(nodes.values()), "group": Counter(flattened[g] for g in groups.values()),
            "edge": Counter(edges)}


def union(capture, number):
    metadata, rows, digest = capture.command("union", number)
    old = capture.graph(metadata["before"]) if metadata["before"] != "-" else None
    donor, after = (capture.graph(metadata[k]) for k in ("donor_tree", "after"))
    same_inputs(after, donor, *((old,) if old is not None else ()), allow_reference_id_projection=True)
    donor_score = score(metadata) if flag(metadata, "score_available") else None
    if donor_score is not None:
        donor.tree(range(len(donor.edges)))
    all_origins, maps = origins(rows)
    previous = old.extents() if old is not None else dict.fromkeys(DOMAINS, 0)
    admitted, combined = donor.extents(), after.extents()
    if any(natural(metadata[d+"s"]) != combined[d] for d in DOMAINS):
        raise ValueError("union metadata disagrees with output entity counts")
    old_counts = projected_counts(old, after, maps["old_edge"])
    donor_counts = projected_counts(donor, after, maps["donor_edge"])
    summary = {}
    for domain, entries in all_origins.items():
        if (len(entries), sum(row[1] for row in entries), sum(row[2] for row in entries)) != (
            combined[domain], previous[domain], admitted[domain]
        ):
            raise ValueError("union preimage totals disagree with captured graph inventories")
        if any((a, b) != (old_counts[domain][i], donor_counts[domain][i])
               for i, (_, a, b) in enumerate(entries)):
            raise ValueError("native preimage counts differ from checked edge projections")
        counts = Counter(row[0] for row in entries)
        summary[domain] = {key: counts[key] for key in ORIGINS}
        summary[domain]["old_folds"] = sum(max(0, row[1] - 1) for row in entries)
        summary[domain]["donor_folds"] = sum(max(0, row[2] - 1) for row in entries)
    return {"native_record": metadata, "record_sha256": digest, "admitted_donor": donor_score,
            "work": counters(metadata, ("work", "provenance_work", "copy_bytes", "owner_peak_bytes",
                                        "query_peak_bytes", "snapshot_peak_bytes")),
            "reference_sha256": sha256(after.reference).hexdigest(),
            "reference_id_projected": {
                "before": bool(old is not None and old.reference_id != after.reference_id),
                "donor": donor.reference_id != after.reference_id,
            },
            "source_sha256": {"before": old.sha256 if old is not None else None,
                              "donor": donor.sha256, "after": after.sha256},
            "source_entities": {"before": previous, "donor": admitted, "after": combined},
            "origin_counts": summary}


def chart(capture, number, unions):
    metadata, rows, digest = capture.command("chart", number)
    qualification = {key: flag(metadata, key) for key in ("exact", "complete", "verified")}
    source, winner = (capture.graph(metadata[k]) for k in ("source", "winner"))
    same_inputs(source, winner)
    edges = []
    for row in rows:
        if len(row) != 2 or row[0] != "edge":
            raise ValueError("invalid chart choice row")
        edges.append(natural(row[1]))
    corresponding = {}
    shape, counts, leaves, source_topology = source.tree(edges, corresponding)
    _, _, _, winner_topology = winner.tree(range(len(winner.edges)), corresponding)
    topology = shape[source.root]
    if source_topology != winner_topology:
        raise ValueError("chosen Source edges do not reconstruct the captured winner")
    widths = Counter((parent, group) for parent, group, _ in source.edges)
    selected = []
    for identifier in edges:
        parent, group, child = source.edges[identifier]
        selected.append({"edge": identifier, "parent": parent, "group": group, "child": child,
                         "group_alternatives": widths[parent, group],
                         "named_observations_below": counts[child],
                         "child_topology_sha256": shape[child].hex()})
    provenance = []
    for command_id, row in unions.items():
        if row["source_sha256"]["after"] != source.sha256:
            continue
        _, rows, record_hash = capture.command("union", command_id)
        if record_hash != row["record_sha256"]:
            raise ValueError("union capture changed during analysis")
        counts, maps = origins(rows)
        entries = counts["edge"]
        selected_ids = set(edges)
        original = {}
        for name, mapping in maps.items():
            reverse = defaultdict(list)
            for input_id, after_id in enumerate(mapping):
                if after_id in selected_ids:
                    reverse[after_id].append(input_id)
            original[name] = reverse
        distribution = Counter()
        chosen = []
        for identifier in edges:
            label, old, donor = entries[identifier]
            distribution[label] += 1
            chosen.append({"edge": identifier, "origin": label, "old_preimages": old, "donor_preimages": donor,
                           "old_edges": original["old_edge"][identifier],
                           "donor_edges": original["donor_edge"][identifier]})
        provenance.append({"union_id": command_id, "selected_edge_counts": {k: distribution[k] for k in ORIGINS},
                           "selected_origins": chosen})
    return {"native_record": metadata, "record_sha256": digest, "reported_winner": score(metadata),
            "qualification": qualification,
            "work": counters(metadata, ("work", "preparation_work", "search_work", "materialization_work",
                                        "states", "combinations", "extension_generation", "extensions",
                                        "extension_mapping_work", "extension_remap_work", "extension_repair_work",
                                        "extension_reused_nodes", "extension_repaired_nodes",
                                        "extension_skipped_products")),
            "source_sha256": source.sha256, "winner_sha256": winner.sha256,
            "physical_topology_sha256": topology.hex(), "named_observations": leaves,
            "selected_edges": selected, "matched_union_edge_provenance": provenance}


def compare_chart_scores(unions, charts):
    exact = {}
    for chart_row in charts.values():
        if all(chart_row["qualification"].values()):
            key = chart_row["source_sha256"]
            total = chart_row["reported_winner"]["TOTAL"]
            if exact.setdefault(key, total) != total:
                raise ValueError("qualified charts disagree on the same Source TOTAL")
    for chart_row in charts.values():
        qualified = all(chart_row["qualification"].values())
        total = chart_row["reported_winner"]["TOTAL"] if qualified else None
        for matched in chart_row["matched_union_edge_provenance"]:
            joined = unions[matched["union_id"]]
            previous = joined["source_sha256"]["before"]
            old = exact.get(previous)
            donor_row = joined["admitted_donor"]
            donor = donor_row["TOTAL"] if donor_row is not None else None
            inputs = [value for value in (old, donor) if value is not None]
            if total is not None and inputs and total > min(inputs):
                raise ValueError("qualified union chart is worse than a known input value")
            comparable = donor is not None and (old is not None or previous is None)
            matched["score_comparison"] = {
                "old_exact_TOTAL": old,
                "admitted_donor_TOTAL": donor,
                "qualified_chart_TOTAL": total,
                "gain_over_old": old - total if total is not None and old is not None else None,
                "gain_over_donor": donor - total if total is not None and donor is not None else None,
                "gain_over_best_input": min(inputs) - total if total is not None and comparable else None,
            }


def arc_count(metadata, key):
    arcs = [tuple(map(natural, entry.split(":"))) for entry in metadata[key].split(",")]
    if not 1 <= len(arcs) <= 4 or any(len(a) != 3 or a[1] == a[2] for a in arcs) or (
        len({a[0] for a in arcs}) != len(arcs)
    ):
        raise ValueError("invalid native SPR arc list")
    return len(arcs)


def trace(capture, unions, charts):
    if not capture.path("trace.tsv").exists():
        return None
    payload = capture.payload("trace.tsv")
    torn = bool(payload and not payload.endswith(b"\n"))
    complete_rows = payload[:payload.rfind(b"\n")+1] if torn else payload
    records = [{"type": row[0], "fields": record(row)} for row in tsv(complete_rows, capture.max_records)]
    kinds = Counter(row["type"] for row in records)
    if records and (records[0]["type"] != "trace" or records[0]["fields"]["version"] != "1" or kinds["trace"] != 1):
        raise ValueError("invalid native trace header")
    donors, intents = {}, {}
    sealed = False
    for index, item in enumerate(records):
        kind, data = item["type"], item["fields"]
        if kind == "add_intent":
            number = natural(data["id"])
            if number in intents:
                raise ValueError("repeated native union intent")
            intents[number] = data
            if number in unions:
                receipt = unions[number]["native_record"]
                if any(data[key] != receipt[key] for key in ("donor", "merger_generation", "before_revision")):
                    raise ValueError("native union intent disagrees with its committed receipt")
        elif kind == "add_failed":
            number = natural(data["id"])
            if number not in intents or number in unions:
                raise ValueError("native add failure disagrees with its intent and receipt")
        elif kind == "donor":
            identity = natural(data["id"])
            receipt = unions[natural(data["union"])]
            baseline = receipt["native_record"]
            if (identity in donors or baseline["role"] != "baseline" or
                    natural(baseline["donor"]) != identity or baseline["donor_tree"] != data["baseline"] or
                    score(data) != receipt["admitted_donor"] or
                    any(data[k] != baseline[k] for k in ("stage", "sample", "seed"))):
                raise ValueError("native donor binding disagrees with its baseline union")
            donors[identity] = {"initial": score(data), "current": score(data), "moves": 0, "neutral": 0,
                                "strict": 0, "normalized": 0, "events": 0, "removed_arcs": 0,
                                "added_arcs": 0, "baseline_union": natural(data["union"]), "endpoint": None}
        elif kind in ("move", "normalize"):
            current = donors[natural(data["donor"])]
            before, after = score(data, "before_TOTAL", "before_ua"), score(data)
            current["events"] += 1
            if (current["endpoint"] is not None or natural(data["event"]) != current["events"] or
                    before != current["current"]):
                raise ValueError("native donor events reorder or change their CURRENT score basis")
            if kind == "move":
                current["moves"] += 1
                neutral = flag(data, "neutral")
                if (natural(data["ordinal"]) != current["moves"] or after["TOTAL"] > before["TOTAL"] or
                        neutral != (after["TOTAL"] == before["TOTAL"]) or (neutral and not natural(data["pulse"]))):
                    raise ValueError("native move score, phase, or ordinal disagrees")
                current["neutral" if neutral else "strict"] += 1
                current["removed_arcs"] += arc_count(data, "removed")
                current["added_arcs"] += arc_count(data, "added")
            else:
                current["normalized"] += 1
                if natural(data["ordinal"]) != current["normalized"] or before != after:
                    raise ValueError("native normalization changed score or ordinal")
            current["current"] = after
        elif kind == "endpoint":
            identity = natural(data["donor"])
            current = donors[identity]
            if (current["endpoint"] is not None or not flag(data, "complete") or
                    natural(data["accepted"]) != current["moves"] or
                    natural(data["normalized"]) != current["normalized"] or score(data) != current["current"]):
                raise ValueError("native donor endpoint disagrees with its event prefix")
            ordinal = natural(data["union"])
            if ordinal:
                receipt = unions[ordinal]
                end = receipt["native_record"]
                if (end["role"] != "endpoint" or natural(end["donor"]) != identity or
                        end["donor_tree"] != data["endpoint"] or receipt["admitted_donor"] != score(data) or
                        data["disposition"] != "added"):
                    raise ValueError("native endpoint binding disagrees with its admitted union")
            else:
                if data["disposition"] != "unchanged" or current["events"]:
                    raise ValueError("native endpoint claims an unrecorded union")
                saved = capture.graph(data["endpoint"])
                bound = unions[current["baseline_union"]]["native_record"]["donor_tree"]
                baseline = capture.graph(bound)
                same_inputs(baseline, saved)
                corresponding = {}
                _, _, _, left = baseline.tree(range(len(baseline.edges)), corresponding)
                _, _, _, right = saved.tree(range(len(saved.edges)), corresponding)
                if left != right:
                    raise ValueError("unchanged endpoint differs from the captured baseline topology")
            current["endpoint"] = data
        elif kind == "seal":
            artifact_ids = sorted([*unions, *charts])
            donor_ids = sorted(set(donors) | {natural(row["native_record"]["donor"]) for row in unions.values()})
            if (index != len(records)-1 or torn or kinds["capture_refused"] or kinds["add_failed"] or
                    data["status"] != "complete" or intents.keys() != unions.keys() or
                    artifact_ids != list(range(1, len(artifact_ids)+1)) or
                    donor_ids != list(range(1, len(donor_ids)+1)) or
                    len(artifact_ids) != natural(data["artifacts"]) or len(donor_ids) != natural(data["donors"]) or
                    any(current["endpoint"] is None for current in donors.values())):
                raise ValueError("native trace seal disagrees with artifact and donor inventory")
            sealed = True
        elif kind not in ("trace", "capture_refused"):
            raise ValueError(f"unknown native trace record {kind!r}")
    for summary in donors.values():
        summary["TOTAL_gain"] = summary["initial"]["TOTAL"] - summary["current"]["TOTAL"]
    return {"sha256": sha256(payload).hexdigest(), "sealed": sealed, "torn_tail": torn,
            "intents_without_receipt": sorted(intents.keys()-unions.keys()),
            "record_counts": dict(kinds), "donors": donors, "records": records}


def inspect(capture):
    unions = {i: union(capture, i) for i in capture.ids("union")}
    charts = {i: chart(capture, i, unions) for i in capture.ids("chart")}
    compare_chart_scores(unions, charts)
    trace_data = trace(capture, unions, charts)
    if not unions and not charts and trace_data is None:
        raise ValueError("directory has no native grammar capture")
    return {
        "format": "larch3.grammar_union_fingerprint.v1",
        "scope": "captured native topology and edge preimages",
        "trace": trace_data,
        "unions": unions,
        "charts": charts,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("capture", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--max-input-bytes", type=natural, default=256 << 20,
                        help="maximum bytes per native artifact (default %(default)s)")
    parser.add_argument("--max-records", type=natural, default=1_000_000,
                        help="maximum records per sidecar or entities per graph (default %(default)s)")
    args = parser.parse_args()
    if not 0 < args.max_input_bytes < sys.maxsize or not args.max_records:
        parser.error("limits must be positive and fit the host")
    try:
        result = inspect(Capture(args.capture, args.max_input_bytes, args.max_records))
        with args.output.open("x") as out:
            json.dump(result, out, indent=2, ensure_ascii=True)
            out.write("\n")
    except (KeyError, OSError, TypeError, ValueError) as failure:
        print(f"grammar_union_fingerprint: {failure}", file=sys.stderr)
        return 2
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
