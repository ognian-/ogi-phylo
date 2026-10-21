#!/usr/bin/env python3
"""Four fresh resident proper-subset fragment-context workflows.

This unchanged real10k fragment proves copied work, geometry and source-free
ownership/usability, not new trees, complete graph bytes or biological quality.
Independent tiny literal multi-context tests own the stronger scientific proof.
"""
import argparse
import csv
from datetime import datetime, timezone
import gzip
import json
import math
import os
from pathlib import Path
import platform
import sys
import traceback

import benchmark_larch3_extract_many as extraction
import benchmark_larch3_merge_clades_into as owners
from benchmark_larch3_extract import MIB, INPUT, CLADES, SUMMARY_FIELDS, JOB_FIELDS, SCIENCE_FIELDS
from benchmark_larch3_extract import required, quoted, run_with_input, parse_response, schema, handle
from benchmark_larch3_extract import audit_invocation, identity, build_identity, source_identity, archived, budget
from benchmark_larch3_validate import VALIDATION_FIELDS

SCHEMA = "ogi-phylo-larch3-merge-fragment-measurement-v1"
CONFIGURATIONS = [dict(storage=storage, workers=workers)
    for storage in ("chain", "cdra") for workers in (1, 4)]
FRAGMENT_FIELDS = tuple("""fragment_calls fragment_successes fragment_failures fragment_attempt_ns
    fragment_setup_ns fragment_validation_ns fragment_local_ns fragment_context_ns fragment_statistics_ns
    fragment_local_nodes fragment_internal_edges fragment_context_attachments fragment_context_node_scans
    fragment_context_partition_probes fragment_statistics_leaf_sets fragment_projection_edges
    fragment_projection_mutations fragment_projection_alleles fragment_projection_shared_updates
    fragment_projection_copied_materializations fragment_projection_copied_builds snapshot_calls
    snapshot_failures anchored_calls anchored_successes anchored_outside_node_scans
    anchored_outside_edge_scans""".split())
MERGE_FIELDS = owners.ORDINARY_FIELDS + FRAGMENT_FIELDS
INPUT_FIELDS = owners.ORDINARY_INPUT_FIELDS
OUTPUT_FIELDS = owners.OUTPUT_FIELDS
MEASUREMENT_FIELDS = ("storage", "workers", "process_wall_seconds", "peak_rss_kib", "user_seconds", "system_seconds",
    "parent_sample_ns", "extract_ns", "merge_ns", "fragment_attempt_ns", "snapshot_ns",
    "fragment_local_nodes", "fragment_internal_edges", "fragment_context_attachments", "fragment_context_node_scans",
    "fragment_context_partition_probes", "fragment_projection_mutations", *OUTPUT_FIELDS,
    "joined_current_bytes", "merger_peak_bytes", "merge_allocations", "merge_tracked_copy_bytes",
    "survivor_validation_ns", "survivor_sample_ns", "final_main_bytes")


def fixed_recipe():
    return dict(children=4, resident_loads=1, parent_seed=1979, parent_id=12, parent_count=1,
        clade=dict(CLADES[0]), boundary_entries=31, extraction_calls=1, extraction_jobs=1,
        merge_fragment_calls=1, merge_inputs=["source", "frag_0"], snapshot_count=1,
        complete_graphs_added=1, local_fragment_successes=1, expected_contexts=1,
        unchanged_fragment=True, unchanged_final_geometry=True, survivor_sample_seed=1979,
        survivor_sample_id=12, survivor_sample_count=1, workspace_effects=21, stdout_lines=43,
        inventory_graph_counts=[3,4,4,1,2,1,0], validation_counts=[1,1,1], validation_jobs=3,
        main_bytes=512*MIB, parser_bytes=16*MIB, controller_bytes=32*MIB, score_bytes=32*MIB,
        merge_bytes=256*MIB, output_bytes=128*MIB, aggregate_bytes=2048*MIB,
        max_search_nodes=4096, max_search_leaves=2048,
        parent_sample_admission_bytes=672*MIB, extraction_admission_bytes=800*MIB,
        merge_admission_bytes=1152*MIB, validation_admission_bytes=[960*MIB,704*MIB,704*MIB],
        survivor_sample_admission_bytes=800*MIB, pb_exports=0, state_exports=0, script_exports=0,
        warmups=0, preparation_children=0, retries=0, history_walks=0, runs_20B=0, fitch_jobs=0, spr_jobs=0,
        timeout_seconds=300, address_space_bytes=256<<30)


def input_binding(path):
    # Direct canonical identity only: no historical manifest/artifact traversal.
    base = extraction.flow.input_binding(path)
    return {key:base[key] for key in ("source", "nodes", "edges", "mutations", "source_alleles", "leaves", "reference_bytes", "source_is_tree")}|dict(
        parent_seed=1979, parent_id=12, extract_node=12, boundary_entries=31,
        fragment_nodes=697, fragment_edges=696, fragment_leaves=516,
        raw_identity_preflight="canonical PB: all9984 leaves unique/nonempty; no repeated sample-name fields; node12 has516 single-identity leaves and no real unary nodes")


def cli_command(workload, config):
    return extraction.flow.extraction.cli_command(workload, config)+["--merge-bytes", str(256*MIB)]


def stdin_source(path):
    return "\n".join(["load(source,"+quoted(path)+");", "sample_batch(parent,source,1979,12,1);",
        "extract_many(frag,parent_0,12);", "objects;", "merge_fragment(joined,source,frag_0);",
        "objects;", "validate(joined);", "objects;", "drop(source);", "drop(parent_0);", "drop(frag_0);",
        "validate(joined);", "objects;", "sample_batch(probe,joined,1979,12,1);", "objects;", "drop(joined);",
        "validate(probe_0);", "objects;", "drop(probe_0);", "objects;", "quit;"])+"\n"


def audit_sample(summary, job, config, binding, source, destination, reservation):
    schema(summary, ("source",)+SUMMARY_FIELDS, ("source",))
    schema(job, ("id", "handle")+JOB_FIELDS, ("handle",))
    if summary["source"] != source or job["handle"] != destination:
        raise ValueError("sample checked source/destination identity differs")
    exact = dict(seed=1979, start=12, count=1, published=1, reserved_bytes=reservation*MIB,
        source_prepared=1, cancelled=0, workers_requested=config["workers"], workers_used=config["workers"],
        submitted=1, succeeded=1, failed=0, cancelled_jobs=0)
    for key, value in exact.items(): required(summary, key, value)
    budget(summary, "controller", 32*MIB, True)
    if sum(required(summary,key) for key in ("source_prepare_ns","batch_prepare_ns","batch_ns")) > required(summary,"total_ns"):
        raise ValueError("sample phases exceed wrapper total")
    if not 128*MIB < required(summary,"native_aggregate_reserved_bytes") <= reservation*MIB or not 0 < required(summary,"native_owned_live_bytes") <= required(summary,"native_owned_peak_upper_bound_bytes") <= reservation*MIB:
        raise ValueError("sample native current/LIMIT admission differs")
    exact = dict(id=12, status=2, problem=0, problem_offset=0, selected_nodes=binding["nodes"], selected_edges=binding["edges"],
        selected_mutations=binding["mutations"], selected_alleles=binding["source_alleles"], clades=binding["edges"],
        choice_groups=0, rng_draws=0, source_edges_examined=binding["edges"], validation_nodes=binding["nodes"],
        validation_edges=binding["edges"], validation_clades=binding["edges"], validation_leaves=binding["leaves"])
    for key, value in exact.items(): required(job,key,value)
    budget(job,"output",128*MIB,False)
    if not 0 < required(job,"workspace_bytes") <= required(job,"output_peak_bytes") or not 0 < required(job,"payload_copied_bytes") <= required(job,"output_tracked_copy_bytes"):
        raise ValueError("sample charged workspace/payload work omitted")
    for fields, enclosing in ((("plan_ns","emit_ns","genome_ns","finalize_ns"),"sampling_ns"),
            (("semantics_ns","embedding_ns"),"validation_ns")):
        if sum(required(job,key) for key in fields) > required(job,enclosing): raise ValueError("sample nested native timers differ")
    if required(job,"sampling_ns") + required(job,"validation_ns") > required(summary,"batch_ns"):
        raise ValueError("sample native work exceeds joined batch")
    return {key:job[key] for key in SCIENCE_FIELDS}


def audit_extraction(summary, job, binding):
    schema(summary,extraction.BATCH_FIELDS);schema(job,extraction.EXTRACT_JOB_FIELDS)
    for key, value in dict(source_slot=1, source_generation=1, count=1, published=1, reserved_bytes=800*MIB,
            atlas_prepared=1, cancelled=0, atlas_nodes=binding["nodes"], atlas_edges=binding["edges"],
            atlas_leaves=binding["leaves"], atlas_index_bytes=32*binding["nodes"]).items(): required(summary,key,value)
    budget(summary,"controller",32*MIB,True)
    clade=CLADES[0]
    exact=dict(input=0,handle_slot=2,handle_generation=1,source_node=12,source_parent=5,source_edge=11,
        preorder_begin=clade["begin"],preorder_end=clade["end"],subtree_nodes=696,subtree_leaves=516,boundary_entries=31,
        anchor_prepared=1,extracted=1,verified=1,published=1,cancelled=0,problem=0,problem_offset=0,
        extraction_nodes=697,extraction_edges=696,extraction_leaves=516,output_mutations=1057,output_alleles=1057)
    for key,value in exact.items():required(job,key,value)
    budget(job,"output",128*MIB,False)
    if required(summary,"atlas_index_bytes") > required(summary,"controller_peak_bytes") or required(job,"extraction_workspace_bytes") > required(job,"output_peak_bytes") or not 0 < required(job,"extraction_payload_copied_bytes") <= required(job,"output_tracked_copy_bytes"):
        raise ValueError("extraction charged atlas/workspace/payload work omitted")
    for record,fields,enclosing in ((summary,("atlas_validation_ns","atlas_plan_ns"),"atlas_total_ns"),
            (summary,("atlas_total_ns",),"atlas_prepare_ns"),
            (job,("extraction_plan_ns","extraction_emit_ns","extraction_finalize_ns"),"extraction_total_ns"),
            (job,("extraction_total_ns",),"extract_ns")):
        if sum(required(record,key) for key in fields)>required(record,enclosing):raise ValueError("nested extraction timers differ")
    if required(summary,"atlas_prepare_ns")+sum(required(job,key) for key in ("anchor_prepare_ns","extract_ns","verification_ns"))>required(summary,"total_ns"):
        raise ValueError("serial extraction phases exceed batch total")


def audit_merge(row, inputs, config, binding, fragment):
    schema(row,MERGE_FIELDS,("handle",))
    if row["handle"]!="3:1" or len(inputs)!=2:raise ValueError("fragment merge has wrong destination/input count")
    exact=dict(count=2,added=2,published=1,reserved_bytes=1152*MIB,workers_requested=config["workers"],workers_used=1,
        snapshot_attempted=1,snapshot_complete=1,validated=1,cancelled=0,graphs_added=1,
        source_nodes=binding["nodes"],source_edges=binding["edges"],add_calls=1,add_successes=1,add_failures=0,
        projection_edges=binding["edges"],projection_mutations=binding["mutations"],projection_alleles=binding["source_alleles"],
        projection_shared_updates=binding["mutations"],alternative_scanned_edges=binding["edges"],alternative_checks=0,
        output_nodes=binding["nodes"],output_edges=binding["edges"],output_mutations=binding["mutations"],output_alleles=binding["source_alleles"],
        snapshot_clade_assignments=binding["edges"],validated_nodes=binding["nodes"],validated_edges=binding["edges"],
        fragment_calls=1,fragment_successes=1,fragment_failures=0,fragment_local_nodes=696,fragment_internal_edges=695,
        fragment_context_attachments=1,fragment_context_node_scans=binding["nodes"]-1,fragment_statistics_leaf_sets=0,
        fragment_projection_edges=696,fragment_projection_mutations=int(fragment["output_mutations"]),
        fragment_projection_alleles=int(fragment["output_alleles"]),fragment_projection_shared_updates=int(fragment["output_mutations"]),
        fragment_projection_copied_materializations=0,fragment_projection_copied_builds=0,
        snapshot_calls=1,snapshot_failures=0,anchored_calls=0,anchored_successes=0,
        anchored_outside_node_scans=0,anchored_outside_edge_scans=0,duplicate_nodes=696,duplicate_edges=696)
    for key,value in exact.items():required(row,key,value)
    if not required(row,"fragment_context_partition_probes"):raise ValueError("context discovery partition probes omitted")
    for index,(item,source) in enumerate(zip(inputs,("0:1","2:1"))):
        schema(item,INPUT_FIELDS,("source",))
        if item["source"]!=source:raise ValueError("fragment merge must add complete BASE before local fragment")
        for key,value in dict(index=index,attempted=1,added=1,problem=0,problem_offset=0).items():required(item,key,value)
    budget(row,"merger",256*MIB,True);budget(row,"output",128*MIB,False)
    if required(row,"add_attempt_ns")>required(inputs[0],"add_ns") or required(row,"fragment_attempt_ns")>required(inputs[1],"add_ns"):
        raise ValueError("ordinary/fragment native attempts exceed their distinct outer input intervals")
    if sum(required(row,key) for key in ("fragment_setup_ns","fragment_validation_ns","fragment_local_ns","fragment_context_ns","fragment_statistics_ns"))>required(row,"fragment_attempt_ns"):
        raise ValueError("disjoint native fragment phases exceed its actual attempt")
    if sum(required(item,"add_ns") for item in inputs)+sum(required(row,key) for key in ("initialize_ns","snapshot_ns","validation_ns"))>required(row,"total_ns"):
        raise ValueError("serial preparation/ingestion/snapshot/validation phases exceed wrapper total")
    return {key:row[key] for key in MERGE_FIELDS if key not in ("handle","workers_requested") and not key.endswith("_ns") and not any(term in key for term in ("bytes","allocations"))}


def audit_stdout(packet,config,binding):
    if packet["returncode"] or packet["timed_out"]:raise RuntimeError("original fragment merge CLI failed: "+packet["stderr"])
    if packet["stderr"]:raise ValueError("successful actual CLI emitted diagnostics")
    for key in ("process_wall_seconds","peak_rss_kib","user_seconds","system_seconds"):
        value=float(packet["native_measurements"].get(key,"nan"))
        if not math.isfinite(value) or value<0:raise ValueError("actual wait4 observation missing/nonfinite")
    rows=[parse_response(line) for line in packet["stdout"].splitlines()];at=0
    def take(kind,name=None):
        nonlocal at
        if at==len(rows) or rows[at][:2]!=(kind,name):raise ValueError(f"unexpected/missing actual response {kind} {name}")
        row=rows[at][2];at+=1;return row
    loaded=take("loaded","source");schema(loaded,("handle","loads"),("handle",));required(loaded,"loads",1)
    if loaded["handle"]!="0:1":raise ValueError("original MAIN-owned BASE handle differs")
    sample=take("sample_batch","parent");parent=take("sample_job","parent_0")
    parent_science=audit_sample(sample,parent,config,binding,"0:1","1:1",672)
    batch=take("extract_many","frag");fragment=take("extract_job","frag_0");audit_extraction(batch,fragment,binding)
    def private_owner(row,owner,kind):
        return dict(handle=owner,kind=kind,nodes=row["output_nodes"],edges=row["output_edges"],mutations=row["output_mutations"],
            private_owned_bytes=row["output_current_bytes"],private_reserved_bytes=row["output_limit_bytes"])
    expected=dict(source=dict(handle="0:1",kind="loaded_dag",nodes=binding["nodes"],edges=binding["edges"],mutations=binding["mutations"]),
        parent_0=dict(handle="1:1",kind="sampled_tree",nodes=parent["selected_nodes"],edges=parent["selected_edges"],mutations=parent["selected_mutations"],
            private_owned_bytes=parent["output_current_bytes"],private_reserved_bytes=parent["output_limit_bytes"]),
        frag_0=dict(handle="2:1",kind="anchored_fragment",nodes=fragment["extraction_nodes"],edges=fragment["extraction_edges"],mutations=fragment["output_mutations"],
            private_owned_bytes=fragment["output_current_bytes"],private_reserved_bytes=fragment["output_limit_bytes"]))
    live=["source","parent_0","frag_0"];inventories=[owners.inventory(take,live,expected)]
    merged=take("merge_fragment","joined");inputs=[take("merge_fragment_input","joined") for _ in range(2)]
    merge_science=audit_merge(merged,inputs,config,binding,fragment)
    expected["joined"]=private_owner(merged,"3:1","merged_result");live.append("joined")
    joined=owners.inventory(take,live,expected);inventories.append(joined)
    if joined[1][:3]!=inventories[0][1]:raise ValueError("fragment merge alters BASE/parent/fragment observations")
    validations=[owners.validation(take,config,("joined",),joined[1],expected,live)]
    readonly=owners.inventory(take,live,expected);inventories.append(readonly)
    if readonly!=joined:raise ValueError("read-only output validation changes any source/result owner")
    current=int(readonly[0]["owned_bytes"])
    def drop(name):
        nonlocal current
        row=take("dropped",name);schema(row,("handle","retained_graphs","loads","workspace_owned_bytes","reserved_bytes"),("handle",))
        if row["handle"]!=expected[name]["handle"] or name not in live:raise ValueError("drop checked name/generation differs")
        live.remove(name)
        for key,value in dict(retained_graphs=len(live),loads=1,reserved_bytes=(512+128*sum(name!="source" for name in live))*MIB).items():required(row,key,value)
        after=required(row,"workspace_owned_bytes")
        if not after<current or current-after<int(expected[name].get("private_owned_bytes",0)):raise ValueError("drop releases no actual complete owner")
        current=after
    for name in ("source","parent_0","frag_0"):drop(name)
    validations.append(owners.validation(take,config,("joined",),joined[1],expected,live))
    survivor=owners.inventory(take,live,expected);inventories.append(survivor)
    if current!=int(survivor[0]["owned_bytes"]) or survivor[1]!=joined[1][-1:]:raise ValueError("joined output changes after ALL inputs die")
    probe_batch=take("sample_batch","probe");probe=take("sample_job","probe_0")
    probe_science=audit_sample(probe_batch,probe,config,binding,"3:1","0:2",800)
    expected["probe_0"]=dict(handle="0:2",kind="sampled_tree",nodes=probe["selected_nodes"],edges=probe["selected_edges"],mutations=probe["selected_mutations"],
        private_owned_bytes=probe["output_current_bytes"],private_reserved_bytes=probe["output_limit_bytes"])
    live=["probe_0","joined"];sampled=owners.inventory(take,live,expected);inventories.append(sampled)
    if sampled[1][1:]!=survivor[1]:raise ValueError("source-free sampling changes retained joined owner")
    current=int(sampled[0]["owned_bytes"]);drop("joined")
    validations.append(owners.validation(take,config,("probe_0",),sampled[1],expected,live))
    descendant=owners.inventory(take,live,expected);inventories.append(descendant)
    if current!=int(descendant[0]["owned_bytes"]) or descendant[1]!=sampled[1][:1]:raise ValueError("sampled descendant changes after joined owner dies")
    drop("probe_0");cleared=owners.inventory(take,live,expected);inventories.append(cleared)
    if current!=int(cleared[0]["owned_bytes"]) or at!=len(rows) or len(rows)!=43:raise ValueError("extra/missing effect/response or final graph owner")
    work=[[{key:job[key] for key in VALIDATION_FIELDS} for job in validation[1]] for validation in validations]
    if work[0]!=work[1]:raise ValueError("same joined validator work changes after all source owners die")
    for entries in work:
        required(entries[0],"tree_fast_path",1);required(entries[0],"nodes_checked",binding["nodes"]);required(entries[0],"edges_checked",binding["edges"])
    sequential=sum(required(item,"total_ns") for item in (sample,batch,merged,probe_batch))+sum(required(item[0],"total_ns") for item in validations)
    if sequential/1e9>float(packet["native_measurements"]["process_wall_seconds"]):raise ValueError("disjoint actual wrapper intervals exceed whole CLI wall")
    return dict(parent_science=parent_science,probe_science=probe_science,sample=sample,parent=parent,
        extraction_batch=batch,fragment=fragment,merge=merged,merge_inputs=inputs,merge_science=merge_science,
        probe_batch=probe_batch,probe=probe,validations=validations,validation_work=work,
        inventories=[item[0] for item in inventories],graphs=[item[1] for item in inventories])


def comparison(proof):
    return {key:proof[key] for key in ("parent_science","probe_science","merge_science","validation_work")}


def measurement_row(config,packet,proof):
    row=proof["merge"]
    return config|packet["native_measurements"]|dict(parent_sample_ns=proof["sample"]["total_ns"],extract_ns=proof["extraction_batch"]["total_ns"],
        merge_ns=row["total_ns"],fragment_attempt_ns=row["fragment_attempt_ns"],snapshot_ns=row["snapshot_ns"],
        **{key:row[key] for key in ("fragment_local_nodes","fragment_internal_edges","fragment_context_attachments","fragment_context_node_scans",
            "fragment_context_partition_probes","fragment_projection_mutations",*OUTPUT_FIELDS)},
        joined_current_bytes=row["output_current_bytes"],merger_peak_bytes=row["merger_peak_bytes"],
        merge_allocations=sum(required(row,prefix+"_allocations") for prefix in ("merger","output")),
        merge_tracked_copy_bytes=sum(required(row,prefix+"_tracked_copy_bytes") for prefix in ("merger","output")),
        survivor_validation_ns=proof["validations"][1][0]["total_ns"],survivor_sample_ns=proof["probe_batch"]["total_ns"],
        final_main_bytes=proof["inventories"][-1]["main_owned_bytes"])


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    for key in ("workload","runner","output"):parser.add_argument("--"+key,type=Path,required=True)
    parser.add_argument("--input",type=Path,default=INPUT)
    for key,default in (("source",Path(__file__).resolve().parents[1]),("libogi-source",Path("/home/ogi-agent/github/libogi")),("ckit-source",Path("/home/ogi-agent/github/ckit"))):parser.add_argument("--"+key,type=Path,default=default)
    args=parser.parse_args();manifest=raw=None;owned=False
    try:
        output=archived(args.output)
        manifest_path,raw_path,failure_path=(Path(str(output)+suffix) for suffix in (".manifest.json",".runs.jsonl.gz",".failure.json"))
        if any(path.exists() for path in (output,manifest_path,raw_path,failure_path)):raise ValueError("epoch exists; retain original attempts and choose fresh paths")
        programs={"workload":args.workload.resolve(),"runner":args.runner.resolve()}
        executables={key:identity(path)|{"build":build_identity(path)} for key,path in programs.items()}
        repositories={"ogi_phylo":args.source.resolve(),"libogi":args.libogi_source.resolve(),"ckit":args.ckit_source.resolve()}
        sources={key:source_identity(path) for key,path in repositories.items()}
        binding=input_binding(args.input);recipe=fixed_recipe();source=stdin_source(binding["source"]["path"])
        output.parent.mkdir(parents=True,exist_ok=True)
        manifest=dict(schema=SCHEMA,status="prepared",started_utc=datetime.now(timezone.utc).isoformat(),recipe=recipe,configurations=CONFIGURATIONS,
            executables=executables,sources=sources,input_binding=binding,observations=[],raw_records=0,platform=platform.platform(),cpu_affinity=sorted(os.sched_getaffinity(0)),
            proof_policy="ZERO exports: unchanged proper subtree12 of canonical single tree; exact copied local/context work and geometry, independent output survives all inputs and supports independently owned sampling/ABA reuse. NOT new trees, unique-tree count, full graph bytes/genomes or biology; tiny independent multi-context literal tests own stronger science",
            measurement_policy="ONE fresh whole CLI per backing/P1/P4, four children. Native merge SERIAL1 with one complete BASE plus one local fragment, frozen existing-node-prefix context scan, one snapshot/output, no merge controller/atlas/intermediate. Owner peaks/LIMIT/current/VA/wait4RSS differ; native timers nest. No paired control, speed/quality/allocator gate or statistical scaling claim",
            failure_policy="original argv/stdin/stdout/stderr/wait4 flushed externally BEFORE checking; stop first failure, no retry/redraw/overwrite/warmup/preparation/history/20B/PB/state/script exports")
        with manifest_path.open("x") as stream:stream.write(json.dumps(manifest,indent=2,sort_keys=True)+"\n")
        owned=True;raw=gzip.open(raw_path,"xt",encoding="utf-8")
        def save():manifest_path.write_text(json.dumps(manifest,indent=2,sort_keys=True)+"\n")
        def recheck():
            if input_binding(args.input)!=binding:raise ValueError("frozen canonical input changed")
            for key,path in programs.items():
                if identity(path)|{"build":build_identity(path)}!=executables[key]:raise ValueError("frozen executable/build changed")
            for key,path in repositories.items():
                now=source_identity(path)
                if any(now[field]!=sources[key][field] for field in ("commit","source_sha256")):raise ValueError("frozen source changed")
        reference=None;measurements=[];manifest["status"]="running";save()
        for config in CONFIGURATIONS:
            command=cli_command(programs["workload"],config)
            packet=run_with_input(command,programs["runner"],source,recipe["timeout_seconds"],recipe["address_space_bytes"])
            manifest["raw_records"]+=1
            raw.write(json.dumps(dict(raw_sequence=manifest["raw_records"],configuration=config,**packet),sort_keys=True)+"\n");raw.flush();save()
            audit_invocation(packet,command,source);proof=audit_stdout(packet,config,binding);common=comparison(proof)
            if reference is not None and common!=reference:raise ValueError("same frozen recipe copied science/work differs across backing/workers")
            if reference is None:reference=common
            manifest["observations"].append(dict(configuration=config,raw_sequence=manifest["raw_records"],**proof))
            measurements.append(measurement_row(config,packet,proof));save();recheck()
            print(f"verified {config['storage']}-P{config['workers']}",flush=True)
        raw.close();raw=None
        with output.open("x",newline="") as stream:
            writer=csv.DictWriter(stream,fieldnames=MEASUREMENT_FIELDS,delimiter="\t");writer.writeheader()
            writer.writerows({key:row[key] for key in MEASUREMENT_FIELDS} for row in measurements)
        manifest.update(status="complete",completed_utc=datetime.now(timezone.utc).isoformat(),raw_identity=identity(raw_path),output_identity=identity(output));save()
        print(f"complete: {output}");return 0
    except Exception as failure:
        if raw is not None:raw.close()
        if owned:
            manifest.update(status="failed",failure=str(failure),raw_identity=identity(raw_path))
            manifest_path.write_text(json.dumps(manifest,indent=2,sort_keys=True)+"\n")
            failure_path.write_text(json.dumps(dict(error=str(failure),traceback=traceback.format_exc()),indent=2)+"\n")
        print(f"Campaign60 failed: {failure}",file=sys.stderr);return 1


if __name__=="__main__":raise SystemExit(main())
