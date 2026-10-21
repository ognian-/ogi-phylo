#!/usr/bin/env python3
"""Eight fresh children: request-final versus ordered one-owner fragment merge.

Both arms seed/snapshot once. The unchanged repeated real10k fragment checks
copied science, staged work and source-free ownership, not novel biology or
the order-sensitive scientific proof supplied by independent tiny native tests.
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

import benchmark_larch3_merge_fragments as ordered
from benchmark_larch3_merge_fragment import MIB, INPUT, OUTPUT_FIELDS, VALIDATION_FIELDS
from benchmark_larch3_merge_fragment import required, quoted, run_with_input, parse_response, schema, handle, budget
from benchmark_larch3_merge_fragment import audit_invocation, identity, build_identity, source_identity, archived

SCHEMA="ogi-phylo-larch3-merge-fragments-final-measurement-v1"
CONFIGURATIONS=[dict(storage=storage,workers=workers,arm=arm)
    for storage in ("chain","cdra") for workers in (1,4) for arm in ("ordered","final")]
COMMON_FIELDS=ordered.single.owners.ORDINARY_FIELDS
INPUT_FIELDS=ordered.INPUT_FIELDS
BATCH_FIELDS=tuple("batch_"+key for key in """attempted complete count stage_attempted staged attach_attempted attached final_prefix_nodes
    total_ns problem problem_offset setup_ns validation_ns local_ns context_ns statistics_ns local_nodes internal_edges context_attachments
    context_node_scans context_partition_probes statistics_leaf_sets projection_edges projection_mutations projection_alleles
    projection_shared_updates projection_copied_materializations projection_copied_builds""".split())
FINAL_FIELDS=COMMON_FIELDS+BATCH_FIELDS
FRAGMENT_FIELDS=tuple("index source stage_attempted staged attach_attempted attached problem problem_offset stage_ns attach_ns".split())
MEASUREMENT_FIELDS=("storage","workers","arm","process_wall_seconds","peak_rss_kib","user_seconds","system_seconds",
    "parent_sample_ns","extract_ns","merge_ns","snapshot_count","snapshot_ns","base_add_ns",
    "ordered_fragment_attempt_ns","final_batch_ns","final_stage_active_ns","final_attach_active_ns",
    "local_nodes","internal_edges","context_attachments","context_node_scans","context_partition_probes",*OUTPUT_FIELDS,
    "joined_current_bytes","merger_peak_bytes","output_peak_bytes","merge_allocations","merge_tracked_copy_bytes",
    "merge_admission_bytes","survivor_validation_ns","survivor_sample_ns","final_main_bytes")


def fixed_recipe():
    return {key:value for key,value in ordered.single.fixed_recipe().items() if key not in (
        "merge_fragment_calls","merge_inputs","snapshot_count","complete_graphs_added","local_fragment_successes","expected_contexts",
        "workspace_effects","stdout_lines","inventory_graph_counts","merge_admission_bytes")}|dict(
        children=8,arms=["ordered","final"],fragment_arguments=["frag_0"]*3,merge_inputs=["source","frag_0","frag_0","frag_0"],
        merge_calls=1,complete_graphs_added=1,local_inputs=3,contexts_per_fragment=1,snapshot_count=1,
        workspace_effects=21,stdout_lines={"ordered":45,"final":48},inventory_graph_counts=[3,4,4,1,2,1,0],
        merge_admission_bytes=1152*MIB,ordered_fragment_calls=3,final_native_batch_calls=1,final_staged=3,final_attached=3,
        final_prefix_nodes=13299,final_context_node_scans=3*13298,final_common_input_rows=4,final_fragment_rows=3,
        proof_scope="same unchanged fragment/local work and final copied geometry; tiny literal native tests own reversed-prerequisite/context-set proof; no three-vs-one materialization or occurrence-history equivalence claim")


def input_binding(path):return ordered.single.input_binding(path)|dict(fragment_arguments=["frag_0"]*3,arms=["ordered","final"])
def cli_command(workload,config):return ordered.single.cli_command(workload,config)


def stdin_source(path,arm):
    if arm not in ("ordered","final"):raise ValueError("unknown frozen final-context arm")
    command="merge_fragments_final" if arm=="final" else "merge_fragments"
    return "\n".join(["load(source,"+quoted(path)+");","sample_batch(parent,source,1979,12,1);","extract_many(frag,parent_0,12);",
        "objects;",command+"(joined,source,frag_0,frag_0,frag_0);","objects;","validate(joined);","objects;",
        "drop(source);","drop(parent_0);","drop(frag_0);","validate(joined);","objects;",
        "sample_batch(probe,joined,1979,12,1);","objects;","drop(joined);","validate(probe_0);","objects;",
        "drop(probe_0);","objects;","quit;"])+"\n"


def audit_final(row,inputs,fragments,config,binding,fragment):
    schema(row,FINAL_FIELDS,("handle",))
    if row["handle"]!="3:1" or len(inputs)!=4 or len(fragments)!=3:raise ValueError("request-final destination/row count differs")
    exact=dict(count=4,added=4,published=1,reserved_bytes=1152*MIB,workers_requested=config["workers"],workers_used=1,
        snapshot_attempted=1,snapshot_complete=1,validated=1,cancelled=0,graphs_added=1,
        source_nodes=binding["nodes"],source_edges=binding["edges"],add_calls=1,add_successes=1,add_failures=0,
        projection_edges=binding["edges"],projection_mutations=binding["mutations"],projection_alleles=binding["source_alleles"],
        projection_shared_updates=binding["mutations"],alternative_scanned_edges=binding["edges"],alternative_checks=0,
        output_nodes=binding["nodes"],output_edges=binding["edges"],output_mutations=binding["mutations"],output_alleles=binding["source_alleles"],
        snapshot_clade_assignments=binding["edges"],validated_nodes=binding["nodes"],validated_edges=binding["edges"],
        duplicate_nodes=3*696,duplicate_edges=3*696,batch_attempted=1,batch_complete=1,batch_count=3,
        batch_stage_attempted=3,batch_staged=3,batch_attach_attempted=3,batch_attached=3,batch_final_prefix_nodes=binding["nodes"],
        batch_problem=0,batch_problem_offset=0,batch_local_nodes=3*696,batch_internal_edges=3*695,batch_context_attachments=3,
        batch_context_node_scans=3*(binding["nodes"]-1),batch_statistics_leaf_sets=0,batch_projection_edges=3*696,
        batch_projection_mutations=3*int(fragment["output_mutations"]),batch_projection_alleles=3*int(fragment["output_alleles"]),
        batch_projection_shared_updates=3*int(fragment["output_mutations"]),batch_projection_copied_materializations=0,batch_projection_copied_builds=0)
    for key,value in exact.items():required(row,key,value)
    if required(row,"batch_context_partition_probes")<3:raise ValueError("request-final actual partition probes omitted")
    for index,(item,source) in enumerate(zip(inputs,("0:1","2:1","2:1","2:1"))):
        schema(item,INPUT_FIELDS,("source",))
        if item["source"]!=source:raise ValueError("request-final copied common input identity differs")
        for key,value in dict(index=index,attempted=1,added=1,problem=0,problem_offset=0).items():required(item,key,value)
    for index,(item,common) in enumerate(zip(fragments,inputs[1:])):
        schema(item,FRAGMENT_FIELDS,("source",))
        if item["source"]!="2:1" or item["source"]!=common["source"]:raise ValueError("staged input source differs from its common row")
        for key,value in dict(index=index,stage_attempted=1,staged=1,attach_attempted=1,attached=1,problem=0,problem_offset=0).items():required(item,key,value)
        required(common,"add_ns",required(item,"stage_ns")+required(item,"attach_ns"))
    budget(row,"merger",256*MIB,True);budget(row,"output",128*MIB,False)
    if required(row,"add_attempt_ns")>required(inputs[0],"add_ns"):raise ValueError("ordinary BASE attempt exceeds its wrapper interval")
    total=required(row,"batch_total_ns")
    phases=sum(required(row,"batch_"+key+"_ns") for key in ("setup","validation","local","context","statistics"))
    active=sum(required(item,"stage_ns")+required(item,"attach_ns") for item in fragments)
    if phases>total or active+required(row,"batch_statistics_ns")>total:raise ValueError("request-final disjoint phase/active work exceeds batch total")
    # Five work phases overlap stage/attach envelopes: do NOT add both views.
    if required(inputs[0],"add_ns")+total+sum(required(row,key) for key in ("initialize_ns","snapshot_ns","validation_ns"))>required(row,"total_ns"):
        raise ValueError("BASE/batch/snapshot/validation intervals exceed resident total")
    return {key:row[key] for key in FINAL_FIELDS if key not in ("handle","workers_requested") and not key.endswith("_ns") and not any(term in key for term in ("bytes","allocations"))}


def audit_stdout(packet,config,binding):
    if packet["returncode"] or packet["timed_out"]:raise RuntimeError("original final-context CLI failed: "+packet["stderr"])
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
    if loaded["handle"]!="0:1":raise ValueError("MAIN-owned BASE identity differs")
    sample=take("sample_batch","parent");parent=take("sample_job","parent_0")
    parent_science=ordered.single.audit_sample(sample,parent,config,binding,"0:1","1:1",672)
    extraction=take("extract_many","frag");fragment=take("extract_job","frag_0");ordered.single.audit_extraction(extraction,fragment,binding)
    expected=dict(source=dict(handle="0:1",kind="loaded_dag",nodes=binding["nodes"],edges=binding["edges"],mutations=binding["mutations"]),
        parent_0=dict(handle="1:1",kind="sampled_tree",nodes=parent["selected_nodes"],edges=parent["selected_edges"],mutations=parent["selected_mutations"],
            private_owned_bytes=parent["output_current_bytes"],private_reserved_bytes=parent["output_limit_bytes"]),
        frag_0=dict(handle="2:1",kind="anchored_fragment",nodes=fragment["extraction_nodes"],edges=fragment["extraction_edges"],mutations=fragment["output_mutations"],
            private_owned_bytes=fragment["output_current_bytes"],private_reserved_bytes=fragment["output_limit_bytes"]))
    live=["source","parent_0","frag_0"];inventories=[ordered.single.owners.inventory(take,live,expected)]
    tag="merge_fragments_final" if config["arm"]=="final" else "merge_fragments"
    merged=take(tag,"joined");inputs=[take(tag+"_input","joined") for _ in range(4)]
    staged=[take(tag+"_fragment","joined") for _ in range(3)] if config["arm"]=="final" else []
    if config["arm"]=="final":merge_science=audit_final(merged,inputs,staged,config,binding,fragment)
    elif config["arm"]=="ordered":merge_science=ordered.audit_merge(merged,inputs,config,binding,fragment,"3:1","0:1",1152,3)
    else:raise ValueError("unknown frozen final-context arm")
    expected["joined"]=dict(handle="3:1",kind="merged_result",nodes=merged["output_nodes"],edges=merged["output_edges"],mutations=merged["output_mutations"],
        private_owned_bytes=merged["output_current_bytes"],private_reserved_bytes=merged["output_limit_bytes"])
    live.append("joined");joined=ordered.single.owners.inventory(take,live,expected);inventories.append(joined)
    if joined[1][:3]!=inventories[0][1]:raise ValueError("merge changes original input observations")
    validations=[ordered.single.owners.validation(take,config,("joined",),joined[1],expected,live)]
    readonly=ordered.single.owners.inventory(take,live,expected);inventories.append(readonly)
    if readonly!=joined:raise ValueError("read-only validation changes retained owners")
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
    validations.append(ordered.single.owners.validation(take,config,("joined",),joined[1],expected,live))
    survivor=ordered.single.owners.inventory(take,live,expected);inventories.append(survivor)
    if current!=int(survivor[0]["owned_bytes"]) or survivor[1]!=joined[1][-1:]:raise ValueError("joined changes after ALL inputs die")
    probe_batch=take("sample_batch","probe");probe=take("sample_job","probe_0")
    probe_science=ordered.single.audit_sample(probe_batch,probe,config,binding,"3:1","0:2",800)
    expected["probe_0"]=dict(handle="0:2",kind="sampled_tree",nodes=probe["selected_nodes"],edges=probe["selected_edges"],mutations=probe["selected_mutations"],
        private_owned_bytes=probe["output_current_bytes"],private_reserved_bytes=probe["output_limit_bytes"])
    live=["probe_0","joined"];sampled=ordered.single.owners.inventory(take,live,expected);inventories.append(sampled)
    if sampled[1][1:]!=survivor[1]:raise ValueError("source-free sampling changes joined owner")
    current=int(sampled[0]["owned_bytes"]);drop("joined")
    validations.append(ordered.single.owners.validation(take,config,("probe_0",),sampled[1],expected,live))
    descendant=ordered.single.owners.inventory(take,live,expected);inventories.append(descendant)
    if current!=int(descendant[0]["owned_bytes"]) or descendant[1]!=sampled[1][:1]:raise ValueError("descendant changes after joined owner dies")
    drop("probe_0");cleared=ordered.single.owners.inventory(take,live,expected);inventories.append(cleared)
    if current!=int(cleared[0]["owned_bytes"]) or at!=len(rows) or len(rows)!=fixed_recipe()["stdout_lines"][config["arm"]]:raise ValueError("extra/missing effect/response or final owner")
    work=[[{key:job[key] for key in VALIDATION_FIELDS} for job in validation[1]] for validation in validations]
    if work[0]!=work[1]:raise ValueError("joined validation work changes after source destruction")
    for entries in work:
        for key,value in dict(tree_fast_path=1,nodes_checked=binding["nodes"],edges_checked=binding["edges"]).items():required(entries[0],key,value)
    sequential=sum(required(item,"total_ns") for item in (sample,extraction,merged,probe_batch))+sum(required(item[0],"total_ns") for item in validations)
    if sequential/1e9>float(packet["native_measurements"]["process_wall_seconds"]):raise ValueError("disjoint wrapper intervals exceed whole actual CLI wall")
    return dict(parent_science=parent_science,probe_science=probe_science,sample=sample,parent=parent,extraction_batch=extraction,fragment=fragment,
        merge=merged,merge_inputs=inputs,staged_fragments=staged,merge_science=merge_science,probe_batch=probe_batch,probe=probe,
        validations=validations,validation_work=work,inventories=[item[0] for item in inventories],graphs=[item[1] for item in inventories])


def comparison(proof):
    # Actual new batch and legacy ordered counters remain SEPARATE contracts.
    return {key:proof[key] for key in ("parent_science","probe_science","validation_work")}|dict(
        final_geometry={key:proof["merge"][key] for key in OUTPUT_FIELDS})


def measurement_row(config,packet,proof):
    row=proof["merge"];final=config["arm"]=="final";prefix="batch_" if final else "fragment_"
    return config|packet["native_measurements"]|dict(parent_sample_ns=proof["sample"]["total_ns"],extract_ns=proof["extraction_batch"]["total_ns"],
        merge_ns=row["total_ns"],snapshot_count=1,snapshot_ns=row["snapshot_ns"],base_add_ns=proof["merge_inputs"][0]["add_ns"],
        ordered_fragment_attempt_ns=0 if final else row["fragment_attempt_ns"],final_batch_ns=row["batch_total_ns"] if final else 0,
        final_stage_active_ns=sum(required(item,"stage_ns") for item in proof["staged_fragments"]),
        final_attach_active_ns=sum(required(item,"attach_ns") for item in proof["staged_fragments"]),
        **{key:row[prefix+key] for key in ("local_nodes","internal_edges","context_attachments","context_node_scans","context_partition_probes")},
        **{key:row[key] for key in OUTPUT_FIELDS},joined_current_bytes=row["output_current_bytes"],merger_peak_bytes=row["merger_peak_bytes"],output_peak_bytes=row["output_peak_bytes"],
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
        programs={"workload":args.workload.resolve(),"runner":args.runner.resolve()}
        executables={key:identity(path)|{"build":build_identity(path)} for key,path in programs.items()}
        repositories={"ogi_phylo":args.source.resolve(),"libogi":args.libogi_source.resolve(),"ckit":args.ckit_source.resolve()}
        sources={key:source_identity(path) for key,path in repositories.items()}
        binding=input_binding(args.input);recipe=fixed_recipe();scripts={arm:stdin_source(binding["source"]["path"],arm) for arm in ("ordered","final")}
        output.parent.mkdir(parents=True,exist_ok=True)
        manifest=dict(schema=SCHEMA,status="prepared",started_utc=datetime.now(timezone.utc).isoformat(),recipe=recipe,configurations=CONFIGURATIONS,
            executables=executables,sources=sources,input_binding=binding,observations=[],raw_records=0,platform=platform.platform(),cpu_affinity=sorted(os.sched_getaffinity(0)),
            proof_policy="ZERO exports: SAME unchanged proper subtree12 repeated3. Compare copied science/geometry and input-drop/sampled-descendant ownership, NOT new biology/full graph bytes or bitwise input-order independence. Native tiny reversed-prerequisite literal tests own final-context scientific proof; legacy ordered work and NEW batch stage/attachment reports remain distinct",
            measurement_policy="ONE fresh pair/config, eight whole CLI children. BOTH arms one complete BASE/owner/snapshot/output; no previous three-vs-one materialization claim. Final all locals stage then three final-prefix root scans; active stage/attach row time excludes waiting, five work phases overlap those envelopes. Do not sum both views. SERIAL1; LIMIT/current/ownerpeak/VA/wait4RSS differ; no statistical timing/scaling/quality/allocator gate",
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
        reference=None;per_arm={};measurements=[];manifest["status"]="running";save()
        for config in CONFIGURATIONS:
            source=scripts[config["arm"]];command=cli_command(programs["workload"],config)
            packet=run_with_input(command,programs["runner"],source,recipe["timeout_seconds"],recipe["address_space_bytes"])
            manifest["raw_records"]+=1
            raw.write(json.dumps(dict(raw_sequence=manifest["raw_records"],configuration=config,**packet),sort_keys=True)+"\n");raw.flush();save()
            audit_invocation(packet,command,source);proof=audit_stdout(packet,config,binding);common=comparison(proof)
            if reference is not None and common!=reference:raise ValueError("paired copied science/geometry differs")
            if reference is None:reference=common
            same_arm=dict(native=proof["merge_science"],stages=[{key:value for key,value in item.items() if not key.endswith("_ns")} for item in proof["staged_fragments"]])
            if config["arm"] in per_arm and same_arm!=per_arm[config["arm"]]:raise ValueError("same-arm native work/progress differs across backing/workers")
            per_arm[config["arm"]]=same_arm
            manifest["observations"].append(dict(configuration=config,raw_sequence=manifest["raw_records"],**proof))
            measurements.append(measurement_row(config,packet,proof));save();recheck()
            print(f"verified {config['storage']}-P{config['workers']}-{config['arm']}",flush=True)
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
        print(f"Campaign62 failed: {failure}",file=sys.stderr);return 1


if __name__=="__main__":raise SystemExit(main())
