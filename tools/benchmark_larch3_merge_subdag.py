#!/usr/bin/env python3
"""One fresh chain/P1 pair: direct masked sub-DAG versus tree-only reference.

The canonical input is deliberately a TREE. Its edge13252 corresponds to the
reference sampler's node12/edge11; this is not general DAG equivalence. Tiny
independent literal DAG tests own alternative/shared-descendant science proofs.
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

import benchmark_larch3_merge_fragment as reference
from benchmark_larch3_merge_fragments_final import BATCH_FIELDS, FRAGMENT_FIELDS
from benchmark_larch3_merge_fragment import MIB, INPUT, OUTPUT_FIELDS, VALIDATION_FIELDS, INPUT_FIELDS
from benchmark_larch3_merge_fragment import required, quoted, run_with_input, parse_response, schema, handle, budget
from benchmark_larch3_merge_fragment import audit_invocation, identity, build_identity, source_identity, archived

SCHEMA="ogi-phylo-larch3-merge-subdag-measurement-v1"
CONFIGURATIONS=[dict(storage="chain",workers=1,arm=arm) for arm in ("reference","direct")]
SUBDAG_FIELDS=tuple("subdag_"+key for key in """source_edge source_parent source_root source_nodes source_edges selected_nodes selected_edges
    selected_leaves boundary_entries source_validated selection_complete selection_ns selection_scratch_bytes source_node_scans
    selection_node_visits selection_edge_visits selection_incoming_scans alternative_ns alternative_scanned_edges alternative_checks
    alternative_projection_edges alternative_projection_mutations alternative_projection_alleles alternative_projection_shared_updates
    alternative_projection_copied_materializations alternative_projection_copied_builds""".split())
MERGE_FIELDS=reference.owners.ORDINARY_FIELDS+BATCH_FIELDS+SUBDAG_FIELDS
MEASUREMENT_FIELDS=("storage","workers","arm","process_wall_seconds","peak_rss_kib","user_seconds","system_seconds",
    "parent_sample_ns","extract_ns","preparation_merge_ns","merge_ns","snapshot_ns","direct_batch_ns","direct_selection_ns",
    "direct_source_node_scans","direct_selection_scratch_bytes","direct_alternative_checks",*OUTPUT_FIELDS,
    "joined_current_bytes","parent_current_bytes","fragment_current_bytes","merger_peak_bytes","output_peak_bytes",
    "merge_allocations","merge_tracked_copy_bytes","merge_admission_bytes","survivor_validation_ns","survivor_sample_ns","final_main_bytes")


def fixed_recipe():
    return {key:value for key,value in reference.fixed_recipe().items() if key not in (
        "children","parent_count","extraction_calls","extraction_jobs","merge_fragment_calls","merge_inputs","local_fragment_successes",
        "workspace_effects","stdout_lines","inventory_graph_counts","merge_admission_bytes","parent_sample_admission_bytes",
        "extraction_admission_bytes","validation_admission_bytes")}|dict(
        children=2,arms=["reference","direct"],storage="chain",workers=1,source_edge=13252,source_parent=5,source_root=12,
        sample_runtime_node=12,sample_runtime_edge=11,source_edge_is_not_sample_edge=True,source_is_tree=True,
        parent_count={"reference":1,"direct":0},extraction_calls={"reference":1,"direct":0},extraction_jobs={"reference":1,"direct":0},
        merge_calls=1,merge_inputs={"reference":["source","frag_0"],"direct":["source","source"]},snapshot_count=1,
        local_fragment_successes=1,workspace_effects={"reference":21,"direct":17},stdout_lines={"reference":43,"direct":32},
        inventory_graph_counts={"reference":[3,4,4,1,2,1,0],"direct":[1,2,2,1,2,1,0]},
        merge_admission_bytes={"reference":1152*MIB,"direct":896*MIB},
        validation_admission_bytes={"reference":[960*MIB,704*MIB,704*MIB],"direct":[704*MIB]*3},
        parent_sample_admission_bytes=672*MIB,extraction_admission_bytes=800*MIB,
        direct_source_node_scans=13299,direct_selection_node_visits=696,direct_selection_edge_visits=695,
        direct_selection_incoming_scans=695,direct_alternative_scanned_edges=696,direct_alternative_checks=0,
        proof_scope="read-only PB/BFS mapping proves this TREE edge correspondence; direct full DONOR validation/sourcewide selection costs included. No general DAG/tree equivalence, new DAG scaling, full graph-byte or biological improvement claim")


def input_binding(path):
    return reference.input_binding(path)|dict(source_edge=13252,source_parent=5,source_root=12,sample_runtime_node=12,sample_runtime_edge=11,
        raw_mapping="native loader keeps edge wire order; singleton finalized-clade BFS maps samplednode12/edge11 to donorwireedge13252(parent5/root12/clade2/+0 default (field6 absent)), sole external incoming,696realnodes/695internaledges/516leaves/31boundary/1057records")


def cli_command(workload,config):return reference.cli_command(workload,config)


def stdin_source(path,arm):
    if arm=="reference":return reference.stdin_source(path)
    if arm!="direct":raise ValueError("unknown frozen direct subdag arm")
    return "\n".join(["load(source,"+quoted(path)+");","objects;","merge_subdag(joined,source,source,13252);",
        "objects;","validate(joined);","objects;","drop(source);","validate(joined);","objects;",
        "sample_batch(probe,joined,1979,12,1);","objects;","drop(joined);","validate(probe_0);","objects;",
        "drop(probe_0);","objects;","quit;"])+"\n"


def audit_merge(row,inputs,staged,config,binding):
    schema(row,MERGE_FIELDS,("handle",));schema(staged,FRAGMENT_FIELDS,("source",))
    if row["handle"]!="1:1" or len(inputs)!=2:raise ValueError("direct subdag destination/input count differs")
    exact=dict(count=2,added=2,published=1,reserved_bytes=896*MIB,workers_requested=1,workers_used=1,
        snapshot_attempted=1,snapshot_complete=1,validated=1,cancelled=0,graphs_added=1,
        source_nodes=binding["nodes"],source_edges=binding["edges"],add_calls=1,add_successes=1,add_failures=0,
        projection_edges=binding["edges"],projection_mutations=binding["mutations"],projection_alleles=binding["source_alleles"],
        projection_shared_updates=binding["mutations"],alternative_scanned_edges=binding["edges"],alternative_checks=0,
        output_nodes=binding["nodes"],output_edges=binding["edges"],output_mutations=binding["mutations"],output_alleles=binding["source_alleles"],
        snapshot_clade_assignments=binding["edges"],validated_nodes=binding["nodes"],validated_edges=binding["edges"],duplicate_nodes=696,duplicate_edges=696,
        batch_attempted=1,batch_complete=1,batch_count=1,batch_stage_attempted=1,batch_staged=1,batch_attach_attempted=1,batch_attached=1,
        batch_final_prefix_nodes=binding["nodes"],batch_problem=0,batch_problem_offset=0,batch_local_nodes=696,batch_internal_edges=695,
        batch_context_attachments=1,batch_context_node_scans=binding["nodes"]-1,batch_statistics_leaf_sets=0,batch_projection_edges=696,
        batch_projection_mutations=1057,batch_projection_alleles=1057,batch_projection_shared_updates=1057,
        batch_projection_copied_materializations=0,batch_projection_copied_builds=0,
        subdag_source_edge=13252,subdag_source_parent=5,subdag_source_root=12,subdag_source_nodes=binding["nodes"],subdag_source_edges=binding["edges"],
        subdag_selected_nodes=696,subdag_selected_edges=696,subdag_selected_leaves=516,subdag_boundary_entries=31,
        subdag_source_validated=1,subdag_selection_complete=1,subdag_source_node_scans=binding["nodes"],
        subdag_selection_node_visits=696,subdag_selection_edge_visits=695,subdag_selection_incoming_scans=695,
        subdag_alternative_scanned_edges=696,subdag_alternative_checks=0)
    for suffix in ("edges","mutations","alleles","shared_updates","copied_materializations","copied_builds"):
        exact["subdag_alternative_projection_"+suffix]=0
    for key,value in exact.items():required(row,key,value)
    if not required(row,"batch_context_partition_probes"):raise ValueError("direct context partition probes omitted")
    for index,item in enumerate(inputs):
        schema(item,INPUT_FIELDS,("source",))
        if item["source"]!="0:1":raise ValueError("BASE and DONOR must be the same checked MAIN owner, not two reservations")
        for key,value in dict(index=index,attempted=1,added=1,problem=0,problem_offset=0).items():required(item,key,value)
    if staged["source"]!="0:1":raise ValueError("direct staged source differs from its common DONOR row")
    for key,value in dict(index=0,stage_attempted=1,staged=1,attach_attempted=1,attached=1,problem=0,problem_offset=0).items():required(staged,key,value)
    required(inputs[1],"add_ns",required(staged,"stage_ns")+required(staged,"attach_ns"))
    budget(row,"merger",256*MIB,True);budget(row,"output",128*MIB,False)
    if not 0<required(row,"subdag_selection_scratch_bytes")<=required(row,"merger_peak_bytes"):raise ValueError("selector live capacities exceed actual merger owner history")
    if required(row,"subdag_selection_ns")>required(row,"batch_setup_ns") or required(row,"subdag_alternative_ns")>required(row,"batch_local_ns"):
        raise ValueError("nested selection/alternative phases exceed setup/local work")
    if required(row,"add_attempt_ns")>required(inputs[0],"add_ns"):raise ValueError("ordinary BASE attempt exceeds actual wrapper interval")
    total=required(row,"batch_total_ns");active=required(staged,"stage_ns")+required(staged,"attach_ns")
    if sum(required(row,"batch_"+phase+"_ns") for phase in ("setup","validation","local","context","statistics"))>total or active+required(row,"batch_statistics_ns")>total:
        raise ValueError("disjoint stage/attach or work phases exceed native total")
    # Selection nests setup, alternatives nest local; stage includes validation
    # of the FULL donor. Never sum those nested views a second time.
    if required(inputs[0],"add_ns")+total+sum(required(row,key) for key in ("initialize_ns","snapshot_ns","validation_ns"))>required(row,"total_ns"):
        raise ValueError("BASE/native/snapshot/validation intervals exceed resident total")
    return {key:row[key] for key in MERGE_FIELDS if key not in ("handle","workers_requested") and not key.endswith("_ns") and not any(term in key for term in ("bytes","allocations"))}


def audit_stdout(packet,config,binding):
    if config["arm"]=="reference":return reference.audit_stdout(packet,config,binding)
    if config["arm"]!="direct":raise ValueError("unknown frozen direct subdag arm")
    if packet["returncode"] or packet["timed_out"]:raise RuntimeError("original direct subdag CLI failed: "+packet["stderr"])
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
    if loaded["handle"]!="0:1":raise ValueError("original MAIN source identity differs")
    expected=dict(source=dict(handle="0:1",kind="loaded_dag",nodes=binding["nodes"],edges=binding["edges"],mutations=binding["mutations"]))
    live=["source"];inventories=[reference.owners.inventory(take,live,expected)]
    merged=take("merge_subdag","joined");inputs=[take("merge_subdag_input","joined") for _ in range(2)];staged=take("merge_subdag_fragment","joined")
    merge_science=audit_merge(merged,inputs,staged,config,binding)
    expected["joined"]=dict(handle="1:1",kind="merged_result",nodes=merged["output_nodes"],edges=merged["output_edges"],mutations=merged["output_mutations"],
        private_owned_bytes=merged["output_current_bytes"],private_reserved_bytes=merged["output_limit_bytes"])
    live.append("joined");joined=reference.owners.inventory(take,live,expected);inventories.append(joined)
    if joined[1][:1]!=inventories[0][1]:raise ValueError("direct ingestion changes its aliased BASE/DONOR source")
    validations=[reference.owners.validation(take,config,("joined",),joined[1],expected,live)]
    readonly=reference.owners.inventory(take,live,expected);inventories.append(readonly)
    if readonly!=joined:raise ValueError("read-only validation changes source/result owners")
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
    drop("source");validations.append(reference.owners.validation(take,config,("joined",),joined[1],expected,live))
    survivor=reference.owners.inventory(take,live,expected);inventories.append(survivor)
    if current!=int(survivor[0]["owned_bytes"]) or survivor[1]!=joined[1][-1:]:raise ValueError("joined changes after its one aliased BASE/DONOR owner dies")
    probe_batch=take("sample_batch","probe");probe=take("sample_job","probe_0")
    probe_science=reference.audit_sample(probe_batch,probe,config,binding,"1:1","0:2",800)
    expected["probe_0"]=dict(handle="0:2",kind="sampled_tree",nodes=probe["selected_nodes"],edges=probe["selected_edges"],mutations=probe["selected_mutations"],
        private_owned_bytes=probe["output_current_bytes"],private_reserved_bytes=probe["output_limit_bytes"])
    live=["probe_0","joined"];sampled=reference.owners.inventory(take,live,expected);inventories.append(sampled)
    if sampled[1][1:]!=survivor[1]:raise ValueError("source-free sampling changes joined owner")
    current=int(sampled[0]["owned_bytes"]);drop("joined")
    validations.append(reference.owners.validation(take,config,("probe_0",),sampled[1],expected,live))
    descendant=reference.owners.inventory(take,live,expected);inventories.append(descendant)
    if current!=int(descendant[0]["owned_bytes"]) or descendant[1]!=sampled[1][:1]:raise ValueError("descendant changes after joined owner dies")
    drop("probe_0");cleared=reference.owners.inventory(take,live,expected);inventories.append(cleared)
    if current!=int(cleared[0]["owned_bytes"]) or at!=len(rows) or len(rows)!=32:raise ValueError("extra/missing direct response/effect or final owner")
    work=[[{key:job[key] for key in VALIDATION_FIELDS} for job in validation[1]] for validation in validations]
    if work[0]!=work[1]:raise ValueError("joined validation work changes after source destruction")
    for entries in work:
        for key,value in dict(tree_fast_path=1,nodes_checked=binding["nodes"],edges_checked=binding["edges"]).items():required(entries[0],key,value)
    sequential=required(merged,"total_ns")+required(probe_batch,"total_ns")+sum(required(item[0],"total_ns") for item in validations)
    if sequential/1e9>float(packet["native_measurements"]["process_wall_seconds"]):raise ValueError("disjoint actual wrapper intervals exceed whole CLI wall")
    return dict(merge=merged,merge_inputs=inputs,staged_subdag=staged,merge_science=merge_science,probe_batch=probe_batch,probe=probe,
        probe_science=probe_science,validations=validations,validation_work=work,inventories=[item[0] for item in inventories],graphs=[item[1] for item in inventories])


def comparison(proof):
    return {key:proof[key] for key in ("probe_science","validation_work")}|dict(final_geometry={key:proof["merge"][key] for key in OUTPUT_FIELDS})


def measurement_row(config,packet,proof):
    row=proof["merge"];direct=config["arm"]=="direct"
    preparation=0 if direct else required(proof["sample"],"total_ns")+required(proof["extraction_batch"],"total_ns")
    return config|packet["native_measurements"]|dict(parent_sample_ns=0 if direct else proof["sample"]["total_ns"],extract_ns=0 if direct else proof["extraction_batch"]["total_ns"],
        preparation_merge_ns=preparation+required(row,"total_ns"),merge_ns=row["total_ns"],snapshot_ns=row["snapshot_ns"],direct_batch_ns=row["batch_total_ns"] if direct else 0,
        direct_selection_ns=row["subdag_selection_ns"] if direct else 0,direct_source_node_scans=row["subdag_source_node_scans"] if direct else 0,
        direct_selection_scratch_bytes=row["subdag_selection_scratch_bytes"] if direct else 0,direct_alternative_checks=row["subdag_alternative_checks"] if direct else 0,
        **{key:row[key] for key in OUTPUT_FIELDS},joined_current_bytes=row["output_current_bytes"],
        parent_current_bytes=0 if direct else proof["parent"]["output_current_bytes"],fragment_current_bytes=0 if direct else proof["fragment"]["output_current_bytes"],
        merger_peak_bytes=row["merger_peak_bytes"],output_peak_bytes=row["output_peak_bytes"],
        merge_allocations=sum(required(row,prefix+"_allocations") for prefix in ("merger","output")),
        merge_tracked_copy_bytes=sum(required(row,prefix+"_tracked_copy_bytes") for prefix in ("merger","output")),merge_admission_bytes=row["reserved_bytes"],
        survivor_validation_ns=proof["validations"][1][0]["total_ns"],survivor_sample_ns=proof["probe_batch"]["total_ns"],final_main_bytes=proof["inventories"][-1]["main_owned_bytes"])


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
        programs={"workload":args.workload.resolve(),"runner":args.runner.resolve()};executables={key:identity(path)|{"build":build_identity(path)} for key,path in programs.items()}
        repositories={"ogi_phylo":args.source.resolve(),"libogi":args.libogi_source.resolve(),"ckit":args.ckit_source.resolve()};sources={key:source_identity(path) for key,path in repositories.items()}
        binding=input_binding(args.input);recipe=fixed_recipe();scripts={arm:stdin_source(binding["source"]["path"],arm) for arm in ("reference","direct")};output.parent.mkdir(parents=True,exist_ok=True)
        manifest=dict(schema=SCHEMA,status="prepared",started_utc=datetime.now(timezone.utc).isoformat(),recipe=recipe,configurations=CONFIGURATIONS,
            executables=executables,sources=sources,input_binding=binding,observations=[],raw_records=0,platform=platform.platform(),cpu_affinity=sorted(os.sched_getaffinity(0)),
            proof_policy="ZERO exports; canonical TREE only. Read-only donorwireedge13252 maps reference samplednode12/edge11. Compare copied final geometry/science and source-free sample/ABA ownership, NOT general DAG equivalence/full graph bytes/novel biology; tiny independent literal alternative/shared-descendant DAG tests own stronger science",
            measurement_policy="ONE chain/P1 pair, two fresh whole CLI children. Direct avoids sampledparent/extractedgraph but includes FULL DONOR semantic validation and sourcewide selector plus local/context/snapshot/validation. Different lifetime/LIMIT/preparation shapes are intentional, not a pure-kernel or general DAG-scaling proof. Selection nests setup and alternative nests local; active stage contains both, do not double-add. Ownerpeak/current/LIMIT/VA/wait4RSS differ; no timing/quality gate or statistical claim",
            failure_policy="original argv/stdin/stdout/stderr/wait4 flushed externally BEFORE strict checking; stop first failure, no retry/redraw/overwrite/warmup/preparation/history/20B/PB/state/script exports")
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
        common=None;measurements=[];manifest["status"]="running";save()
        for config in CONFIGURATIONS:
            source=scripts[config["arm"]];command=cli_command(programs["workload"],config)
            packet=run_with_input(command,programs["runner"],source,recipe["timeout_seconds"],recipe["address_space_bytes"])
            manifest["raw_records"]+=1;raw.write(json.dumps(dict(raw_sequence=manifest["raw_records"],configuration=config,**packet),sort_keys=True)+"\n");raw.flush();save()
            audit_invocation(packet,command,source);proof=audit_stdout(packet,config,binding);science=comparison(proof)
            if common is not None and science!=common:raise ValueError("TREE-equivalent copied final science/geometry differs")
            if common is None:common=science
            manifest["observations"].append(dict(configuration=config,raw_sequence=manifest["raw_records"],**proof));measurements.append(measurement_row(config,packet,proof));save();recheck()
            print(f"verified chain-P1-{config['arm']}",flush=True)
        raw.close();raw=None
        with output.open("x",newline="") as stream:
            writer=csv.DictWriter(stream,fieldnames=MEASUREMENT_FIELDS,delimiter="\t");writer.writeheader();writer.writerows({key:row[key] for key in MEASUREMENT_FIELDS} for row in measurements)
        manifest.update(status="complete",completed_utc=datetime.now(timezone.utc).isoformat(),raw_identity=identity(raw_path),output_identity=identity(output));save();print(f"complete: {output}");return 0
    except Exception as failure:
        if raw is not None:raw.close()
        if owned:
            manifest.update(status="failed",failure=str(failure),raw_identity=identity(raw_path));manifest_path.write_text(json.dumps(manifest,indent=2,sort_keys=True)+"\n")
            failure_path.write_text(json.dumps(dict(error=str(failure),traceback=traceback.format_exc()),indent=2)+"\n")
        print(f"Campaign63 failed: {failure}",file=sys.stderr);return 1


if __name__=="__main__":raise SystemExit(main())
