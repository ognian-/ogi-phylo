#!/usr/bin/env python3
"""Four actual CLI shared-atlas extraction/Fitch/survivor workflows.

ONE shared preparation report, independent per-output records, no graph exports.
Historical C53 timing is context, not a newly acquired paired control.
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
import benchmark_larch3_fragment_fitch as flow
from benchmark_larch3_fragment_fitch import MIB, CONFIGURATIONS, INPUT, CLADES, OUTPUT_NAMES, input_binding, cli_command
from benchmark_larch3_fragment_fitch import required, quoted, run_with_input, parse_response, schema, handle, audit_invocation, identity, build_identity, source_identity, archived
from benchmark_larch3_fragment_fitch import FITCH_SCIENCE_FIELDS, VALIDATION_FIELDS

SCHEMA="ogi-phylo-larch3-extract-many-measurement-v1"
INPUT_NAMES=("source","parent_0","frag_0","frag_1","frag_2")
# Independently decoded endpoints of THIS frozen canonical PB/clade recipe.
# Here all incoming records are single, nonidentity changes; endpoint score
# equals record count. This is NOT a generic Fitch or mutation-pool invariant.
CANONICAL_FRAGMENT_ENDPOINTS=((1057,1),(1259,1),(136,1))
BUDGET_FIELDS=("limit_bytes","current_bytes","peak_bytes","scratch_peak_bytes","allocations","tracked_copy_bytes")
BATCH_FIELDS=("source_slot","source_generation","count","published","reserved_bytes","atlas_prepared","cancelled","atlas_nodes","atlas_edges","atlas_leaves","atlas_index_bytes",
    "atlas_validation_ns","atlas_plan_ns","atlas_total_ns","atlas_prepare_ns","total_ns")+tuple("controller_"+k for k in BUDGET_FIELDS)
EXTRACT_JOB_FIELDS=("input","handle_slot","handle_generation","source_node","source_parent","source_edge","preorder_begin","preorder_end","subtree_nodes","subtree_leaves","boundary_entries",
    "anchor_prepared","extracted","verified","published","cancelled","problem","problem_offset",
    "anchor_prepare_ns","extract_ns","verification_ns","extraction_nodes","extraction_edges","extraction_leaves","output_mutations","output_alleles","extraction_workspace_bytes","extraction_payload_copied_bytes",
    "extraction_plan_ns","extraction_emit_ns","extraction_finalize_ns","extraction_total_ns")+tuple("output_"+k for k in BUDGET_FIELDS)
MEASUREMENT_FIELDS=tuple({"atlas_prepare_total_ns":"atlas_prepare_ns","workspace_extract_total_ns":"extract_batch_ns"}.get(k,k) for k in flow.MEASUREMENT_FIELDS)


def fixed_recipe():
    return flow.fixed_recipe()|dict(workspace_effects=19,stdout_lines=50,extraction_calls=1,extraction_jobs=3,fresh_source_atlases=1,
        batch_extract_admission_bytes=1056*MIB,extraction_serial=True)


def stdin_source(path):
    lines=["load(source,"+quoted(path)+");","sample_batch(parent,source,1979,12,1);","extract_many(frag,parent_0,12,13,15);",
        "fitch(assigned,frag_0,frag_1,frag_2);","objects;","validate(assigned_0,assigned_1,assigned_2);","objects;"]
    lines += [f"drop({name});" for name in INPUT_NAMES]
    lines += ["validate(assigned_0,assigned_1,assigned_2);","objects;"]
    return "\n".join(lines+[f"drop({name});" for name in OUTPUT_NAMES]+["objects;","quit;"])+"\n"


def audit_extract_batch(summary,jobs,binding):
    schema(summary,BATCH_FIELDS)
    for k,n in dict(source_slot=1,source_generation=1,count=3,published=3,reserved_bytes=1056*MIB,atlas_prepared=1,cancelled=0,
            atlas_nodes=binding["nodes"],atlas_edges=binding["edges"],atlas_leaves=binding["leaves"],atlas_index_bytes=32*binding["nodes"]).items():required(summary,k,n)
    flow.extraction.budget(summary,"controller",32*MIB,True)
    if required(summary,"atlas_index_bytes")>required(summary,"controller_peak_bytes") or required(summary,"atlas_validation_ns")+required(summary,"atlas_plan_ns")>required(summary,"atlas_total_ns") or required(summary,"atlas_total_ns")>required(summary,"atlas_prepare_ns"):
        raise ValueError("shared full-source atlas/controller/nested timers differ")
    elapsed=required(summary,"atlas_prepare_ns")
    for i,j in enumerate(jobs):
        schema(j,EXTRACT_JOB_FIELDS);c=CLADES[i]
        expected=dict(input=i,handle_slot=2+i,handle_generation=1,source_node=c["node"],source_parent=c["parent"],source_edge=c["edge"],preorder_begin=c["begin"],preorder_end=c["end"],
            subtree_nodes=c["nodes"]-1,subtree_leaves=c["leaves"],boundary_entries=31,output_mutations=c["mutations"],output_alleles=c["alleles"],
            anchor_prepared=1,extracted=1,verified=1,published=1,cancelled=0,problem=0,problem_offset=0,extraction_nodes=c["nodes"],extraction_edges=c["edges"],extraction_leaves=c["leaves"])
        for k,n in expected.items():required(j,k,n)
        flow.extraction.budget(j,"output",128*MIB,False)
        if required(j,"extraction_workspace_bytes")>required(j,"output_peak_bytes") or not 0<required(j,"extraction_payload_copied_bytes")<=required(j,"output_tracked_copy_bytes"):
            raise ValueError("independent extraction workspace/copy charges differ")
        if sum(required(j,k) for k in ("extraction_plan_ns","extraction_emit_ns","extraction_finalize_ns"))>required(j,"extraction_total_ns") or required(j,"extraction_total_ns")>required(j,"extract_ns"):
            raise ValueError("native extraction timers exceed outer per-output phase")
        elapsed+=sum(required(j,k) for k in ("anchor_prepare_ns","extract_ns","verification_ns"))
    if elapsed>required(summary,"total_ns"):raise ValueError("shared atlas plus SERIAL output phases exceed workspace batch total")


def audit_stdout(packet,config,binding):
    if packet["returncode"] or packet["timed_out"]:raise RuntimeError("original extract-many CLI failed: "+packet["stderr"])
    if packet["stderr"]:raise ValueError("successful actual CLI emitted diagnostics")
    for k in ("process_wall_seconds","peak_rss_kib","user_seconds","system_seconds"):
        n=float(packet["native_measurements"].get(k,"nan"))
        if not math.isfinite(n) or n<0:raise ValueError("actual wait4 observation missing/nonfinite")
    rows=[parse_response(l) for l in packet["stdout"].splitlines()];at=0
    def take(kind,name=None):
        nonlocal at
        if at==len(rows) or rows[at][:2]!=(kind,name):raise ValueError(f"unexpected/missing response {kind} {name}")
        r=rows[at][2];at+=1;return r
    loaded=take("loaded","source");schema(loaded,("handle","loads"),("handle",));required(loaded,"loads",1)
    if handle(loaded["handle"])!=(0,1):raise ValueError("loaded source handle differs")
    sample=take("sample_batch","parent");parent=take("sample_job","parent_0");science=flow.extraction.audit_sample(sample,parent,config,binding)
    batch=take("extract_many","frag");extract_jobs=[take("extract_job",f"frag_{i}") for i in range(3)];audit_extract_batch(batch,extract_jobs,binding)
    fitch=take("fitch","assigned");jobs=[take("fitch_job",n) for n in OUTPUT_NAMES];fitch_science=flow.audit_fitch(fitch,jobs,config)
    for extracted,assigned,(score,ua_score) in zip(extract_jobs,jobs,CANONICAL_FRAGMENT_ENDPOINTS):
        required(extracted,"output_mutations",score)
        required(assigned,"source_score",score);required(assigned,"source_ua_score",ua_score)
    names=INPUT_NAMES+OUTPUT_NAMES;first=flow.inventory(take,names,binding,jobs)
    required(parent,"output_current_bytes",int(first[1][1]["private_owned_bytes"]))
    for x,g in zip(extract_jobs,first[1][2:5]):required(x,"output_current_bytes",int(g["private_owned_bytes"]))
    for j,g in zip(jobs,first[1][5:]):required(j,"output_current_bytes",int(g["private_owned_bytes"]))
    validations=[flow.validation(take,config,binding,jobs,first[1],True)];second=flow.inventory(take,names,binding,jobs)
    if first!=second:raise ValueError("explicit read-only validation changed copied inventory/owners")
    def dropped(name,remaining,private_count,previous):
        r=take("dropped",name);schema(r,("handle","retained_graphs","loads","workspace_owned_bytes","reserved_bytes"),("handle",))
        if handle(r["handle"])!=(flow.slot(name),1):raise ValueError("dropped owner identity differs")
        for k,n in dict(retained_graphs=remaining,loads=1,reserved_bytes=(512+128*private_count)*MIB).items():required(r,k,n)
        actual=required(r,"workspace_owned_bytes");minimum=0 if name=="source" else int(first[1][flow.slot(name)]["private_owned_bytes"])
        if actual>=previous or previous-actual<minimum or actual>required(r,"reserved_bytes"):raise ValueError("drop did not release its actual owner charge")
        return r
    previous=int(first[0]["owned_bytes"])
    for i,n in enumerate(INPUT_NAMES):r=dropped(n,7-i,7-i,previous);previous=int(r["workspace_owned_bytes"])
    validations.append(flow.validation(take,config,binding,jobs,first[1],False));third=flow.inventory(take,OUTPUT_NAMES,binding,jobs)
    required(r,"workspace_owned_bytes",int(third[0]["owned_bytes"]))
    if third[1]!=first[1][5:]:raise ValueError("assigned fragment owners changed after ALL five inputs dropped")
    for i,n in enumerate(OUTPUT_NAMES):r=dropped(n,2-i,2-i,previous);previous=int(r["workspace_owned_bytes"])
    final=flow.inventory(take,(),binding,jobs);required(r,"workspace_owned_bytes",int(final[0]["owned_bytes"]))
    if at!=len(rows) or len(rows)!=50:raise ValueError("extra/missing actual effect/response/prompt")
    work=[[{k:j[k] for k in VALIDATION_FIELDS} for j in v[1]] for v in validations]
    if work[0]!=work[1]:raise ValueError("assigned role validation work changes after source destruction")
    sequential=required(sample,"total_ns")+required(batch,"total_ns")+required(fitch,"initialization_ns")+required(fitch,"batch_ns")+sum(int(v[0]["total_ns"]) for v in validations)
    if sequential/1e9>float(packet["native_measurements"]["process_wall_seconds"])+1e-6:raise ValueError("disjoint native phases exceed whole CLI wall")
    return dict(science=science,sample=sample,extraction_batch=batch,extraction_jobs=extract_jobs,fitch=fitch,fitch_jobs=jobs,fitch_science=fitch_science,validations=validations,
        validation_work=work,inventories=[p[0] for p in (first,second,third,final)],graphs=[p[1] for p in (first,second,third,final)])


def measurement_row(config,packet,proof):
    return config|packet["native_measurements"]|dict(sample_batch_ns=proof["sample"]["batch_ns"],atlas_prepare_ns=proof["extraction_batch"]["atlas_prepare_ns"],extract_batch_ns=proof["extraction_batch"]["total_ns"],
        fitch_initialization_ns=proof["fitch"]["initialization_ns"],fitch_batch_ns=proof["fitch"]["batch_ns"],validation_before_ns=proof["validations"][0][0]["batch_ns"],validation_survivor_ns=proof["validations"][1][0]["batch_ns"],
        fitch_peak_active=proof["fitch"]["peak_active_job_lifetimes"],validation_peak_active=proof["validations"][1][0]["peak_active_job_lifetimes"],fitch_controller_peak_bytes=proof["fitch"]["controller_peak_bytes"],
        assigned_output_peak_sum_bytes=sum(int(j["output_peak_bytes"]) for j in proof["fitch_jobs"]),assigned_current_bytes=proof["inventories"][2]["private_owned_bytes"],
        owned_after_input_drops_bytes=proof["inventories"][2]["owned_bytes"],final_main_bytes=proof["inventories"][-1]["main_owned_bytes"])


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    for k in ("workload","runner","output"):parser.add_argument("--"+k,type=Path,required=True)
    parser.add_argument("--input",type=Path,default=INPUT)
    for k,d in (("source",Path(__file__).resolve().parents[1]),("libogi-source",Path("/home/ogi-agent/github/libogi")),("ckit-source",Path("/home/ogi-agent/github/ckit"))):parser.add_argument("--"+k,type=Path,default=d)
    args=parser.parse_args();manifest=raw=None;owned=False
    try:
        output=archived(args.output);manifest_path,raw_path,failure_path=(Path(str(output)+s) for s in (".manifest.json",".runs.jsonl.gz",".failure.json"))
        if any(p.exists() for p in (output,manifest_path,raw_path,failure_path)):raise ValueError("epoch exists; preserve original attempts and choose fresh paths")
        programs={"workload":args.workload.resolve(),"runner":args.runner.resolve()};executables={k:identity(p)|{"build":build_identity(p)} for k,p in programs.items()}
        repositories={"ogi_phylo":args.source.resolve(),"libogi":args.libogi_source.resolve(),"ckit":args.ckit_source.resolve()};sources={k:source_identity(p) for k,p in repositories.items()}
        binding=input_binding(args.input);recipe=fixed_recipe();source=stdin_source(binding["source"]["path"]);output.parent.mkdir(parents=True,exist_ok=True)
        manifest=dict(schema=SCHEMA,status="prepared",started_utc=datetime.now(timezone.utc).isoformat(),recipe=recipe,configurations=CONFIGURATIONS,executables=executables,sources=sources,input_binding=binding,
            observations=[],raw_records=0,platform=platform.platform(),cpu_affinity=sorted(os.sched_getaffinity(0)),
            proof_policy="ONE shared atlas report, three independent exact-verified anchor/output reports, downstream fragment-Fitch/role validation/private owner survival after ALL five inputs drop. Zero exports: fullbyte/genome/independent optimum proofs belong tiny native literal/dense/direct single-vs-batch tests",
            measurement_policy="single whole CLI observation/config. ONE fresh FULL-source atlas then SERIAL extract/verify bodies; outer atlas_prepare_ns nests in workspace batch total. Per-output native phase timers nest further; shared work never repeated into job records. Historical C53 three-atlas timings are context, not fresh paired controls/statistics/speed gate. Fitch capacity4/job lifetimes<=3 vs validation effective3 not CPU/within-query parallelism; owner/current/LIMIT/VA/RSS differ",
            failure_policy="original argv/stdin/stdout/stderr/wait4 flushed BEFORE checking; stop first failure without retry/redraw/overwrite/extra child/history/PB/state/script exports")
        with manifest_path.open("x") as stream:stream.write(json.dumps(manifest,indent=2,sort_keys=True)+"\n")
        owned=True;raw=gzip.open(raw_path,"xt",encoding="utf-8")
        def save():manifest_path.write_text(json.dumps(manifest,indent=2,sort_keys=True)+"\n")
        def recheck():
            if input_binding(args.input)!=binding:raise ValueError("frozen input changed")
            for k,p in programs.items():
                if identity(p)|{"build":build_identity(p)}!=executables[k]:raise ValueError("frozen executable/build changed")
            for k,p in repositories.items():
                now=source_identity(p)
                if any(now[f]!=sources[k][f] for f in ("commit","source_sha256")):raise ValueError("frozen source changed")
        reference=None;measurements=[];manifest["status"]="running";save()
        for config in CONFIGURATIONS:
            command=cli_command(programs["workload"],config);packet=run_with_input(command,programs["runner"],source,recipe["timeout_seconds"],recipe["address_space_bytes"])
            manifest["raw_records"]+=1;raw.write(json.dumps(dict(raw_sequence=manifest["raw_records"],configuration=config,**packet),sort_keys=True)+"\n");raw.flush();save()
            audit_invocation(packet,command,source);proof=audit_stdout(packet,config,binding);comparable={k:proof[k] for k in ("science","fitch_science","validation_work")}
            if reference is not None and comparable!=reference:raise ValueError("role-specific scientific work differs across configurations")
            if reference is None:reference=comparable
            manifest["observations"].append(dict(configuration=config,raw_sequence=manifest["raw_records"],**proof));measurements.append(measurement_row(config,packet,proof));save();recheck();print(f"verified {config['storage']}-P{config['workers']}",flush=True)
        raw.close();raw=None
        with output.open("x",newline="") as stream:
            writer=csv.DictWriter(stream,fieldnames=MEASUREMENT_FIELDS,delimiter="\t");writer.writeheader();writer.writerows({k:r[k] for k in MEASUREMENT_FIELDS} for r in measurements)
        manifest.update(status="complete",completed_utc=datetime.now(timezone.utc).isoformat(),raw_identity=identity(raw_path),output_identity=identity(output));save();print(f"complete: {output}");return 0
    except Exception as failure:
        if raw is not None:raw.close()
        if owned:
            manifest.update(status="failed",failure=str(failure));manifest_path.write_text(json.dumps(manifest,indent=2,sort_keys=True)+"\n")
            failure_path.write_text(json.dumps(dict(error=str(failure),traceback=traceback.format_exc()),indent=2)+"\n")
        print(f"Campaign54 failed: {failure}",file=sys.stderr);return 1


if __name__=="__main__":raise SystemExit(main())
