#!/usr/bin/env python3
"""Four actual CLI observations of bounded validation across independent graphs.

No graph exports: large controls prove copied reports/ownership, not complete
graph/genome immutability. Independent tiny native tests own that stronger proof.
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
from benchmark_loaders import build_identity, source_identity
from benchmark_spr import identity
from benchmark_larch3_sample_batch import INPUT, SUMMARY_FIELDS, JOB_FIELDS, archived, input_binding, required
from benchmark_larch3_stay import MIB, CONFIGURATIONS, OBJECT_FIELDS, SCIENCE_FIELDS, quoted, run_with_input, response, schema, handle, audit_invocation

SCHEMA="ogi-phylo-larch3-validate-measurement-v1"
VALIDATION_FIELDS=("tree_fast_path","nodes_checked","edges_checked","leaf_set_nodes","leaf_set_index_bytes","leaf_union_visits",
    "leaf_multiway_calls","leaf_multiway_operands","leaf_multiway_node_visits","leaf_multiway_new_branches","leaf_multiway_workspace_bytes",
    "genome_branch_visits","genome_leaf_visits","genome_shared_subtrees_skipped","genome_shared_entries_skipped")
BUDGET_FIELDS=("limit_bytes","current_bytes","peak_bytes","scratch_peak_bytes","allocations","tracked_copy_bytes")
VALIDATION_SUMMARY_FIELDS=("count","workers_requested","workers_used","submitted","succeeded","failed","cancelled","peak_active_job_lifetimes",
    "reserved_bytes","native_aggregate_reserved_bytes","control_bytes","total_ns","prepare_ns","batch_ns")+tuple("controller_"+k for k in BUDGET_FIELDS)
VALIDATION_JOB_FIELDS=("input","source_slot","source_generation","status","problem","problem_offset","validation_ns","scratch_limit_bytes",
    "scratch_current_bytes","scratch_peak_bytes","scratch_tagged_peak_bytes","scratch_allocations","scratch_tracked_copy_bytes")+VALIDATION_FIELDS
MEASUREMENT_FIELDS=("storage","workers","process_wall_seconds","peak_rss_kib","user_seconds","system_seconds","sample_batch_ns",
    "validation_four_ns","validation_single_ns","validation_survivor_ns","validation_entered","validation_nodes_checked","validation_edges_checked",
    "validation_peak_active_four","validation_native_reserved_max_bytes","validation_workspace_reserved_max_bytes","validation_scratch_peak_max_bytes",
    "validation_controller_peak_max_bytes","retained_output_bytes","final_main_bytes")


def fixed_recipe():
    return dict(children=4,resident_loads=1,seed=1979,start=12,count=4,logical_ids=[12,13,14,15],workspace_effects=15,
        validation_counts=[4,1,1],validation_jobs=6,objects_graph_counts=[5,5,4,0],loads=1,inspections=0,
        pb_exports=0,state_exports=0,script_exports=0,warmups=0,retries=0,preparation_children=0,history_walks=0,runs_20B=0,
        main_bytes=512*MIB,parser_bytes=16*MIB,controller_bytes=32*MIB,score_bytes=32*MIB,output_bytes=128*MIB,aggregate_bytes=2048*MIB,
        sample_admission_bytes=1056*MIB,validation_four_admission_bytes=1184*MIB,validation_single_admission_bytes=1088*MIB,
        timeout_seconds=300,address_space_bytes=256<<30)


def stdin_source(path):
    lines=["load(source,"+quoted(path)+");","sample_batch(out,source,1979,12,4);","objects;",
        "validate(source,out_0,out_1,out_2);","validate(out_3);","objects;","drop(source);","validate(out_3);","objects;"]
    return "\n".join(lines+[f"drop(out_{i});" for i in range(4)]+["objects;","quit;"])+"\n"


def cli_command(workload,config):
    recipe=fixed_recipe();command=[str(workload),"--storage",config["storage"],"--workers",str(config["workers"])]
    for flag in ("memory","parser","controller","score","output","aggregate"):
        command += ["--"+flag+"-bytes",str(recipe["main_bytes" if flag=="memory" else flag+"_bytes"])]
    return command


def audit_sampling(batch,jobs,config,binding):
    schema(batch,("source",)+SUMMARY_FIELDS,("source",))
    if handle(batch["source"])!=(0,1):raise ValueError("sample batch uses a different loaded owner")
    for key,n in dict(seed=1979,start=12,count=4,published=4,reserved_bytes=1056*MIB,source_prepared=1,cancelled=0,
            workers_requested=config["workers"],workers_used=config["workers"],submitted=4,succeeded=4,failed=0,cancelled_jobs=0,
            controller_limit_bytes=32*MIB,controller_current_bytes=0).items():required(batch,key,n)
    if not 0<required(batch,"controller_peak_bytes")<=32*MIB or required(batch,"controller_scratch_peak_bytes")>required(batch,"controller_peak_bytes"):
        raise ValueError("sampling controller current/peak/scratch exceeds limit")
    if sum(required(batch,k) for k in ("source_prepare_ns","batch_prepare_ns","batch_ns"))>required(batch,"total_ns"):
        raise ValueError("sampling stages exceed enclosing attempt")
    if not 512*MIB<required(batch,"native_aggregate_reserved_bytes")<=1056*MIB or not 0<required(batch,"native_owned_live_bytes")<=required(batch,"native_owned_peak_upper_bound_bytes")<=1056*MIB:
        raise ValueError("sampling native admission/live/peak scope differs")
    science=[]
    for i,job in enumerate(jobs):
        schema(job,("id","handle")+JOB_FIELDS,("handle",))
        if handle(job["handle"])!=(i+1,1):raise ValueError("sample owner handles alias/reorder")
        for key,n in dict(id=12+i,status=2,problem=0,problem_offset=0,selected_nodes=binding["nodes"],selected_edges=binding["edges"],
                selected_mutations=binding["mutations"],selected_alleles=binding["source_alleles"],clades=binding["edges"],choice_groups=0,rng_draws=0,
                source_edges_examined=binding["edges"],validation_nodes=binding["nodes"],validation_edges=binding["edges"],
                validation_clades=binding["edges"],validation_leaves=binding["leaves"],output_limit_bytes=128*MIB).items():required(job,key,n)
        if not 0<required(job,"output_current_bytes")<=required(job,"output_peak_bytes")<=128*MIB or not 0<required(job,"output_scratch_peak_bytes")<=required(job,"output_peak_bytes"):
            raise ValueError("sample output current/peak/scratch differs")
        if not 0<required(job,"workspace_bytes")<=required(job,"output_peak_bytes") or not 0<required(job,"payload_copied_bytes")<=required(job,"output_tracked_copy_bytes") or required(job,"output_allocations")==0:
            raise ValueError("sample positive charged work absent")
        if sum(required(job,k) for k in ("plan_ns","emit_ns","genome_ns","finalize_ns"))>required(job,"sampling_ns") or required(job,"semantics_ns")+required(job,"embedding_ns")>required(job,"validation_ns") or required(job,"sampling_ns")+required(job,"validation_ns")>required(batch,"batch_ns"):
            raise ValueError("sample stages exceed enclosing intervals")
        science.append({k:job[k] for k in SCIENCE_FIELDS})
    if any(row!=science[0] for row in science):raise ValueError("no-choice sample science differs")
    return science


def inventory(take,names,binding):
    row=take("objects");schema(row,OBJECT_FIELDS);private=len(names)-int("source" in names)
    for key,n in dict(graphs=len(names),has_run=0,main_reserved_bytes=512*MIB,private_reserved_bytes=private*128*MIB,
            run_owned_bytes=0,run_reserved_bytes=0,reserved_bytes=(512+128*private)*MIB,aggregate_limit_bytes=2048*MIB,loads=1,inspections=0).items():required(row,key,n)
    main,current=required(row,"main_owned_bytes"),required(row,"private_owned_bytes");required(row,"owned_bytes",main+current)
    if not 0<main<=512*MIB or current>private*128*MIB:raise ValueError("inventory actual main/private charge invalid")
    graphs=[]
    for name in names:
        graph=take("object",name);is_private=name!="source";slot=int(name[-1])+1 if is_private else 0
        fields=("handle","kind","nodes","edges","mutations","load","budget")+(("private_owned_bytes","private_reserved_bytes") if is_private else ())
        schema(graph,fields,("handle","kind","budget"))
        if handle(graph["handle"])!=(slot,1) or graph["kind"]!=("sampled_tree" if is_private else "loaded_dag") or graph["budget"]!=("private" if is_private else "main"):
            raise ValueError("copied object identity/kind/owner differs")
        for key,n in dict(nodes=binding["nodes"],edges=binding["edges"],mutations=binding["mutations"],load=int(not is_private)).items():required(graph,key,n)
        if is_private and not 0<required(graph,"private_owned_bytes")<=required(graph,"private_reserved_bytes",128*MIB):raise ValueError("private object charge invalid")
        graphs.append(graph)
    if sum(int(g["private_owned_bytes"]) for g in graphs if g["budget"]=="private")!=current:raise ValueError("inventory private owners do not sum once")
    return row,graphs


def parse_response(line):
    # The new observation has no destination/name. Keep C50's parser unchanged.
    if line.split(maxsplit=1)[:1]==["validated"]:
        kind,name,fields=response("objects"+line[len("validated"):])
        return "validated",name,fields
    return response(line)


def audit_validation(take,names,config,binding,snapshot):
    summary=take("validated");schema(summary,VALIDATION_SUMMARY_FIELDS);count=len(names)
    expected=dict(count=count,workers_requested=config["workers"],workers_used=min(config["workers"],count),submitted=count,succeeded=count,failed=0,cancelled=0,
        reserved_bytes=(1024+32+32*count)*MIB,controller_limit_bytes=32*MIB,controller_current_bytes=0)
    for key,n in expected.items():required(summary,key,n)
    if not 1<=required(summary,"peak_active_job_lifetimes")<=expected["workers_used"]:
        raise ValueError("observed validation job-body lifetimes exceed effective pool capacity")
    if not 0<required(summary,"control_bytes")<=required(summary,"controller_peak_bytes")<=32*MIB or required(summary,"controller_scratch_peak_bytes")>required(summary,"controller_peak_bytes") or required(summary,"controller_allocations")==0:
        raise ValueError("validation controller roots/peak/scratch/allocation differ")
    if required(summary,"prepare_ns")+required(summary,"batch_ns")>required(summary,"total_ns"):
        raise ValueError("validation runtime/batch exceeds enclosing API interval")
    object_rows={g["handle"]:g for g in snapshot[1]};source_current=0;rows=[]
    for i,name in enumerate(names):
        row=take("validation_job",name);schema(row,VALIDATION_JOB_FIELDS);slot=0 if name=="source" else int(name[-1])+1
        for key,n in dict(input=i,source_slot=slot,source_generation=1,status=2,problem=0,problem_offset=0,scratch_limit_bytes=32*MIB,
                scratch_current_bytes=0,tree_fast_path=1,nodes_checked=binding["nodes"],edges_checked=binding["edges"]).items():required(row,key,n)
        for key in VALIDATION_FIELDS[3:11]:required(row,key,0)
        if not 0<required(row,"scratch_peak_bytes")<=32*MIB or not 0<required(row,"scratch_tagged_peak_bytes")<=required(row,"scratch_peak_bytes") or required(row,"scratch_allocations")==0:
            raise ValueError("validation private total/scratch peak or allocation differs")
        if required(row,"validation_ns")>required(summary,"batch_ns"):
            raise ValueError("one serial validator exceeds its joined batch")
        graph=object_rows[f"{slot}:1"]
        source_current+=int(snapshot[0]["main_owned_bytes"]) if graph["budget"]=="main" else int(graph["private_owned_bytes"])
        rows.append(row)
    required(summary,"native_aggregate_reserved_bytes",source_current+count*32*MIB+required(summary,"control_bytes"))
    if required(summary,"native_aggregate_reserved_bytes")>required(summary,"reserved_bytes"):
        raise ValueError("native current-based admission exceeds full workspace LIMIT admission")
    return summary,rows


def measurement_row(config,packet,proof):
    summaries=[v[0] for v in proof["validations"]];jobs=[j for v in proof["validations"] for j in v[1]]
    return config|packet["native_measurements"]|dict(sample_batch_ns=proof["sample"]["batch_ns"],
        validation_four_ns=summaries[0]["batch_ns"],validation_single_ns=summaries[1]["batch_ns"],validation_survivor_ns=summaries[2]["batch_ns"],
        validation_entered=sum(int(j["succeeded"])+int(j["failed"]) for j in summaries),validation_nodes_checked=sum(int(j["nodes_checked"]) for j in jobs),
        validation_edges_checked=sum(int(j["edges_checked"]) for j in jobs),validation_peak_active_four=summaries[0]["peak_active_job_lifetimes"],
        validation_native_reserved_max_bytes=max(int(s["native_aggregate_reserved_bytes"]) for s in summaries),
        validation_workspace_reserved_max_bytes=max(int(s["reserved_bytes"]) for s in summaries),validation_scratch_peak_max_bytes=max(int(j["scratch_peak_bytes"]) for j in jobs),
        validation_controller_peak_max_bytes=max(int(s["controller_peak_bytes"]) for s in summaries),
        retained_output_bytes=proof["inventories"][2]["private_owned_bytes"],final_main_bytes=proof["inventories"][-1]["main_owned_bytes"])


def audit_stdout(packet,config,binding):
    if packet["returncode"] or packet["timed_out"]:raise RuntimeError("original validation CLI child failed: "+packet["stderr"])
    if packet["stderr"]:raise ValueError("successful CLI emitted diagnostics")
    for key in ("process_wall_seconds","peak_rss_kib","user_seconds","system_seconds"):
        n=float(packet["native_measurements"].get(key,"nan"))
        if not math.isfinite(n) or n<0:raise ValueError("missing/nonfinite wait4 observation")
    rows=[parse_response(line) for line in packet["stdout"].splitlines()];at=0
    def take(kind,name=None):
        nonlocal at
        if at==len(rows) or rows[at][:2]!=(kind,name):raise ValueError(f"unexpected/missing CLI response {kind} {name}")
        fields=rows[at][2];at+=1;return fields
    loaded=take("loaded","source");schema(loaded,("handle","loads"),("handle",));required(loaded,"loads",1)
    if handle(loaded["handle"])!=(0,1):raise ValueError("loaded owner handle differs")
    batch=take("sample_batch","out");jobs=[take("sample_job",f"out_{i}") for i in range(4)]
    science=audit_sampling(batch,jobs,config,binding)
    first=inventory(take,["source"]+[f"out_{i}" for i in range(4)],binding)
    for job,graph in zip(jobs,first[1][1:]):required(job,"output_current_bytes",int(graph["private_owned_bytes"]))
    validations=[audit_validation(take,["source","out_0","out_1","out_2"],config,binding,first),audit_validation(take,["out_3"],config,binding,first)]
    second=inventory(take,["source"]+[f"out_{i}" for i in range(4)],binding)
    if first!=second:raise ValueError("read-only validation changed actual object inventory/ownership")
    dropped=take("dropped","source");schema(dropped,("handle","retained_graphs","loads","workspace_owned_bytes","reserved_bytes"),("handle",))
    if dropped["handle"]!=loaded["handle"]:raise ValueError("different loaded source dropped")
    for key,n in dict(retained_graphs=4,loads=1,reserved_bytes=1024*MIB).items():required(dropped,key,n)
    validations.append(audit_validation(take,["out_3"],config,binding,second))
    third=inventory(take,[f"out_{i}" for i in range(4)],binding)
    required(dropped,"workspace_owned_bytes",int(third[0]["owned_bytes"]))
    if third[1]!=first[1][1:] or third[0]["private_owned_bytes"]!=first[0]["private_owned_bytes"] or not int(third[0]["main_owned_bytes"])<int(first[0]["main_owned_bytes"]):
        raise ValueError("source drop did not preserve independently owned samples")
    for i in range(4):
        row=take("dropped",f"out_{i}");schema(row,("handle","retained_graphs","loads","workspace_owned_bytes","reserved_bytes"),("handle",))
        if row["handle"]!=jobs[i]["handle"]:raise ValueError("different sampled owner dropped")
        for key,n in dict(retained_graphs=3-i,loads=1,reserved_bytes=(512+128*(3-i))*MIB).items():required(row,key,n)
        if required(row,"workspace_owned_bytes")>required(row,"reserved_bytes"):raise ValueError("drop charge exceeds reservation")
    final=inventory(take,[],binding);required(row,"workspace_owned_bytes",int(final[0]["owned_bytes"]))
    if at!=len(rows):raise ValueError("extra CLI operation/output/prompt")
    work=[[{k:j[k] for k in VALIDATION_FIELDS} for j in v[1]] for v in validations]
    sample_work=work[0][1:]+work[1]+work[2]
    if any(j!=sample_work[0] for j in sample_work):raise ValueError("no-choice sampled validation work changed before/after source drop")
    if (required(batch,"total_ns")+sum(int(v[0]["total_ns"]) for v in validations))/1e9>float(packet["native_measurements"]["process_wall_seconds"])+1e-6:
        raise ValueError("disjoint sampling/validation API attempts exceed whole CLI wall")
    return dict(science=science,sample=batch,validations=validations,validation_work=work,inventories=[v[0] for v in (first,second,third,final)],graphs=[v[1] for v in (first,second,third,final)])


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    for key in ("workload","runner","output"):parser.add_argument("--"+key,type=Path,required=True)
    parser.add_argument("--input",type=Path,default=INPUT)
    for key,default in (("source",Path(__file__).resolve().parents[1]),("libogi-source",Path("/home/ogi-agent/github/libogi")),("ckit-source",Path("/home/ogi-agent/github/ckit"))):parser.add_argument("--"+key,type=Path,default=default)
    args=parser.parse_args();manifest=raw=None;owned=False
    try:
        output=archived(args.output);manifest_path,raw_path,failure_path=(Path(str(output)+suffix) for suffix in (".manifest.json",".runs.jsonl.gz",".failure.json"))
        if any(p.exists() for p in (output,manifest_path,raw_path,failure_path)):raise ValueError("epoch exists; preserve originals and choose fresh paths")
        programs={"workload":args.workload.resolve(),"runner":args.runner.resolve()};executables={k:identity(p)|{"build":build_identity(p)} for k,p in programs.items()}
        repositories={"ogi_phylo":args.source.resolve(),"libogi":args.libogi_source.resolve(),"ckit":args.ckit_source.resolve()}
        sources={k:source_identity(p) for k,p in repositories.items()};binding=input_binding(args.input);recipe=fixed_recipe();source=stdin_source(binding["source"]["path"])
        output.parent.mkdir(parents=True,exist_ok=True)
        manifest=dict(schema=SCHEMA,status="prepared",started_utc=datetime.now(timezone.utc).isoformat(),recipe=recipe,configurations=CONFIGURATIONS,
            executables=executables,sources=sources,input_binding=binding,observations=[],raw_records=0,platform=platform.platform(),cpu_affinity=sorted(os.sched_getaffinity(0)),
            proof_policy="actual copied native15 validation metrics and object identity/current/quota inventories; source vs sample work separate; zero exports means NOT full-byte/genome immutability or independent biology. Tiny native serial-report/dense-oracle controls own those proofs",
            measurement_policy="one whole CLI observation/config; native joined batch and total API intervals are nested, not additive. Pool capacity and observed job-body overlap are not CPU/within-validator parallelism; owner envelopes, transient reservations, CDRA VA and maxRSS differ. Final main descriptors may persist until reviewed CLI destructor zero-charge guard",
            failure_policy="original argv/stdin/stdout/stderr/wait4 flushed before checks; preserve first failures without retry/redraw/overwrite; no PB/state/script artifacts, old manifest traversal or native control children")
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
            audit_invocation(packet,command,source);proof=audit_stdout(packet,config,binding)
            comparable={key:proof[key] for key in ("science","validation_work")}
            if reference is not None and comparable!=reference:raise ValueError("actual scientific/validation work differs across configurations")
            if reference is None:reference=comparable
            manifest["observations"].append(dict(configuration=config,raw_sequence=manifest["raw_records"],**proof));measurements.append(measurement_row(config,packet,proof))
            save();recheck();print(f"verified {config['storage']}-P{config['workers']}",flush=True)
        raw.close();raw=None
        with output.open("x",newline="") as stream:
            writer=csv.DictWriter(stream,fieldnames=MEASUREMENT_FIELDS,delimiter="\t");writer.writeheader();writer.writerows({k:r[k] for k in MEASUREMENT_FIELDS} for r in measurements)
        manifest.update(status="complete",completed_utc=datetime.now(timezone.utc).isoformat(),raw_identity=identity(raw_path),output_identity=identity(output));save()
        print(f"complete: {output}");return 0
    except Exception as failure:
        if raw is not None:raw.close()
        if owned:
            manifest.update(status="failed",failure=str(failure));manifest_path.write_text(json.dumps(manifest,indent=2,sort_keys=True)+"\n")
            failure_path.write_text(json.dumps(dict(error=str(failure),traceback=traceback.format_exc()),indent=2)+"\n")
        print(f"Campaign51 failed: {failure}",file=sys.stderr);return 1


if __name__=="__main__":raise SystemExit(main())
