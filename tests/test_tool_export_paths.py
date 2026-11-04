#!/usr/bin/env python3
"""Nine frozen U299 actual-tool path/copy/publication controls."""
import argparse
import json
import os
from pathlib import Path
import struct
import subprocess
import tempfile

SCORED = bytes.fromhex('0a0e088b0410001800200135000000800a0e08a20410011800200235000040400a0e08b90410011801200335000080400a0e08d004100218002004350000a0400a1708e7041002180120052a07080110001a0101350000c0400a0e08fe04100318002006350000e0400a170895051003180120072a07080110001a01013500000041120a080712066c6561660007120a080612066c6561660006120a080512066c6561660005120a080412066c6561660004120208031202080212020801120208001a06726566006964220141')
MERGE = bytes.fromhex('0a0e088b041000180020013500000080120a080112066c6561660001120208001a06726566006964220141')
MERGED = bytes.fromhex('0a0d0800100018002001350000008012020800120a080112066c65616600011a06726566006964220141')
SCORE_FLAGS = ['--format', 'native', '--storage', 'chain', '--genomes', 'shared', '--workers', '1', '--memory-bytes', '268435456', '--scored-spr', '--scored-spr-workers', '1', '--scored-spr-candidates', '1', '--scored-spr-job-bytes', '16777216', '--scored-spr-max-attempts', '64']
MERGE_FLAGS = ['--mode', 'direct', '--storage', 'chain', '--genomes', 'shared', '--workers', '1', '--samples', '1', '--sample-start', '12', '--sample-seed', '1979', '--moves', '0', '--spr-seed', '2718', '--attempts', '1000', '--source-bytes', '33554432', '--job-bytes', '33554432', '--merge-bytes', '67108864', '--output-bytes', '67108864', '--aggregate-bytes', '268435456']
SUFFIXES = ['.incumbent.pb', '.incumbent.map', '.candidate-0.snapshot.pb', '.candidate-0.spr.tsv', '.candidate-0.fitch.pb', '.candidate-0.fitch.map', '.proposals.tsv', '.selection.tsv', '.merged.pb']
PROPOSALS = 'id\tattempt\tstate_before\tstate_after\tsrc\tdst\tcode\toffset\taccepted\n'
SELECTION = 'id\tstatus\tcampaign_seed\tinitial_state\tfinal_state\tattempted\trejected\taccepted\tsrc\tdst\tsource_score\tscore\tua_score\tselected\tincumbent_score\timproved\tselected_id\tselected_slot\tselected_score\terror_code\terror_offset\n'
MOVE = 'step\tsrc\tdst\told_parent\told_destination_parent\tnew_parent\tbridge_child\tsuppressed\n'
MERGE_MOVES = 'id\tstep\tsrc\tdst\told_parent\told_destination_parent\tnew_parent\tbridge_child\tsuppressed\n'
SELECTION_VALUES = {'id': '0', 'status': 'scored', 'campaign_seed': '1979', 'source_score': '2', 'score': '1', 'selected': '1', 'incumbent_score': '2', 'improved': '1', 'selected_id': '0', 'selected_slot': '0', 'selected_score': '1', 'error_code': '0', 'error_offset': '0'}
MERGE_VALUES = {'spr_merge_samples': '1', 'spr_merge_sample_start': '12', 'spr_merge_moves_per_sample': '0', 'spr_merge_source_nodes': '2', 'spr_merge_source_edges': '1', 'spr_merge_source_leaves': '1', 'spr_merge_graphs_added': '1', 'sample_12_status': 'succeeded', 'sample_12_spr_completed_moves': '0'}
MAP = b"OGIFMAP1" + struct.pack("<20Q", 0, 8, 7, 8, 7, *range(8), *range(7))


def metrics(text):
    result = {}
    for line in text.splitlines():
        key, value = line.split("\t", 1)
        assert key not in result, ("duplicate metric", key)
        result[key] = value
    return result


def table(data, header):
    text = data.decode("ascii")
    assert text.endswith("\n")
    lines = text.splitlines()
    assert lines and lines[0] + "\n" == header
    fields = lines[0].split("\t")
    rows = [line.split("\t") for line in lines[1:]]
    assert all(len(row) == len(fields) for row in rows)
    return [dict(zip(fields, row)) for row in rows]


def prefix(root, name, length):
    directory = root / name
    directory.mkdir()
    head = str(directory / "export % held ")
    assert len(os.fsencode(head)) < length
    value = Path(head + "x" * (length - len(os.fsencode(head))))
    assert len(os.fsencode(value)) == length
    return value


def files(value):
    # List the ordinary owner directory; never stat the long M4 pathname.
    result = {}
    for path in value.parent.iterdir():
        assert path.is_file() and path.name.startswith(value.name), path.name
        result[path.name[len(value.name):]] = path.read_bytes()
    return result


def scored_artifacts(value):
    found = files(value)
    assert set(found) == set(SUFFIXES), set(found)
    assert found[".incumbent.map"] == found[".candidate-0.fitch.map"] == MAP
    selection = table(found[".selection.tsv"], SELECTION)
    assert len(selection) == 1
    for key, expected in SELECTION_VALUES.items():
        assert selection[0][key] == expected, (key, selection[0][key], expected)
    proposals = table(found[".proposals.tsv"], PROPOSALS)
    assert len(proposals) == int(selection[0]["attempted"])
    assert 1 <= len(proposals) <= 64
    moves = table(found[".candidate-0.spr.tsv"], MOVE)
    assert len(moves) == 1 and moves[0]["step"] == "1"
    for suffix in (".incumbent.pb", ".candidate-0.snapshot.pb", ".candidate-0.fitch.pb", ".merged.pb"):
        assert found[suffix], suffix
    return found


def merge_metrics(text, current=None, peak=None):
    observed = metrics(text)
    for key, expected in MERGE_VALUES.items():
        assert observed[key] == expected, (key, observed[key], expected)
    if current is not None:
        assert int(observed["spr_merge_controller_budget_owned_live_bytes"]) == current
        assert int(observed["spr_merge_controller_budget_owned_peak_bytes"]) == peak
    return observed


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--ogi", type=Path, required=True)
    parser.add_argument("--spr-merge", type=Path, required=True)
    options = parser.parse_args()
    ogi, spr_merge = str(options.ogi.resolve()), str(options.spr_merge.resolve())
    invoked, observed_exits, checked = [], [], []
    complete = False
    try:
        with tempfile.TemporaryDirectory(prefix="u299-tool-paths-", dir="/tmp") as temporary:
            root = Path(temporary)
            scored_source, merge_source = root / "scored205.pb", root / "merge43.pb"
            scored_source.write_bytes(SCORED)
            merge_source.write_bytes(MERGE)
            owners = {scored_source: SCORED, merge_source: MERGE}

            def invoke(name, command, directory, code=0, error=""):
                invoked.append(name)
                result = subprocess.run(command, cwd=directory, capture_output=True,
                                        text=True, timeout=30)
                observed_exits.append((name, result.returncode))
                for path, original in owners.items():
                    assert path.read_bytes() == original, (name, "input ownership", path.name)
                assert result.returncode == code, (name, result.returncode, result.stdout, result.stderr)
                assert result.stderr == error, (name, result.stderr, error)
                return result

            def score_command(value):
                return [ogi, *SCORE_FLAGS, "--scored-spr-save-prefix", str(value), str(scored_source)]

            def merge_command(limit, value=None):
                command = [spr_merge, *MERGE_FLAGS, "--controller-bytes", str(limit)]
                if value is not None:
                    command += ["--save-prefix", str(value)]
                return [*command, str(merge_source)]

            s1 = prefix(root, "S1", 96)
            first = metrics(invoke("S1", score_command(s1), s1.parent).stdout)
            short_files = scored_artifacts(s1)
            checked.append("S1")

            s2 = prefix(root, "S2", 113)
            score_long_command = score_command(s2)
            second = metrics(invoke("S2", score_long_command, s2.parent).stdout)
            long_files = scored_artifacts(s2)
            assert long_files == short_files
            assert int(second["allocation_count"]) == int(first["allocation_count"])
            assert int(second["tracked_copy_bytes"]) - int(first["tracked_copy_bytes"]) == 34
            checked.append("S2")

            result = invoke("S3", score_long_command, s2.parent, 1,
                            "ogi-phylo scored SPR: cannot exclusively create native output (code 1, offset 0)\n")
            assert result.stdout == "" and files(s2) == long_files
            checked.append("S3")

            s4 = prefix(root, "S4", 113)
            selection_sentinel = b"U299 selection % protected\x00\xff\n"
            Path(str(s4) + ".selection.tsv").write_bytes(selection_sentinel)
            result = invoke("S4", score_command(s4), s4.parent, 1,
                            "ogi-phylo scored SPR: cannot exclusively create scored-SPR proof ledger (code 1, offset 0)\n")
            assert result.stdout == ""
            partial = files(s4)
            assert set(partial) == set(SUFFIXES[:8])
            assert all(partial[suffix] == long_files[suffix] for suffix in SUFFIXES[:6])
            assert partial[".proposals.tsv"] == b""
            assert partial[".selection.tsv"] == selection_sentinel
            checked.append("S4")

            m0_directory = root / "M0"
            m0_directory.mkdir()
            baseline = merge_metrics(invoke("M0", merge_command(8388608), m0_directory).stdout)
            assert not list(m0_directory.iterdir())
            current = int(baseline["spr_merge_controller_budget_owned_live_bytes"])
            peak = int(baseline["spr_merge_controller_budget_owned_peak_bytes"])
            assert 0 < current == peak
            limit = max(peak, current + 65675)  # name107+header16+writer65536+header16
            assert limit >= peak and limit - current < 70027
            assert limit <= 8388608 + 65675
            checked.append("M0")

            m1 = prefix(root, "M1", 96)
            merge_short_command = merge_command(limit, m1)
            merge_metrics(invoke("M1", merge_short_command, m1.parent).stdout, current, peak)
            expected_merge = {".merged.pb": MERGED, ".moves.tsv": MERGE_MOVES.encode("ascii")}
            assert files(m1) == expected_merge
            checked.append("M1")

            result = invoke("M2", merge_short_command, m1.parent, 1,
                            "ogi_phylo_spr_merge: cannot exclusively create native output (code 1, offset 0)\n")
            merge_metrics(result.stdout, current, peak)
            assert files(m1) == expected_merge
            checked.append("M2")

            m3 = prefix(root, "M3", 113)
            moves_sentinel = b"U299 moves % protected\x00\xff\n"
            Path(str(m3) + ".moves.tsv").write_bytes(moves_sentinel)
            result = invoke("M3", merge_command(8388608, m3), m3.parent, 1,
                            "ogi_phylo_spr_merge: cannot exclusively create SPR merge transcript (code 1, offset 0)\n")
            merge_metrics(result.stdout)
            assert files(m3) == {".merged.pb": MERGED, ".moves.tsv": moves_sentinel}
            checked.append("M3")

            m4 = prefix(root, "M4", 70000)
            result = invoke("M4", merge_command(limit, m4), m4.parent, 1,
                            "ogi_phylo_spr_merge: owned-memory budget exceeded (code 4, offset 0)\n")
            merge_metrics(result.stdout, current, peak)
            assert files(m4) == {}
            assert files(s1) == short_files and files(s2) == long_files
            assert files(m1) == expected_merge
            checked.append("M4")
            assert invoked == checked == ["S1", "S2", "S3", "S4", "M0", "M1", "M2", "M3", "M4"]
            assert len(observed_exits) == 9
            complete = True
    finally:
        print(json.dumps({"case": "U299-two-tool-export-paths", "cli_invocations": len(invoked),
                          "expected_cli_invocations": 9, "observed_exits": observed_exits,
                          "checked_cases": checked, "completed": complete,
                          "status": "PASS" if complete else "INCOMPLETE"}))


if __name__ == "__main__":
    main()
