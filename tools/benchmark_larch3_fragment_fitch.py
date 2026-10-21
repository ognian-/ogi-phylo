#!/usr/bin/env python3
"""Four actual CLI fragment-Fitch workflows; no exports or native controls.

Large evidence is copied work/kind/ownership and survivor consistency. Tiny
independent native tests own full topology/payload/UA/genome/optimum proofs.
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
import benchmark_larch3_extract as extraction
from benchmark_larch3_extract import MIB, CONFIGURATIONS, INPUT, CLADES, SUMMARY_FIELDS, JOB_FIELDS, OBJECT_FIELDS, VALIDATION_FIELDS, VALIDATION_SUMMARY_FIELDS, VALIDATION_JOB_FIELDS
from benchmark_larch3_extract import archived, required, quoted, run_with_input, parse_response, schema, handle, audit_invocation, identity, build_identity, source_identity
from benchmark_larch3_extract import input_binding as canonical_input_binding
from benchmark_larch3_fitch_batch import SUMMARY_FIELDS as FITCH_SUMMARY_FIELDS, JOB_FIELDS as FITCH_JOB_FIELDS, SCIENCE_FIELDS as FITCH_SCIENCE_FIELDS

SCHEMA="ogi-phylo-larch3-fragment-fitch-measurement-v1"
INPUT_NAMES=("source","parent_0","frag0","frag1","frag2")
OUTPUT_NAMES=("assigned_0","assigned_1","assigned_2")
MEASUREMENT_FIELDS=("storage","workers","process_wall_seconds","peak_rss_kib","user_seconds","system_seconds","sample_batch_ns","atlas_prepare_total_ns",
    "workspace_extract_total_ns","fitch_initialization_ns","fitch_batch_ns","validation_before_ns","validation_survivor_ns","fitch_peak_active",
    "validation_peak_active","fitch_controller_peak_bytes","assigned_output_peak_sum_bytes","assigned_current_bytes","owned_after_input_drops_bytes","final_main_bytes")


def input_binding(path):
    base=canonical_input_binding(path)
    return {k:base[k] for k in ("source","nodes","edges","mutations","source_alleles","leaves","reference_bytes","source_is_tree")}|dict(
        parent_sample_seed=1979,parent_sample_id=12,parent_sample_count=1,extract_runtime_nodes=[12,13,15])


def fixed_recipe():
    return dict(children=4,resident_loads=1,parent_seed=1979,parent_id=12,parent_count=1,clades=list(CLADES),boundary_entries=31,workspace_effects=21,stdout_lines=49,
        extraction_calls=3,fresh_source_atlases=3,fitch_calls=1,fitch_jobs=3,validation_counts=[3,3],validation_jobs=6,inventory_graph_counts=[8,8,3,0],loads=1,inspections=0,
        pb_exports=0,state_exports=0,script_exports=0,warmups=0,retries=0,preparation_children=0,history_walks=0,runs_20B=0,
        main_bytes=512*MIB,parser_bytes=16*MIB,controller_bytes=32*MIB,score_bytes=32*MIB,output_bytes=128*MIB,aggregate_bytes=2048*MIB,
        max_search_nodes=4096,max_search_leaves=2048,genome_access="stream-bulk",emission="journal",tile_sites=16,max_active_sites=1000000,max_node_site_work=1000000000,max_journal_entries=1000000,
        fitch_admission_bytes=1440*MIB,retained_reservation_bytes=1408*MIB,validation_before_admission_bytes=1536*MIB,survivor_reservation_bytes=896*MIB,validation_survivor_admission_bytes=1024*MIB,
        timeout_seconds=300,address_space_bytes=256<<30)


def stdin_source(path):
    lines=["load(source,"+quoted(path)+");","sample_batch(parent,source,1979,12,1);"]
    lines += [f"extract(frag{i},parent_0,{c['node']});" for i,c in enumerate(CLADES)]
    lines += ["fitch(assigned,frag0,frag1,frag2);","objects;","validate(assigned_0,assigned_1,assigned_2);","objects;"]
    lines += [f"drop({name});" for name in INPUT_NAMES]
    lines += ["validate(assigned_0,assigned_1,assigned_2);","objects;"]
    return "\n".join(lines+[f"drop({name});" for name in OUTPUT_NAMES]+["objects;","quit;"])+"\n"


def cli_command(workload,config):
    return extraction.cli_command(workload,config)+["--fitch-genome-access","stream-bulk","--fitch-emission","journal","--tile-sites","16",
        "--max-active-sites","1000000","--max-node-site-work","1000000000","--max-fitch-journal-entries","1000000"]


def slot(name):return 5+OUTPUT_NAMES.index(name) if name in OUTPUT_NAMES else extraction.slot(name)


def shape(name,binding,jobs):
    if name in OUTPUT_NAMES:
        i=OUTPUT_NAMES.index(name);return CLADES[i]|dict(mutations=int(jobs[i]["mutations"]),alleles=int(jobs[i]["alleles"]))
    return extraction.graph_shape(name,binding)


def inventory(take,names,binding,jobs):
    row=take("objects");schema(row,OBJECT_FIELDS);private=len(names)-int("source" in names)
    for k,n in dict(graphs=len(names),has_run=0,main_reserved_bytes=512*MIB,private_reserved_bytes=private*128*MIB,run_owned_bytes=0,run_reserved_bytes=0,
            reserved_bytes=(512+128*private)*MIB,aggregate_limit_bytes=2048*MIB,loads=1,inspections=0).items():required(row,k,n)
    main,current=required(row,"main_owned_bytes"),required(row,"private_owned_bytes");required(row,"owned_bytes",main+current)
    if not 0<main<=512*MIB or current>private*128*MIB:raise ValueError("inventory current exceeds main/private quotas")
    graphs=[]
    for name in names:
        g=take("object",name);private=name!="source";s=shape(name,binding,jobs)
        schema(g,("handle","kind","nodes","edges","mutations","load","budget")+(("private_owned_bytes","private_reserved_bytes") if private else ()),("handle","kind","budget"))
        kind="loaded_dag" if name=="source" else "sampled_tree" if name=="parent_0" else "anchored_fragment"
        if handle(g["handle"])!=(slot(name),1) or g["kind"]!=kind or g["budget"]!=("private" if private else "main"):raise ValueError("graph kind/handle/independent owner differs")
        for k,n in dict(nodes=s["nodes"],edges=s["edges"],mutations=s["mutations"],load=int(not private)).items():required(g,k,n)
        if private and not 0<required(g,"private_owned_bytes")<=required(g,"private_reserved_bytes",128*MIB):raise ValueError("private graph current/LIMIT differs")
        graphs.append(g)
    if sum(int(g["private_owned_bytes"]) for g in graphs if g["budget"]=="private")!=current:raise ValueError("unique private charges do not sum")
    return row,graphs


def audit_fitch(summary,jobs,config):
    schema(summary,FITCH_SUMMARY_FIELDS)
    for k,n in dict(count=3,initialized_sources=3,published=3,reserved_bytes=1440*MIB,submitted=3,succeeded=3,failed=0,cancelled=0,workers_requested=config["workers"],
            workers_used=config["workers"],controller_limit_bytes=32*MIB,controller_current_bytes=0).items():required(summary,k,n)
    extraction.budget(summary,"controller",32*MIB,True)
    if not 1<=required(summary,"peak_active_job_lifetimes")<=min(3,config["workers"]):raise ValueError("Fitch observed bodies exceed jobs/pool capacity")
    science=[]
    for i,j in enumerate(jobs):
        schema(j,("source","handle")+FITCH_JOB_FIELDS,("source","handle"));c=CLADES[i]
        if handle(j["source"])!=(2+i,1) or handle(j["handle"])!=(5+i,1):raise ValueError("Fitch source/output identity/role differs")
        for k,n in dict(status=2,nodes=c["nodes"],edges=c["edges"],leaves=c["leaves"],dp_passes=1,output_limit_bytes=128*MIB).items():required(j,k,n)
        sites=required(j,"active_sites");score=required(j,"score");source=required(j,"source_score")
        if sites>29903 or sites>1000000 or c["nodes"]*sites>1000000000 or score>source or required(j,"ua_score")>score or required(j,"source_ua_score")>source:
            raise ValueError("Fitch fixed-boundary score/domain/work cap differs")
        for k,n in dict(tiles=(sites+15)//16,node_site_cells=c["nodes"]*sites,edge_site_cells=c["edges"]*sites,leaf_lookups=c["leaves"]*sites,
                mutations=score,alleles=score,validation_score=score,validation_ua_score=int(j["ua_score"]),validation_node_site_cells=c["nodes"]*sites,validation_edge_site_cells=c["edges"]*sites).items():required(j,k,n)
        extraction.budget(j,"output",128*MIB,False)
        if not 0<required(j,"workspace_bytes")<=required(j,"output_peak_bytes") or not 0<required(j,"payload_copied_bytes")<=required(j,"output_tracked_copy_bytes"):
            raise ValueError("Fitch workspace/copied payload omitted from private history")
        if required(j,"reassignment_ns")+required(j,"validation_ns")>required(summary,"batch_ns"):raise ValueError("Fitch job phases exceed joined batch")
        science.append({k:j[k] for k in FITCH_SCIENCE_FIELDS})
    return science


def validation(take,config,binding,jobs,graphs,before):
    s=take("validated");schema(s,VALIDATION_SUMMARY_FIELDS)
    for k,n in dict(count=3,workers_requested=config["workers"],workers_used=min(3,config["workers"]),submitted=3,succeeded=3,failed=0,cancelled=0,
            reserved_bytes=(1536 if before else 1024)*MIB,controller_limit_bytes=32*MIB,controller_current_bytes=0).items():required(s,k,n)
    extraction.budget(s,"controller",32*MIB,True)
    if not 1<=required(s,"peak_active_job_lifetimes")<=min(3,config["workers"]):raise ValueError("validator observed bodies exceed effective workers")
    if not 0<required(s,"control_bytes")<=required(s,"controller_peak_bytes") or required(s,"prepare_ns")+required(s,"batch_ns")>required(s,"total_ns"):raise ValueError("validation controller/nested timers differ")
    rows=[];owners={g["handle"]:g for g in graphs}
    for i,name in enumerate(OUTPUT_NAMES):
        j=take("validation_job",name);schema(j,VALIDATION_JOB_FIELDS);c=CLADES[i]
        for k,n in dict(input=i,source_slot=5+i,source_generation=1,status=2,problem=0,problem_offset=0,scratch_limit_bytes=32*MIB,scratch_current_bytes=0,
                tree_fast_path=1,nodes_checked=c["nodes"],edges_checked=c["edges"]).items():required(j,k,n)
        for k in VALIDATION_FIELDS[3:11]:required(j,k,0)
        extraction.budget(j,"scratch",32*MIB,True,"tagged_peak_bytes")
        if required(j,"validation_ns")>required(s,"batch_ns"):raise ValueError("one validator exceeds its joined batch")
        rows.append(j)
    required(s,"native_aggregate_reserved_bytes",sum(int(owners[f"{5+i}:1"]["private_owned_bytes"]) for i in range(3))+96*MIB+required(s,"control_bytes"))
    if required(s,"native_aggregate_reserved_bytes")>required(s,"reserved_bytes"):raise ValueError("native CURRENT admission exceeds workspace LIMIT admission")
    return s,rows


def audit_stdout(packet,config,binding):
    if packet["returncode"] or packet["timed_out"]:raise RuntimeError("original fragment-Fitch CLI failed: "+packet["stderr"])
    if packet["stderr"]:raise ValueError("successful actual CLI emitted diagnostics")
    for k in ("process_wall_seconds","peak_rss_kib","user_seconds","system_seconds"):
        n=float(packet["native_measurements"].get(k,"nan"))
        if not math.isfinite(n) or n<0:raise ValueError("wait4 measurement absent/nonfinite")
    rows=[parse_response(l) for l in packet["stdout"].splitlines()];at=0
    def take(kind,name=None):
        nonlocal at
        if at==len(rows) or rows[at][:2]!=(kind,name):raise ValueError(f"unexpected/missing actual response {kind} {name}")
        r=rows[at][2];at+=1;return r
    loaded=take("loaded","source");schema(loaded,("handle","loads"),("handle",));required(loaded,"loads",1)
    if handle(loaded["handle"])!=(0,1):raise ValueError("loaded source identity differs")
    sample=take("sample_batch","parent");parent=take("sample_job","parent_0");science=extraction.audit_sample(sample,parent,config,binding)
    extracts=[extraction.audit_extract(take("extracted",f"frag{i}"),i,c,binding) for i,c in enumerate(CLADES)]
    fitch=take("fitch","assigned");jobs=[take("fitch_job",name) for name in OUTPUT_NAMES];fitch_science=audit_fitch(fitch,jobs,config)
    names=INPUT_NAMES+OUTPUT_NAMES;first=inventory(take,names,binding,jobs)
    required(parent,"output_current_bytes",int(first[1][1]["private_owned_bytes"]))
    for x,g in zip(extracts,first[1][2:5]):required(x,"output_current_bytes",int(g["private_owned_bytes"]))
    for j,g in zip(jobs,first[1][5:]):required(j,"output_current_bytes",int(g["private_owned_bytes"]))
    validations=[validation(take,config,binding,jobs,first[1],True)];second=inventory(take,names,binding,jobs)
    if first!=second:raise ValueError("read-only validation changed complete inventory/owner rows")
    def dropped(name,remaining,private_count,previous):
        r=take("dropped",name);schema(r,("handle","retained_graphs","loads","workspace_owned_bytes","reserved_bytes"),("handle",))
        if handle(r["handle"])!=(slot(name),1):raise ValueError("different retained owner dropped")
        for k,n in dict(retained_graphs=remaining,loads=1,reserved_bytes=(512+128*private_count)*MIB).items():required(r,k,n)
        actual=required(r,"workspace_owned_bytes");minimum=0 if name=="source" else int(first[1][slot(name)]["private_owned_bytes"])
        if actual>=previous or previous-actual<minimum or actual>required(r,"reserved_bytes"):raise ValueError("drop did not release actual input/output charge")
        return r
    previous=int(first[0]["owned_bytes"])
    for i,name in enumerate(INPUT_NAMES):
        r=dropped(name,7-i,7-i,previous);previous=int(r["workspace_owned_bytes"])
    validations.append(validation(take,config,binding,jobs,first[1],False));third=inventory(take,OUTPUT_NAMES,binding,jobs)
    required(r,"workspace_owned_bytes",int(third[0]["owned_bytes"]))
    if third[1]!=first[1][5:]:raise ValueError("assigned fragments changed after ALL input owners dropped")
    for i,name in enumerate(OUTPUT_NAMES):r=dropped(name,2-i,2-i,previous);previous=int(r["workspace_owned_bytes"])
    final=inventory(take,(),binding,jobs);required(r,"workspace_owned_bytes",int(final[0]["owned_bytes"]))
    if at!=len(rows) or len(rows)!=49:raise ValueError("extra/missing effect/response/prompt")
    work=[[{k:j[k] for k in VALIDATION_FIELDS} for j in v[1]] for v in validations]
    if work[0]!=work[1]:raise ValueError("assigned fragment role work changed after source destruction")
    sequential=required(sample,"total_ns")+sum(int(x["total_ns"]) for x in extracts)+required(fitch,"initialization_ns")+required(fitch,"batch_ns")+sum(int(v[0]["total_ns"]) for v in validations)
    if sequential/1e9>float(packet["native_measurements"]["process_wall_seconds"])+1e-6:raise ValueError("disjoint native phases exceed whole CLI wall")
    return dict(science=science,extracts=extracts,sample=sample,fitch=fitch,fitch_jobs=jobs,fitch_science=fitch_science,validations=validations,validation_work=work,
        inventories=[p[0] for p in (first,second,third,final)],graphs=[p[1] for p in (first,second,third,final)])


def measurement_row(config,packet,proof):
    return config|packet["native_measurements"]|dict(sample_batch_ns=proof["sample"]["batch_ns"],atlas_prepare_total_ns=sum(int(x["atlas_prepare_ns"]) for x in proof["extracts"]),
        workspace_extract_total_ns=sum(int(x["total_ns"]) for x in proof["extracts"]),fitch_initialization_ns=proof["fitch"]["initialization_ns"],fitch_batch_ns=proof["fitch"]["batch_ns"],
        validation_before_ns=proof["validations"][0][0]["batch_ns"],validation_survivor_ns=proof["validations"][1][0]["batch_ns"],fitch_peak_active=proof["fitch"]["peak_active_job_lifetimes"],
        validation_peak_active=proof["validations"][1][0]["peak_active_job_lifetimes"],fitch_controller_peak_bytes=proof["fitch"]["controller_peak_bytes"],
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
        if any(p.exists() for p in (output,manifest_path,raw_path,failure_path)):raise ValueError("epoch exists; retain originals and choose fresh paths")
        programs={"workload":args.workload.resolve(),"runner":args.runner.resolve()};executables={k:identity(p)|{"build":build_identity(p)} for k,p in programs.items()}
        repositories={"ogi_phylo":args.source.resolve(),"libogi":args.libogi_source.resolve(),"ckit":args.ckit_source.resolve()};sources={k:source_identity(p) for k,p in repositories.items()}
        binding=input_binding(args.input);recipe=fixed_recipe();source=stdin_source(binding["source"]["path"]);output.parent.mkdir(parents=True,exist_ok=True)
        manifest=dict(schema=SCHEMA,status="prepared",started_utc=datetime.now(timezone.utc).isoformat(),recipe=recipe,configurations=CONFIGURATIONS,executables=executables,sources=sources,input_binding=binding,
            observations=[],raw_records=0,platform=platform.platform(),cpu_affinity=sorted(os.sched_getaffinity(0)),
            proof_policy="actual three fixed-boundary fragment-Fitch outputs keep anchored_fragment kind, source/final score/UA/logical work and private owners; explicit validation roles unchanged after loaded DAG,parent,ALLfragment inputs drop. Zero exports: fullbyte/genome/optimum/direct science belongs tiny native controls, not this CLI packet",
            measurement_policy="one whole CLI observation/config; serial fresh WHOLEsource atlas/extract/verify and Fitch initialization/joined batch intervals distinct. Native projection/emission counters not printed remain native-test/report scope. Prepared Fitch workers may be4 for3jobs; observed job-body lifetime is notCPU/within-tree parallelism. Owner envelopes/current/LIMIT/VA/maxRSS distinct; no timing/biology gate",
            failure_policy="original argv/stdin/stdout/stderr/wait4 retained BEFORE validation; stop first failure with no retry/redraw/overwrite/extra children/history/PB/state/script exports")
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
            if reference is not None and comparable!=reference:raise ValueError("actual role-specific scientific work differs across configurations")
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
        print(f"Campaign53 failed: {failure}",file=sys.stderr);return 1


if __name__=="__main__":raise SystemExit(main())
