#!/usr/bin/env python3
"""Independent tiny response-artifact/frontend controls; Root alone runs Native."""
import argparse
import hashlib
import importlib.util
import json
from pathlib import Path
import re
import subprocess
import tempfile
import types

_spec = importlib.util.spec_from_file_location(
    "propagated_response_machine",
    Path(__file__).parents[1] / "machine_session_original" / "machine_session.py")
machine = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(machine)
require = machine.require
NONE = machine.U64
DNA = "ACGT"
EXPECTED_REFERENCE = "AAAAAC"
EXPECTED_LEAVES = {"a": "AAAACA", "b": "AAAACA", "c": "CCCACC",
                   "d": "CCCACC", "outside": "AAAACA"}
ARTIFACT_LIMIT = 2 << 20


def records(body):
    result = []
    for line in body.splitlines():
        tokens = line.decode("ascii").split()
        require(tokens, "empty public record")
        fields = {}
        for token in tokens[1:]:
            require(re.fullmatch(r"[A-Za-z_][A-Za-z_0-9]*=[^\s]+", token),
                    "malformed public token: " + token)
            key, value = token.split("=", 1)
            require(key not in fields, "duplicate public field: " + key)
            fields[key] = value
        result.append((tokens[0], fields))
    return result


def rows(body, prefix):
    result = []
    for line in body.splitlines():
        if line.startswith(prefix.encode("ascii")):
            fields = {}
            for key, value in re.findall(rb"([A-Za-z_][A-Za-z_0-9]*)=([^\s]+)", line):
                key, value = key.decode("ascii"), value.decode("ascii")
                require(key not in fields, "duplicate stdout field " + key)
                fields[key] = value
            result.append(fields)
    return result


def row(body, prefix):
    found = rows(body, prefix)
    require(len(found) == 1, "expected one public row: " + prefix)
    return found[0]


def number(record, name):
    require(name in record and re.fullmatch(r"[0-9]+", record[name]),
            "missing/noninteger public field " + name)
    value = int(record[name])
    require(value <= NONE, "public uint64 overflow: " + name)
    return value


def flag(record, name):
    value = number(record, name)
    require(value in (0, 1), "nonboolean public field " + name)
    return value


def equal(record, name, expected):
    require(record.get(name) == str(expected),
            "%s expected %s, got %s" % (name, expected, record.get(name)))


def invoke(c, label, command, success=True):
    argv = [str(value) for value in command]
    result = subprocess.run(argv, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                            timeout=c.timeout)
    (c.directory / (label + ".stdout")).write_bytes(result.stdout)
    (c.directory / (label + ".stderr")).write_bytes(result.stderr)
    (c.directory / (label + ".json")).write_text(
        json.dumps({"argv": argv, "exit_code": result.returncode}, indent=2) + "\n")
    require(result.returncode == 0 if success else result.returncode > 0,
            "unexpected owned child status: " + label)
    return result.stdout


def arguments(c, *extra):
    require(len(extra) % 2 == 0, "authored flag without value")
    options = dict(zip(c.common[::2], c.common[1::2]))
    options.update(zip(extra[::2], extra[1::2]))
    return tuple(value for pair in options.items() for value in pair)


def fixture_basis(body):
    summary = row(body, "propagation_fixture ")
    reference = row(body, "propagation_reference ")["sequence"]
    require(reference == EXPECTED_REFERENCE, "fixture original reference changed")
    leaves = {}
    names = {}
    for leaf in rows(body, "propagation_leaf "):
        ident = number(leaf, "witness_runtime")
        require(ident != NONE and ident not in leaves, "duplicate/invalid fixture leaf runtime")
        name = bytes.fromhex(leaf["name_hex"]).decode("ascii")
        require(name not in names and name in EXPECTED_LEAVES, "unknown/duplicate original name")
        require(leaf["sequence"] == EXPECTED_LEAVES[name], "fixture original raw observation changed")
        leaves[ident] = name
        names[name] = leaf["sequence"]
    require(names == EXPECTED_LEAVES, "fixture original named observations incomplete")
    equal(summary, "sites", len(reference))
    basis = types.SimpleNamespace(reference=reference, sequences=names, leaf_ids=leaves,
                                  source_root=number(summary, "source_root"),
                                  witness_root=number(summary, "witness_root"))
    # Explicit original W carrier: ((c,d),a,b), plus outside at whole root.
    root_values = []
    for site in range(len(reference)):
        cc = [sum(int(state != DNA.index(names[name][site])) for name in ("c", "d"))
              for state in range(4)]
        root_values.append([
            min(cc[other] + int(state != other) for other in range(4)) +
            sum(int(state != DNA.index(names[name][site])) for name in ("a", "b"))
            for state in range(4)])
    total, ua = contextual_score(basis, root_values, with_ua=True)
    equal(summary, "total", total)
    equal(summary, "actual_ua", ua)
    return basis


def original_classes(basis):
    classes = {}
    for site, reference in enumerate(basis.reference):
        key = (reference, tuple(basis.sequences[name][site] for name in sorted(basis.sequences)))
        classes.setdefault(key, []).append(site)
    return tuple(tuple(sites) for sites in classes.values())


def contextual_score(basis, local_values, with_ua=False):
    total = ua = 0
    for site, values in enumerate(local_values):
        outside = DNA.index(basis.sequences["outside"][site])
        reference = DNA.index(basis.reference[site])
        whole = [min(values[other] + int(state != other) for other in range(4)) +
                 int(state != outside) for state in range(4)]
        closed = [whole[state] + int(state != reference) for state in range(4)]
        best = min(closed)
        chosen = reference if closed[reference] == best else closed.index(best)
        total += best
        ua += int(chosen != reference)
    return (total, ua) if with_ua else total


def endpoint_signature(basis, endpoint, nodes):
    size = number(endpoint, "nodes")
    require(0 < size <= 64 and len(nodes) == size, "incomplete/beyond-bound local topology")
    root = number(endpoint, "root")
    require(root < size, "local root outside slots")
    active = {ident for ident, node in nodes.items() if flag(node, "active")}
    require(root in active and number(nodes[root], "parent") == NONE, "inactive/nonroot local root")
    children = {}
    names = {}
    for ident in active:
        node = nodes[ident]
        choices = []
        previous = NONE
        child = number(node, "first")
        while child != NONE:
            require(child in active and child not in choices, "invalid/cyclic child list")
            require(number(nodes[child], "parent") == ident and
                    number(nodes[child], "previous") == previous, "broken parent/sibling link")
            choices.append(child)
            previous, child = child, number(nodes[child], "next")
        require(len(choices) == number(node, "children") and previous == number(node, "last"),
                "incomplete local child list")
        children[ident] = choices
        leaf = number(node, "witness_leaf")
        if choices:
            require(leaf == NONE, "internal slot claims original leaf identity")
        else:
            require(leaf in basis.leaf_ids, "unknown original witness leaf")
            names[ident] = basis.leaf_ids[leaf]
    require(set(names.values()) == {"a", "b", "c", "d"} and len(names) == 4,
            "endpoint does not preserve exact carrier named leaves")
    order, visited = [], set()

    def visit(ident):
        require(ident not in visited, "endpoint is cyclic/shared rather than a tree")
        visited.add(ident)
        for child in children[ident]:
            visit(child)
        order.append(ident)

    visit(root)
    require(visited == active, "disconnected active endpoint slots")
    masks, minima, root_values = [], [], []
    infinity = size + 1
    for site in range(len(basis.reference)):
        values = {}
        for ident in order:
            if not children[ident]:
                observed = DNA.index(basis.sequences[names[ident]][site])
                values[ident] = [0 if state == observed else infinity for state in range(4)]
            else:
                values[ident] = [
                    sum(min(values[child][other] + int(state != other) for other in range(4))
                        for child in children[ident]) for state in range(4)]
        response = values[root]
        best = min(response)
        require(best < infinity, "no finite endpoint assignment")
        masks.append(sum(1 << state for state in range(4) if response[state] == best))
        minima.append(best)
        root_values.append(response)
    return tuple(masks), tuple(minima), contextual_score(basis, root_values)


def parse_artifact(data, basis, *, mode=1, bindings=None):
    require(isinstance(data, bytes) and len(data) <= ARTIFACT_LIMIT and data.endswith(b"\n"),
            "artifact extent/framing")
    stream = records(data)
    at = 0

    def take(prefix):
        nonlocal at
        require(at < len(stream) and stream[at][0] == prefix,
                "expected artifact record " + prefix)
        record = stream[at][1]
        at += 1
        return record

    header = take("native_context_response_file")
    equal(header, "version", 1);equal(header, "mode", mode);equal(header, "roots", 1)
    equal(header, "inside_scope", "aggregate_local_minimum");equal(header, "whole_receipt", 0)
    source_slot, witness_slot = number(header, "source_slot"), number(header, "witness_slot")
    require(source_slot != witness_slot and source_slot != NONE and witness_slot != NONE,
            "Source/Witness artifact handle separation")
    require(number(header, "source_generation") < NONE and
            number(header, "witness_generation") < NONE, "artifact generation binding")
    if bindings is not None:
        for name, value in bindings.items():
            equal(header, name, value)
    source = take("source_root")
    equal(source, "ordinal", 0);equal(source, "runtime_id", basis.source_root)
    endpoints = []
    total_classes = total_sites = total_nodes = 0
    while at < len(stream) and stream[at][0] == "endpoint":
        endpoint = take("endpoint")
        index = len(endpoints)
        equal(endpoint, "id", index);equal(endpoint, "native_index", index)
        equal(endpoint, "carrier", basis.witness_root);equal(endpoint, "columns", len(basis.reference))
        require(number(endpoint, "origin") in ((0,) if index == 0 else (1, 2, 3)),
                "final endpoint origin/index provenance")
        start = number(endpoint, "start")
        require((start < 8 or (index == 0 and start == NONE)) and number(endpoint, "stop") <= 11,
                "endpoint restart/stop provenance")
        for name in ("completed", "complete_neighborhood", "sampled_no_gain"):
            flag(endpoint, name)
        for name in ("step", "seed", "separation"):
            number(endpoint, name)
        nodes = {}
        for ident in range(number(endpoint, "nodes")):
            node = take("node");equal(node, "endpoint", index);equal(node, "id", ident)
            for name in ("parent", "first", "last", "previous", "next", "children", "witness_leaf"):
                number(node, name)
            flag(node, "active");nodes[ident] = node
        masks, minima, contextual = endpoint_signature(basis, endpoint, nodes)
        equal(endpoint, "inside_B", sum(minima));equal(endpoint, "contextual_Q", contextual)
        expected = original_classes(basis)
        class_count = number(endpoint, "classes")
        require(class_count == len(expected), "full original class extent")
        cells, assigned = {}, set()
        for ordinal in range(class_count):
            cell = take("class");equal(cell, "endpoint", index);equal(cell, "original_class", ordinal)
            representative = number(cell, "representative_site")
            require(1 <= representative <= len(basis.reference), "original representative coordinate")
            members = next((sites for sites in expected if representative - 1 in sites), None)
            require(members is not None and members not in assigned and members[0] + 1 == representative,
                    "duplicate/nonfirst original class representative")
            assigned.add(members)
            equal(cell, "weight", len(members))
            equal(cell, "reference", DNA.index(basis.reference[representative - 1]))
            equal(cell, "mask", masks[representative - 1])
            require(all(masks[site] == number(cell, "mask") and minima[site] == minima[members[0]]
                        for site in members), "class response not exact across original sites")
            cells[ordinal] = (cell, members)
        weighted = sum(number(cell, "weight") * minima[members[0]]
                       for cell, members in cells.values())
        equal(endpoint, "inside_B", weighted)
        for site in range(1, len(basis.reference) + 1):
            mapping = take("site");equal(mapping, "endpoint", index);equal(mapping, "original_site", site)
            original_class = number(mapping, "original_class")
            require(original_class in cells and site - 1 in cells[original_class][1],
                    "incorrect original-site to class mapping")
        end = take("endpoint_end");equal(end, "id", index);equal(end, "complete", 1)
        endpoints.append(endpoint)
        total_classes += class_count;total_sites += len(basis.reference);total_nodes += len(nodes)
    region = take("region")
    equal(region, "ordinal", 0);equal(region, "source_root", basis.source_root)
    if mode:
        equal(region, "carrier", basis.witness_root)
    equal(region, "requested", len(endpoints));equal(region, "captured", len(endpoints))
    if mode:
        equal(region, "completed", 1)
    else:
        flag(region, "completed")
        equal(region, "work", 0);equal(region, "copies", 0)
    equal(region, "refused", 0)
    number(region, "work");number(region, "copies")
    footer = take("response_end")
    equal(footer, "scope", "delivery_only");equal(footer, "complete", 1)
    equal(footer, "primary_family_published", 1);flag(footer, "primary_completed")
    equal(footer, "endpoints", len(endpoints));equal(footer, "classes", total_classes)
    equal(footer, "sites", total_sites)
    require(at == len(stream), "trailing artifact records")
    require(bool(endpoints) if mode else not endpoints, "wrong search endpoint presence for mode")
    return types.SimpleNamespace(header=header, endpoints=endpoints, footer=footer,
                                 classes=total_classes, sites=total_sites, nodes=total_nodes)


def reject_mutation(data, basis):
    def rejected(value):
        try:
            parse_artifact(value, basis)
        except machine.Failure:
            return
        raise machine.Failure("independent artifact parser accepted corrupted endpoint")
    rejected(data[:data.rfind(b"response_end ")])
    changed, count = re.subn(rb"(inside_B=)([0-9]+)",
                            lambda match: match[1] + str(int(match[2]) + 1).encode(), data, count=1)
    require(count == 1, "no endpoint for baseline mutation control");rejected(changed)
    changed, count = re.subn(rb"( mask=)[0-9]+", rb"\g<1>0", data, count=1)
    require(count == 1, "no class for mask mutation control");rejected(changed)


def objects(body, count):
    equal(row(body, "objects "), "graphs", count)


def family_receipt(body, capture=False):
    receipt = row(body, "chart_enrich F ")
    for name in ("accepted", "published", "family_published", "family_available",
                 "contains_checked_witness"):
        equal(receipt, name, 1)
    for name in ("whole_total_available", "whole_verified", "family_optimum_available",
                 "source_bound_available", "original_source_membership_available"):
        equal(receipt, name, 0)
    equal(receipt, "response_file_requested", int(capture))
    return receipt


def verify_family(c, label, path):
    invoke(c, label, [c.helper, "--verify-family", path])


def command(basis, arity=(), path=None, mode=1, name="F", symbolic=False):
    arguments_ = [name, "S", "W", machine.quoted(str(basis.source_root)),
                  "seed" if symbolic else "7", "mode" if symbolic else str(mode)]
    arguments_.extend(("starts", "variants")[:len(arity)] if symbolic else map(str, arity))
    if path is not None:
        arguments_.append(machine.quoted(path))
    return ("chart_enrich(" + ",".join(arguments_) + ");\n").encode()


def load_pair(source, witness):
    return machine.native_load("S", source) + machine.native_load("W", witness)


def script_case(c, label, source, witness, basis, *, arity=(2, 1), capture=False,
                mode=1, extra=(), existing=None, symbolic=False):
    family = c.directory / (label + "-family.pb")
    artifact = c.directory / (label + "-responses.txt")
    if existing is not None:
        artifact.write_bytes(existing)
    script = c.directory / (label + ".script")
    constants = (("const seed=7; const mode=%d; const starts=%d; const variants=%d;\n" %
                  (mode, arity[0] if arity else 2, arity[1] if len(arity) > 1 else 1)).encode()
                 if symbolic else b"")
    script.write_bytes(constants + load_pair(source, witness) + command(basis, arity, artifact if capture else None, mode, symbolic=symbolic) +
                       b"drop(S); drop(W); validate(F);\n" + machine.save("F", family) + b"objects;\n")
    body = invoke(c, label, [c.executable, "--workers", "1", "--script", script,
                            "--script-mode", "submission", *arguments(c, *extra)])
    receipt = family_receipt(body, capture)
    objects(body, 1);verify_family(c, label + "-independent-family", family)
    return body, receipt, family, artifact


def complete_file(receipt, artifact, basis, body, mode=1):
    equal(receipt, "response_requested", int(bool(mode)))
    equal(receipt, "response_admitted", int(bool(mode)))
    for name in ("response_file_opened", "response_file_sealed", "response_file_published", "response_file_complete",
                 "response_file_owners_retired"):
        equal(receipt, name, 1)
    equal(receipt, "response_file_refused", 0)
    equal(receipt, "response_file_owner_current_bytes", 0)
    data = artifact.read_bytes()
    require(len(data) <= number(receipt, "response_file_limit_bytes"), "file escaped captured bytes")
    equal(receipt, "response_file_accepted_bytes", len(data))
    equal(receipt, "response_file_written_bytes", len(data))
    bindings = {name: number(receipt, name) for name in
                ("source_slot", "source_generation", "witness_slot", "witness_generation")}
    result = parse_artifact(data, basis, mode=mode, bindings=bindings)
    equal(receipt, "response_file_endpoints", len(result.endpoints))
    equal(receipt, "response_file_classes", result.classes)
    equal(receipt, "response_file_sites", result.sites)
    equal(receipt, "response_file_nodes", result.nodes)
    equal(result.footer, "primary_completed", flag(receipt, "completed"))
    regional = row(body, "chart_enrich_region F ")
    equal(regional, "response_enabled", int(bool(mode)))
    equal(regional, "response_captured", len(result.endpoints))
    equal(regional, "response_sink_calls", len(result.endpoints))
    equal(regional, "response_owner_current_bytes", 0)
    equal(regional, "response_scratch_current_bytes", 0)
    if mode:
        equal(regional, "response_completed", 1)
        equal(regional, "response_requested", len(result.endpoints))
        equal(regional, "response_classes", len(original_classes(basis)))
        equal(regional, "response_original_columns", len(basis.reference))
        equal(regional, "response_masks", len(original_classes(basis)) * len(result.endpoints))
        equal(regional, "response_owners_retired", 1)
        for name in ("response_refused", "response_invalid", "response_cancelled"):
            equal(regional, name, 0)
        require(0 < number(regional, "response_work") <= number(receipt, "response_work_limit"),
                "native response delivery work escaped its own allowance")
    else:
        equal(regional, "response_work", 0)
        equal(regional, "response_masks", 0)
    return data


def arity_and_optional_controls(c, source, witness, basis):
    for ordinal, arity in enumerate(((), (2,), (2, 1))):
        literal_bytes = None
        for symbolic in (False, True):
            label = "arity-%d-%s" % (ordinal, "constants" if symbolic else "literals")
            _body, off, before, _unused = script_case(c, label + "-off", source, witness, basis,
                                                    arity=arity, symbolic=symbolic)
            for name in ("response_requested", "response_file_opened", "response_file_published",
                         "response_file_accepted_bytes", "response_file_written_bytes",
                         "response_file_format_work", "response_file_copy_bytes", "response_file_reserved_bytes"):
                equal(off, name, 0)
            body, on, after, artifact = script_case(c, label + "-on", source, witness, basis,
                                                    arity=arity, capture=True, symbolic=symbolic)
            current_bytes = before.read_bytes()
            require(current_bytes == after.read_bytes(), "capture changed family for numeric arity/expression form")
            if symbolic:
                require(current_bytes == literal_bytes, "named numeric constants changed literal-policy family")
            else:
                literal_bytes = current_bytes
            data = complete_file(on, artifact, basis, body)
            if ordinal == 2 and not symbolic:
                reject_mutation(data, basis)
    _body, small, family, artifact = script_case(
        c, "optional-small-bytes", source, witness, basis, capture=True,
        extra=("--enrich-response-bytes", "1"))
    equal(small, "response_file_limit_bytes", 1)
    equal(small, "response_file_refused", 1);equal(small, "response_file_published", 0)
    require(not artifact.exists(), "below-buffer refusal published a final artifact")
    sentinel = b"independent existing destination remains byte-exact\n"
    _body, exists, _family, artifact = script_case(
        c, "optional-existing-path", source, witness, basis, capture=True, existing=sentinel)
    require(artifact.read_bytes() == sentinel, "optional response replaced existing destination")
    equal(exists, "response_file_refused", 1);equal(exists, "response_file_published", 0)
    body, zero, _family, artifact = script_case(
        c, "mode-zero-no-search", source, witness, basis, capture=True, mode=0,
        extra=("--enrich-feedback-response", "on"))
    require(artifact.exists(), "healthy mode0 path omitted explicit delivery artifact")
    complete_file(zero, artifact, basis, body, mode=0)
    equal(zero, "local_outcomes", 0)


def framed_controls(c, source, witness, basis):
    artifact = c.directory / "framed-responses.txt"
    family, after = c.directory / "framed-family.pb", c.directory / "framed-family-retired.pb"
    with machine.Session(c, "framed-capture", arguments(c)) as session:
        session.ready()
        body = machine.done(session.request(0, load_pair(source, witness) + b"objects;\n", True),
                            ok=True, committed=3)
        objects(body, 2)
        payload = command(basis, (2, 1), artifact) + b"validate(F);\n" + machine.save("F", family) + b"objects;\n"
        body = machine.done(session.request(1, payload, True), ok=True, committed=4)
        complete_file(family_receipt(body, True), artifact, basis, body);objects(body, 3)
        body = machine.done(session.request(2, b"drop(S); drop(W); validate(F);\n" +
                                          machine.save("F", after) + b"objects;\n", True),
                            ok=True, committed=5)
        objects(body, 1);session.finish()
    require(family.read_bytes() == after.read_bytes(), "retiring inputs changed owned family")
    verify_family(c, "framed-independent-family", after)
    with machine.Session(c, "malformed-tail", arguments(c)) as session:
        session.ready()
        machine.done(session.request(0, load_pair(source, witness), True), ok=True, committed=2)
        root = machine.quoted(str(basis.source_root))
        for i, tail in enumerate(('"bad",2', '2,"bad",1', '2,1,"bad",9', '2,1,9', '"-"')):
            payload = ("chart_enrich(rejected,S,W," + root + ",7,1," + tail + ");\n").encode()
            machine.done(session.request(2*i+1, payload, True), ok=False, committed=0)
            body = machine.done(session.request(2*i+2, b"objects;\n"), ok=True, committed=1)
            objects(body, 2)
        session.finish()


def feedback_controls(c, source, witness):
    for mode in ("off", "observe"):
        family = c.directory / ("feedback-" + mode + "-family.pb")
        script = c.directory / ("feedback-" + mode + ".script")
        script.write_bytes(load_pair(source, witness) + b"merger_begin(M,S);\n" +
                           b"merger_enrich(F,B,M,W,7,1,1,3); merger_retire(M); drop(S); drop(W); validate(F,B);\n" +
                           machine.save("F", family) + b"objects;\n")
        body = invoke(c, "feedback-" + mode, [c.executable, "--workers", "1", "--script", script,
                     "--script-mode", "submission", *arguments(c, "--enrich-global-feedback", mode,
                                                               "--enrich-feedback-response", "on")])
        verify_family(c, "feedback-" + mode + "-independent-family", family)
        policy = row(body, "merger_enrich_policy F ")
        equal(policy, "global_feedback", mode);equal(policy, "response_enabled", 1)
        summary = row(body, "merger_enrich F ")
        if mode == "off":
            equal(policy, "response_effective", 0)
            equal(summary, "feedback_attempts", 0)
            equal(summary, "feedback_baseline_attempted", 0)
            for observed in rows(body, "merger_enrich_response "):
                equal(observed, "attempted", 0)
                equal(observed, "available", 0)
                equal(observed, "work", 0)
            continue
        equal(policy, "response_effective", 1)
        # Captured typed option, independently of comparison availability.
        equal(summary, "feedback_response_enabled", 1)
        response_rows = rows(body, "merger_enrich_response ")
        require(response_rows, "observe omitted response diagnostics")
        prime_rows = [observed for observed in response_rows if flag(observed, "baseline_prime")]
        require(prime_rows, "observe omitted baseline-prime diagnostic")
        for prime in prime_rows:
            equal(prime, "ordinal", NONE)
        for observed in response_rows:
            equal(observed, "scope", "historical_checkpoint_functions")
            equal(observed, "whole_score_authority", "none")
            for name in ("baseline_prime", "attempted", "available", "complete", "baseline_available",
                         "source_bound", "pattern_bound", "capped", "cancelled"):
                flag(observed, name)
            for name in ("before_rows", "after_rows", "new_profiles", "cheaper_profiles",
                         "propagated_slots", "blocked_parents", "preferences", "work", "bytes"):
                number(observed, name)
            require(number(observed, "work") <= number(policy, "response_max_work"),
                    "response diagnostic escaped captured work")
            # Unavailable payloads are not interpreted as zero novelty/equality.
        decisions = rows(body, "merger_enrich_feedback ")
        require(decisions, "observe omitted feedback-decision diagnostics")
        for decision in decisions:
            available = flag(decision, "response_available")
            preferred = flag(decision, "response_preferred")
            equal(decision, "response_preferred", 0)
            equal(decision, "response_preferences", 0)
            require(not preferred or available, "unavailable response became a preference")
            if preferred:
                require(number(decision, "response_preferences") > 0, "preferred response has no suggested roots")


def invalid_cli(c):
    script = c.directory / "empty.script";script.write_text("objects;\n")
    for i, extra in enumerate((("--enrich-response-bytes", "0"),
                               ("--enrich-feedback-response", "invalid"))):
        body = invoke(c, "invalid-cli-%d" % i,
                      [c.executable, "--script", script, "--script-mode", "submission", *extra], False)
        require(not rows(body, "objects "), "invalid CLI executed script")
        with machine.Session(c, "invalid-session-%d" % i, extra) as session:
            session.unframed_refusal()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--executable", required=True)
    parser.add_argument("--fixture-helper", required=True)
    parser.add_argument("--owned-directory", type=Path)
    parser.add_argument("--io-timeout", type=float, default=180)
    args = parser.parse_args();require(args.io_timeout > 0, "positive host timeout required")
    directory = args.owned_directory
    if directory is None:
        directory = Path(tempfile.mkdtemp(prefix="propagated-response-frontend-original-"))
    else:
        directory.mkdir(parents=True, exist_ok=False)
    print("propagated response frontend evidence:", directory, flush=True)
    common = ("--memory-bytes", str(128 << 20), "--aggregate-bytes", str(16 << 30),
              "--controller-bytes", str(32 << 20), "--working-bytes", str(32 << 20),
              "--score-bytes", str(32 << 20), "--output-bytes", str(128 << 20),
              "--chart-work", "200000000", "--max-node-site-work", "1000000",
              "--enrich-target-leaves", "4:4",
              "--enrich-feedback-owner-bytes", str(256 << 20),
              "--enrich-feedback-role-bytes", str(16 << 20),
              "--enrich-feedback-work", "1000000000",
              "--enrich-feedback-total-work", "2000000000",
              "--enrich-feedback-checkpoints", "2", "--enrich-feedback-every", "1")
    c = types.SimpleNamespace(executable=args.executable, helper=args.fixture_helper,
                              directory=directory, timeout=args.io_timeout, common=common)
    source, witness = directory / "source.pb", directory / "witness.pb"
    basis = fixture_basis(invoke(c, "fixture-writer", [c.helper, "--write-fixtures", source, witness]))
    pins = {str(path): hashlib.sha256(path.read_bytes()).hexdigest() for path in (source, witness)}
    arity_and_optional_controls(c, source, witness, basis)
    framed_controls(c, source, witness, basis)
    feedback_controls(c, source, witness)
    invalid_cli(c)
    require(all(hashlib.sha256(Path(path).read_bytes()).hexdigest() == digest
                for path, digest in pins.items()), "frontend modified original tiny fixtures")
    (directory / "PASS.json").write_text(json.dumps({
        "passed": True, "scope": "full selected-endpoint artifact raw-site math, optional delivery and bounded feedback scope",
        "inputs": pins}, indent=2) + "\n")


if __name__ == "__main__":
    main()
