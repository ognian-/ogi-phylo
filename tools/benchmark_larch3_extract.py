#!/usr/bin/env python3
"""Four actual CLI fixed-boundary clade workflows, without graph exports.

The frozen clades come from the current canonical PB and singleton BFS order.
Tiny native controls, not this report-only packet, own full payload/science proof.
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
from benchmark_larch3_validate import MIB, CONFIGURATIONS, INPUT, SUMMARY_FIELDS, JOB_FIELDS, OBJECT_FIELDS, SCIENCE_FIELDS, VALIDATION_FIELDS, VALIDATION_SUMMARY_FIELDS, VALIDATION_JOB_FIELDS
from benchmark_larch3_validate import archived, input_binding, required, quoted, run_with_input, parse_response, schema, handle, audit_invocation, identity, build_identity, source_identity

SCHEMA="ogi-phylo-larch3-extract-measurement-v1"
CLADES=(dict(node=12,parent=5,edge=11,begin=73,end=769,nodes=697,edges=696,leaves=516,mutations=1057,alleles=1057),
    dict(node=13,parent=5,edge=12,begin=769,end=1762,nodes=994,edges=993,leaves=756,mutations=1259,alleles=1259),
    dict(node=15,parent=5,edge=14,begin=1763,end=1880,nodes=118,edges=117,leaves=86,mutations=136,alleles=136))
EXTRACT_FIELDS=("handle_slot","handle_generation","source_slot","source_generation","source_node","source_parent","source_edge","preorder_begin","preorder_end",
    "subtree_nodes","subtree_leaves","boundary_entries","reserved_bytes",
    "atlas_prepared","anchor_prepared","extracted","verified","published","cancelled","atlas_nodes","atlas_edges","atlas_leaves","atlas_index_bytes",
    "atlas_validation_ns","atlas_plan_ns","atlas_total_ns","atlas_prepare_ns","anchor_prepare_ns","extract_ns","verification_ns","total_ns",
    "extraction_nodes","extraction_edges","extraction_leaves","output_mutations","output_alleles","extraction_workspace_bytes","extraction_payload_copied_bytes",
    "extraction_plan_ns","extraction_emit_ns","extraction_finalize_ns","extraction_total_ns")+tuple(p+"_"+k for p in ("controller","output") for k in
        ("limit_bytes","current_bytes","peak_bytes","scratch_peak_bytes","allocations","tracked_copy_bytes"))
MEASUREMENT_FIELDS=("storage","workers","process_wall_seconds","peak_rss_kib","user_seconds","system_seconds","sample_batch_ns",
    "atlas_prepare_total_ns","extract_total_ns","verify_total_ns","workspace_extract_total_ns","validation_four_ns","validation_survivors_ns",
    "validation_peak_active_four","validation_peak_active_three","extract_controller_peak_max_bytes","fragment_output_peak_max_bytes",
    "validation_scratch_peak_max_bytes","retained_fragment_bytes","final_main_bytes")


def fixed_recipe():
    return dict(children=4,resident_loads=1,seed=1979,start=12,count=1,clades=list(CLADES),boundary_entries=31,workspace_effects=17,
        extraction_calls=3,source_atlas_preparations=3,validation_counts=[4,3],validation_jobs=7,inventory_graph_counts=[5,5,3,0],loads=1,inspections=0,
        pb_exports=0,state_exports=0,script_exports=0,warmups=0,retries=0,preparation_children=0,history_walks=0,runs_20B=0,
        main_bytes=512*MIB,parser_bytes=16*MIB,controller_bytes=32*MIB,score_bytes=32*MIB,output_bytes=128*MIB,aggregate_bytes=2048*MIB,
        max_search_nodes=4096,max_search_leaves=2048,retained_reservation_bytes=1024*MIB,third_extract_admission_bytes=1056*MIB,
        validation_four_admission_bytes=1184*MIB,survivor_reservation_bytes=896*MIB,validation_three_admission_bytes=1024*MIB,
        timeout_seconds=300,address_space_bytes=256<<30)


def stdin_source(path):
    lines=["load(source,"+quoted(path)+");","sample_batch(parent,source,1979,12,1);"]
    lines += [f"extract(frag{i},parent_0,{clade['node']});" for i,clade in enumerate(CLADES)]
    lines += ["objects;","validate(parent_0,frag0,frag1,frag2);","objects;","drop(source);","drop(parent_0);",
        "validate(frag0,frag1,frag2);","objects;"]
    return "\n".join(lines+[f"drop(frag{i});" for i in range(3)]+["objects;","quit;"])+"\n"


def cli_command(workload,config):
    r=fixed_recipe();command=[str(workload),"--storage",config["storage"],"--workers",str(config["workers"])]
    for flag in ("memory","parser","controller","score","output","aggregate"):
        command += ["--"+flag+"-bytes",str(r["main_bytes" if flag=="memory" else flag+"_bytes"])]
    return command+["--max-search-nodes","4096","--max-search-leaves","2048"]


def graph_shape(name,binding):
    if name in ("source","parent_0"):return dict(nodes=binding["nodes"],edges=binding["edges"],mutations=binding["mutations"],alleles=binding["source_alleles"])
    return CLADES[int(name[-1])]


def slot(name):return 0 if name=="source" else 1 if name=="parent_0" else 2+int(name[-1])


def inventory(take,names,binding):
    row=take("objects");schema(row,OBJECT_FIELDS);private=len(names)-int("source" in names)
    for key,n in dict(graphs=len(names),has_run=0,main_reserved_bytes=512*MIB,private_reserved_bytes=private*128*MIB,
            run_owned_bytes=0,run_reserved_bytes=0,reserved_bytes=(512+128*private)*MIB,aggregate_limit_bytes=2048*MIB,loads=1,inspections=0).items():required(row,key,n)
    main,current=required(row,"main_owned_bytes"),required(row,"private_owned_bytes");required(row,"owned_bytes",main+current)
    if not 0<main<=512*MIB or current>private*128*MIB:raise ValueError("inventory current exceeds actual main/private quotas")
    graphs=[]
    for name in names:
        g=take("object",name);private=name!="source";shape=graph_shape(name,binding)
        schema(g,("handle","kind","nodes","edges","mutations","load","budget")+(("private_owned_bytes","private_reserved_bytes") if private else ()),("handle","kind","budget"))
        kind="loaded_dag" if name=="source" else "sampled_tree" if name=="parent_0" else "anchored_fragment"
        if handle(g["handle"])!=(slot(name),1) or g["kind"]!=kind or g["budget"]!=("private" if private else "main"):raise ValueError("graph identity/kind/owner differs")
        for key,n in dict(nodes=shape["nodes"],edges=shape["edges"],mutations=shape["mutations"],load=int(not private)).items():required(g,key,n)
        if private and not 0<required(g,"private_owned_bytes")<=required(g,"private_reserved_bytes",128*MIB):raise ValueError("private graph quota differs")
        graphs.append(g)
    if sum(int(g["private_owned_bytes"]) for g in graphs if g["budget"]=="private")!=current:raise ValueError("unique private owner sum differs")
    return row,graphs


def audit_sample(summary,job,config,binding):
    schema(summary,("source",)+SUMMARY_FIELDS,("source",));schema(job,("id","handle")+JOB_FIELDS,("handle",))
    if handle(summary["source"])!=(0,1) or handle(job["handle"])!=(1,1):raise ValueError("parent sample source/owner identity differs")
    for key,n in dict(seed=1979,start=12,count=1,published=1,reserved_bytes=672*MIB,source_prepared=1,cancelled=0,workers_requested=config["workers"],workers_used=config["workers"],
            submitted=1,succeeded=1,failed=0,cancelled_jobs=0,controller_limit_bytes=32*MIB,controller_current_bytes=0).items():required(summary,key,n)
    if not 0<required(summary,"controller_peak_bytes")<=32*MIB or required(summary,"controller_scratch_peak_bytes")>required(summary,"controller_peak_bytes"):
        raise ValueError("sampling controller work exceeds quota")
    if sum(required(summary,k) for k in ("source_prepare_ns","batch_prepare_ns","batch_ns"))>required(summary,"total_ns"):raise ValueError("sampling phases exceed attempt")
    if not 128*MIB<required(summary,"native_aggregate_reserved_bytes")<=672*MIB or not 0<required(summary,"native_owned_live_bytes")<=required(summary,"native_owned_peak_upper_bound_bytes")<=672*MIB:
        raise ValueError("native sampling scope exceeds current/LIMIT")
    for key,n in dict(id=12,status=2,problem=0,problem_offset=0,selected_nodes=binding["nodes"],selected_edges=binding["edges"],selected_mutations=binding["mutations"],
            selected_alleles=binding["source_alleles"],clades=binding["edges"],choice_groups=0,rng_draws=0,source_edges_examined=binding["edges"],validation_nodes=binding["nodes"],
            validation_edges=binding["edges"],validation_clades=binding["edges"],validation_leaves=binding["leaves"],output_limit_bytes=128*MIB).items():required(job,key,n)
    budget(job,"output",128*MIB,False)
    if not 0<required(job,"workspace_bytes")<=required(job,"output_peak_bytes") or not 0<required(job,"payload_copied_bytes")<=required(job,"output_tracked_copy_bytes"):
        raise ValueError("sampling charged workspace/copies absent")
    if sum(required(job,k) for k in ("plan_ns","emit_ns","genome_ns","finalize_ns"))>required(job,"sampling_ns") or required(job,"semantics_ns")+required(job,"embedding_ns")>required(job,"validation_ns") or required(job,"sampling_ns")+required(job,"validation_ns")>required(summary,"batch_ns"):
        raise ValueError("sampling query phases exceed batch")
    return {k:job[k] for k in SCIENCE_FIELDS}


def budget(row,prefix,limit,empty,tagged="scratch_peak_bytes"):
    required(row,prefix+"_limit_bytes",limit);current=required(row,prefix+"_current_bytes");peak=required(row,prefix+"_peak_bytes")
    if not 0<=current<=peak<=limit or not 0<peak or required(row,prefix+"_"+tagged)>peak or not required(row,prefix+"_allocations") or (empty and current) or (not empty and not current):
        raise ValueError("actual private/controller current/peak/history differs")


def audit_extract(row,index,c,binding):
    schema(row,EXTRACT_FIELDS)
    expected=dict(handle_slot=2+index,handle_generation=1,source_slot=1,source_generation=1,source_node=c["node"],source_parent=c["parent"],source_edge=c["edge"],
        preorder_begin=c["begin"],preorder_end=c["end"],subtree_nodes=c["nodes"]-1,subtree_leaves=c["leaves"],boundary_entries=31,reserved_bytes=(800+128*index)*MIB,
        output_mutations=c["mutations"],output_alleles=c["alleles"],atlas_prepared=1,anchor_prepared=1,extracted=1,verified=1,published=1,cancelled=0,
        atlas_nodes=binding["nodes"],atlas_edges=binding["edges"],atlas_leaves=binding["leaves"],atlas_index_bytes=32*binding["nodes"],
        extraction_nodes=c["nodes"],extraction_edges=c["edges"],extraction_leaves=c["leaves"])
    for k,n in expected.items():required(row,k,n)
    budget(row,"controller",32*MIB,True);budget(row,"output",128*MIB,False)
    if required(row,"atlas_index_bytes")>required(row,"controller_peak_bytes") or required(row,"extraction_workspace_bytes")>required(row,"output_peak_bytes") or not 0<required(row,"extraction_payload_copied_bytes")<=required(row,"output_tracked_copy_bytes"):
        raise ValueError("atlas/private extraction workspace/payload charges differ")
    for fields,enclosing in ((("atlas_validation_ns","atlas_plan_ns"),"atlas_total_ns"),(("atlas_total_ns",),"atlas_prepare_ns"),
            (("extraction_plan_ns","extraction_emit_ns","extraction_finalize_ns"),"extraction_total_ns"),(("extraction_total_ns",),"extract_ns"),
            (("atlas_prepare_ns","anchor_prepare_ns","extract_ns","verification_ns"),"total_ns")):
        if sum(required(row,k) for k in fields)>required(row,enclosing):raise ValueError("nested extraction/atlas/verification timers exceed enclosing phase")
    return row


def measurement_row(config,packet,proof):
    xs=proof["extracts"];vs=proof["validations"]
    return config|packet["native_measurements"]|dict(sample_batch_ns=proof["sample"]["batch_ns"],atlas_prepare_total_ns=sum(int(x["atlas_prepare_ns"]) for x in xs),
        extract_total_ns=sum(int(x["extract_ns"]) for x in xs),verify_total_ns=sum(int(x["verification_ns"]) for x in xs),workspace_extract_total_ns=sum(int(x["total_ns"]) for x in xs),
        validation_four_ns=vs[0][0]["batch_ns"],validation_survivors_ns=vs[1][0]["batch_ns"],validation_peak_active_four=vs[0][0]["peak_active_job_lifetimes"],
        validation_peak_active_three=vs[1][0]["peak_active_job_lifetimes"],extract_controller_peak_max_bytes=max(int(x["controller_peak_bytes"]) for x in xs),
        fragment_output_peak_max_bytes=max(int(x["output_peak_bytes"]) for x in xs),validation_scratch_peak_max_bytes=max(int(j["scratch_peak_bytes"]) for v in vs for j in v[1]),
        retained_fragment_bytes=proof["inventories"][2]["private_owned_bytes"],final_main_bytes=proof["inventories"][-1]["main_owned_bytes"])


def validation(take,names,config,binding,graphs):
    s=take("validated");schema(s,VALIDATION_SUMMARY_FIELDS);count=len(names)
    for k,n in dict(count=count,workers_requested=config["workers"],workers_used=min(count,config["workers"]),submitted=count,succeeded=count,failed=0,cancelled=0,
            reserved_bytes=(1184 if count==4 else 1024)*MIB,controller_limit_bytes=32*MIB,controller_current_bytes=0).items():required(s,k,n)
    budget(s,"controller",32*MIB,True)
    if not 1<=required(s,"peak_active_job_lifetimes")<=min(count,config["workers"]):raise ValueError("observed overlap exceeds effective workers")
    if not 0<required(s,"control_bytes")<=required(s,"controller_peak_bytes") or required(s,"prepare_ns")+required(s,"batch_ns")>required(s,"total_ns"):raise ValueError("validator controller/timing scope differs")
    rows=[];by_handle={g["handle"]:g for g in graphs}
    for i,name in enumerate(names):
        j=take("validation_job",name);schema(j,VALIDATION_JOB_FIELDS);shape=graph_shape(name,binding)
        for k,n in dict(input=i,source_slot=slot(name),source_generation=1,status=2,problem=0,problem_offset=0,scratch_limit_bytes=32*MIB,scratch_current_bytes=0,
                tree_fast_path=1,nodes_checked=shape["nodes"],edges_checked=shape["edges"]).items():required(j,k,n)
        for k in VALIDATION_FIELDS[3:11]:required(j,k,0)
        budget(j,"scratch",32*MIB,True,"tagged_peak_bytes")
        if required(j,"validation_ns")>required(s,"batch_ns"):raise ValueError("validator job exceeds batch")
        rows.append(j)
    required(s,"native_aggregate_reserved_bytes",sum(int(by_handle[f"{slot(n)}:1"]["private_owned_bytes"]) for n in names)+count*32*MIB+required(s,"control_bytes"))
    if required(s,"native_aggregate_reserved_bytes")>required(s,"reserved_bytes"):raise ValueError("native CURRENT admission exceeds workspace LIMIT")
    return s,rows


def audit_stdout(packet,config,binding):
    if packet["returncode"] or packet["timed_out"]:raise RuntimeError("original extraction child failed: "+packet["stderr"])
    if packet["stderr"]:raise ValueError("successful actual CLI emitted diagnostics")
    for k in ("process_wall_seconds","peak_rss_kib","user_seconds","system_seconds"):
        n=float(packet["native_measurements"].get(k,"nan"))
        if not math.isfinite(n) or n<0:raise ValueError("actual wait4 measurement missing/nonfinite")
    rows=[parse_response(l) for l in packet["stdout"].splitlines()];at=0
    def take(kind,name=None):
        nonlocal at
        if at==len(rows) or rows[at][:2]!=(kind,name):raise ValueError(f"unexpected/missing response {kind} {name}")
        r=rows[at][2];at+=1;return r
    loaded=take("loaded","source");schema(loaded,("handle","loads"),("handle",));required(loaded,"loads",1)
    if handle(loaded["handle"])!=(0,1):raise ValueError("source handle differs")
    sample=take("sample_batch","parent");parent=take("sample_job","parent_0");science=audit_sample(sample,parent,config,binding)
    extracts=[audit_extract(take("extracted",f"frag{i}"),i,c,binding) for i,c in enumerate(CLADES)]
    names=["source","parent_0","frag0","frag1","frag2"];first=inventory(take,names,binding)
    required(parent,"output_current_bytes",int(first[1][1]["private_owned_bytes"]))
    for x,g in zip(extracts,first[1][2:]):required(x,"output_current_bytes",int(g["private_owned_bytes"]))
    validations=[validation(take,names[1:],config,binding,first[1])];second=inventory(take,names,binding)
    if first!=second:raise ValueError("read-only validation changed actual object rows/charges")
    def dropped(name,remaining,private_count):
        r=take("dropped",name);schema(r,("handle","retained_graphs","loads","workspace_owned_bytes","reserved_bytes"),("handle",))
        if handle(r["handle"])!=(slot(name),1):raise ValueError("dropped owner identity differs")
        for k,n in dict(retained_graphs=remaining,loads=1,reserved_bytes=(512+128*private_count)*MIB).items():required(r,k,n)
        if required(r,"workspace_owned_bytes")>required(r,"reserved_bytes"):raise ValueError("drop current exceeds full LIMIT")
        return r
    source_drop=dropped("source",4,4);last_drop=dropped("parent_0",3,3)
    if not int(first[0]["owned_bytes"])>int(source_drop["workspace_owned_bytes"])>int(last_drop["workspace_owned_bytes"]) or int(source_drop["workspace_owned_bytes"])-int(last_drop["workspace_owned_bytes"])<int(first[1][1]["private_owned_bytes"]):
        raise ValueError("both input drops did not release actual source/parent charges")
    validations.append(validation(take,names[2:],config,binding,first[1]));third=inventory(take,names[2:],binding)
    required(last_drop,"workspace_owned_bytes",int(third[0]["owned_bytes"]))
    if third[1]!=first[1][2:] or not int(third[0]["main_owned_bytes"])<int(first[0]["main_owned_bytes"]):raise ValueError("input retirement changed independently owned fragments")
    for i in range(3):
        old=last_drop;last_drop=dropped(f"frag{i}",2-i,2-i)
        if int(old["workspace_owned_bytes"])-int(last_drop["workspace_owned_bytes"])<int(third[1][i]["private_owned_bytes"]):raise ValueError("fragment drop did not release its private charge")
    final=inventory(take,[],binding);required(last_drop,"workspace_owned_bytes",int(final[0]["owned_bytes"]))
    if at!=len(rows):raise ValueError("extra actual CLI output/prompt/effect")
    work=[[{k:j[k] for k in VALIDATION_FIELDS} for j in v[1]] for v in validations]
    if work[0][1:]!=work[1]:raise ValueError("fragment-role native validation work changed after BOTH source drops")
    if (required(sample,"total_ns")+sum(int(x["total_ns"]) for x in extracts)+sum(int(v[0]["total_ns"]) for v in validations))/1e9>float(packet["native_measurements"]["process_wall_seconds"])+1e-6:
        raise ValueError("disjoint workspace attempts exceed whole actual CLI wall")
    return dict(science=science,sample=sample,extracts=extracts,validations=validations,validation_work=work,inventories=[p[0] for p in (first,second,third,final)],graphs=[p[1] for p in (first,second,third,final)])


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    for k in ("workload","runner","output"):parser.add_argument("--"+k,type=Path,required=True)
    parser.add_argument("--input",type=Path,default=INPUT)
    for k,d in (("source",Path(__file__).resolve().parents[1]),("libogi-source",Path("/home/ogi-agent/github/libogi")),("ckit-source",Path("/home/ogi-agent/github/ckit"))):parser.add_argument("--"+k,type=Path,default=d)
    args=parser.parse_args();manifest=raw=None;owned=False
    try:
        output=archived(args.output);manifest_path,raw_path,failure_path=(Path(str(output)+s) for s in (".manifest.json",".runs.jsonl.gz",".failure.json"))
        if any(p.exists() for p in (output,manifest_path,raw_path,failure_path)):raise ValueError("epoch exists; preserve originals and choose fresh paths")
        programs={"workload":args.workload.resolve(),"runner":args.runner.resolve()};executables={k:identity(p)|{"build":build_identity(p)} for k,p in programs.items()}
        repositories={"ogi_phylo":args.source.resolve(),"libogi":args.libogi_source.resolve(),"ckit":args.ckit_source.resolve()};sources={k:source_identity(p) for k,p in repositories.items()}
        binding=input_binding(args.input);recipe=fixed_recipe();source=stdin_source(binding["source"]["path"]);output.parent.mkdir(parents=True,exist_ok=True)
        manifest=dict(schema=SCHEMA,status="prepared",started_utc=datetime.now(timezone.utc).isoformat(),recipe=recipe,configurations=CONFIGURATIONS,executables=executables,sources=sources,
            input_binding=binding,observations=[],raw_records=0,platform=platform.platform(),cpu_affinity=sorted(os.sched_getaffinity(0)),
            proof_policy="frozen canonical PB/singleton BFS roots12/13/15; copied exact anchor/count/boundary/native extraction+verification reports and role-specific validator work, independent ownership after both input drops. NO exports/full-byte/genome immutability or independent biological oracle; tiny native direct/dense/literal controls own stronger proofs",
            measurement_policy="one whole actual CLI observation/config. Extraction SERIAL regardless workers; source-wide atlas initialization each time is included in workspace total, not fragment-only cost. Native extraction/verification/atlas phases nested; sampling/validation pool capacity and observed job-body lifetimes not CPU or within-query parallelism. Owner peaks/LIMIT/VA/maxRSS distinct; no timing/improvement gate",
            failure_policy="retain original argv/stdin/stdout/stderr/wait4 before validation; preserve first failure without retry/redraw/overwrite, no extra native children or PB/state/script artifacts/history")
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
            audit_invocation(packet,command,source);proof=audit_stdout(packet,config,binding);comparable={k:proof[k] for k in ("science","validation_work")}
            if reference is not None and comparable!=reference:raise ValueError("actual role-specific work differs across configurations")
            if reference is None:reference=comparable
            manifest["observations"].append(dict(configuration=config,raw_sequence=manifest["raw_records"],**proof));measurements.append(measurement_row(config,packet,proof));save();recheck()
            print(f"verified {config['storage']}-P{config['workers']}",flush=True)
        raw.close();raw=None
        with output.open("x",newline="") as stream:
            writer=csv.DictWriter(stream,fieldnames=MEASUREMENT_FIELDS,delimiter="\t");writer.writeheader();writer.writerows({k:r[k] for k in MEASUREMENT_FIELDS} for r in measurements)
        manifest.update(status="complete",completed_utc=datetime.now(timezone.utc).isoformat(),raw_identity=identity(raw_path),output_identity=identity(output));save();print(f"complete: {output}");return 0
    except Exception as failure:
        if raw is not None:raw.close()
        if owned:
            manifest.update(status="failed",failure=str(failure));manifest_path.write_text(json.dumps(manifest,indent=2,sort_keys=True)+"\n")
            failure_path.write_text(json.dumps(dict(error=str(failure),traceback=traceback.format_exc()),indent=2)+"\n")
        print(f"Campaign52 failed: {failure}",file=sys.stderr);return 1


if __name__=="__main__":raise SystemExit(main())
