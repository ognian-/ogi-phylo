#!/usr/bin/env python3
"""Three ordered original-parent variants in ONE checked merge transaction.

Copied work/kind/accounting and owner survival, not full scientific-byte or
independent biological proof. Historical C56 tools and evidence stay unchanged.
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
import benchmark_larch3_merge_clade as prior
from benchmark_larch3_merge_clade import MIB, CONFIGURATIONS, INPUT, CLADES, INPUT_NAMES, OUTPUT_NAMES, IMPROVED, SPR_SLOTS, previous, native
from benchmark_larch3_merge_clade import required, quoted, run_with_input, parse_response, schema, handle, audit_invocation, identity, build_identity, source_identity, archived
from benchmark_larch3_merge_clade import VALIDATION_FIELDS, audit_spr, inventory, validation

SCHEMA="ogi-phylo-larch3-merge-clades-measurement-v1"
MERGE_FIELDS=("handle_slot","handle_generation","parent_slot","parent_generation","count","added","reserved_bytes","output_nodes","output_edges","output_mutations","output_alleles",
    "workers_requested","workers_used","atlas_prepared","merger_initialized","source_bound","snapshot_attempted","snapshot_complete","validated","published","cancelled",
    "atlas_prepare_ns","initialize_ns","bind_ns","validation_ns","total_ns")+prior.MERGE_FIELDS[prior.MERGE_FIELDS.index("atlas_nodes"):]
REQUEST_FIELDS=("input","fragment_slot","fragment_generation","source_node","source_parent","source_edge","preorder_begin","preorder_end","subtree_nodes","subtree_leaves","boundary_entries",
    "anchor_prepared","attempted","added","problem","problem_offset","anchor_prepare_ns","add_ns")
MEASUREMENT_FIELDS=tuple("merge_add_total_ns" if key=="merge_add_ns" else key for key in prior.MEASUREMENT_FIELDS)


def fixed_recipe():
    # Clean actual C57 recipe: remove unused inherited C55 hypotheticals and
    # C56's single-pair labels rather than implying those phases were executed.
    removed=("merge_clade_calls","merge_node","merge_fragment","survivor_reservation_bytes","validation_survivor_admission_bytes","spr_before_input_drops_admission_bytes")
    return {key:value for key,value in prior.fixed_recipe().items() if key not in removed}|dict(stdout_lines=134,merge_clades_calls=1,merge_count=3,merge_nodes=[12,13,15],
        merge_fragments=list(IMPROVED),independent_original_parent_variants=3,full_parent_outside_scans=3,validation_admission_bytes=[n*MIB for n in (1536,1152,1536,1152,1216,704)])


def input_binding(path):
    return {key:value for key,value in prior.input_binding(path).items() if key not in ("merge_node","merge_fragment")}|dict(merge_nodes=[12,13,15],merge_fragments=list(IMPROVED))


def cli_command(workload,config):return prior.cli_command(workload,config)


def stdin_source(path):
    return prior.stdin_source(path).replace("merge_clade(joined,parent_0,12,improved_0);","merge_clades(joined,parent_0,12,improved_0,13,improved_1,15,improved_2);")


def audit_merge(row,requests,config,binding,fragments):
    if len(requests)!=3 or len(fragments)!=3:raise ValueError("fixed transaction omits/adds ordered requests")
    schema(row,MERGE_FIELDS);pn,pe=binding["nodes"],binding["edges"]
    expected=dict(handle_slot=4,handle_generation=2,parent_slot=1,parent_generation=1,count=3,added=3,reserved_bytes=1440*MIB,workers_requested=config["workers"],workers_used=1,
        cancelled=0,atlas_nodes=pn,atlas_edges=pe,atlas_leaves=binding["leaves"],atlas_index_bytes=32*pn,graphs_added=4,add_calls=1,add_successes=1,add_failures=0,
        anchored_calls=3,anchored_successes=3,anchored_failures=0,snapshot_calls=1,snapshot_failures=0,add_rank_sort_calls=1,anchored_outside_node_scans=3*pn,anchored_outside_edge_scans=3*pe)
    expected.update({key:1 for key in ("atlas_prepared","merger_initialized","source_bound","snapshot_attempted","snapshot_complete","validated","published")})
    local_n=local_e=clade_e=outside_n=outside_e=logical_n=logical_e=0;anchors=adds=0
    for i,(request,clade,fragment) in enumerate(zip(requests,CLADES,fragments)):
        schema(request,REQUEST_FIELDS);k=clade["end"]-clade["begin"];fn,fe=int(fragment["nodes"]),int(fragment["edges"])
        for key,value in dict(input=i,fragment_slot=SPR_SLOTS[i],fragment_generation=2,source_node=clade["node"],source_parent=clade["parent"],source_edge=clade["edge"],preorder_begin=clade["begin"],
                preorder_end=clade["end"],subtree_nodes=k,subtree_leaves=clade["leaves"],boundary_entries=31,anchor_prepared=1,attempted=1,added=1,problem=0,problem_offset=0).items():required(request,key,value)
        local_n+=fn-1;local_e+=fe;clade_e+=fe-1;outside_n+=pn-k;outside_e+=pe-k
        # EVERY variant is against the SAME original parent, not the preceding
        # variant's already-substituted topology or cumulative earlier counts.
        logical_n+=pn-k+fn-1;logical_e+=pe-k+fe;anchors+=required(request,"anchor_prepare_ns");adds+=required(request,"add_ns")
    expected.update(anchored_local_nodes=local_n,anchored_local_edges=local_e,anchored_clade_edges=clade_e,anchored_outside_nodes=outside_n,anchored_outside_edges=outside_e,
        anchored_logical_nodes=logical_n,anchored_logical_edges=logical_e,source_nodes=pn+logical_n,source_edges=pe+logical_e)
    for key,value in expected.items():required(row,key,value)
    n,e=required(row,"output_nodes"),required(row,"output_edges")
    if not binding["leaves"]<n<=pn+logical_n or not n-1<=e<=pe+logical_e or required(row,"tree_fast_path") not in (0,1):raise ValueError("complete merged snapshot geometry outside actual independent input union")
    required(row,"nodes_checked",n);required(row,"edges_checked",e)
    if required(row,"duplicate_nodes")>required(row,"source_nodes") or required(row,"duplicate_edges")>required(row,"source_edges"):raise ValueError("duplicate occurrence work exceeds logical input totals")
    for prefix,limit,empty in (("controller",32,True),("merger",256,True),("output",128,False)):previous.flow.extraction.budget(row,prefix,limit*MIB,empty)
    if required(row,"atlas_index_bytes")>required(row,"controller_peak_bytes") or not 0<required(row,"anchored_map_bytes")<=required(row,"merger_peak_bytes") or not 0<required(row,"merge_index_bytes")<=required(row,"merger_peak_bytes") or not 0<required(row,"add_rank_sort_workspace_bytes")<=required(row,"merger_peak_bytes") or not required(row,"add_rank_sort_comparisons"):raise ValueError("common global atlas/map/rank/index budget history omitted")
    for fields,enclosing in ((("atlas_validation_ns","atlas_plan_ns"),"atlas_total_ns"),(("atlas_total_ns",),"atlas_prepare_ns"),
            (("merge_anchored_mapping_ns",),"merge_anchored_bind_ns"),(("merge_add_attempt_ns",),"merge_anchored_bind_ns"),(("merge_anchored_bind_ns",),"bind_ns"),(("merge_add_ranks_ns",),"merge_add_attempt_ns"),
            (("merge_anchored_local_ns","merge_anchored_count_ns"),"merge_anchored_attempt_ns")):
        if sum(required(row,key) for key in fields)>required(row,enclosing):raise ValueError(f"clade-merges timing {fields} exceeds {enclosing}")
    if required(row,"merge_anchored_attempt_ns")>adds:raise ValueError("actual native anchored attempts exceed serial outer request intervals")
    if anchors+adds+sum(required(row,key) for key in ("atlas_prepare_ns","initialize_ns","bind_ns","merge_snapshot_ns","validation_ns"))>required(row,"total_ns"):raise ValueError("disjoint preparation/request/snapshot/validation phases exceed wrapper total")
    common={key:row[key] for key in MERGE_FIELDS if key!="workers_requested" and not key.endswith("_ns") and not any(term in key for term in ("bytes","allocations","workspace"))}
    return dict(common=common,requests=[{key:value for key,value in request.items() if not key.endswith("_ns")} for request in requests])


def audit_stdout(packet,config,binding):
    if packet["returncode"] or packet["timed_out"]:raise RuntimeError("original clade-merges CLI failed: "+packet["stderr"])
    if packet["stderr"]:raise ValueError("successful actual CLI emitted diagnostics")
    for key in ("process_wall_seconds","peak_rss_kib","user_seconds","system_seconds"):
        value=float(packet["native_measurements"].get(key,"nan"))
        if not math.isfinite(value) or value<0:raise ValueError("actual wait4 measurement absent/nonfinite")
    rows=[parse_response(line) for line in packet["stdout"].splitlines()];at=0
    def take(kind,name=None):
        nonlocal at
        if at==len(rows) or rows[at][:2]!=(kind,name):raise ValueError(f"unexpected/missing actual response {kind} {name}")
        result=rows[at][2];at+=1;return result
    loaded=take("loaded","source");schema(loaded,("handle","loads"),("handle",));required(loaded,"loads",1)
    if handle(loaded["handle"])!=(0,1):raise ValueError("loaded source handle differs")
    sample=take("sample_batch","parent");parent=take("sample_job","parent_0");science=previous.flow.extraction.audit_sample(sample,parent,config,binding)
    extraction=take("extract_many","frag");extracted=[take("extract_job",f"frag_{i}") for i in range(3)];previous.audit_extract_batch(extraction,extracted,binding)
    fitch=take("fitch","assigned");assigned=[take("fitch_job",n) for n in OUTPUT_NAMES];fitch_science=previous.flow.audit_fitch(fitch,assigned,config)
    for raw,job,(score,ua) in zip(extracted,assigned,previous.CANONICAL_FRAGMENT_ENDPOINTS):required(raw,"output_mutations",score);required(job,"source_score",score);required(job,"source_ua_score",ua)
    first=previous.flow.inventory(take,INPUT_NAMES+OUTPUT_NAMES,binding,assigned)
    for job,g in zip([parent]+extracted+assigned,first[1][1:]):required(job,"output_current_bytes",int(g["private_owned_bytes"]))
    expected={n:g for n,g in zip(INPUT_NAMES+OUTPUT_NAMES,first[1])};validations=[validation(take,config,OUTPUT_NAMES,first[1],expected,1536)]
    second=previous.flow.inventory(take,INPUT_NAMES+OUTPUT_NAMES,binding,assigned)
    if first!=second:raise ValueError("read-only source validation changes input owners")
    def drop(name,count,old):
        row=take("dropped",name);schema(row,("handle","retained_graphs","loads","workspace_owned_bytes","reserved_bytes"),("handle",));target=expected[name]
        if row["handle"]!=target["handle"]:raise ValueError("drop checked generation/name differs")
        for key,value in dict(retained_graphs=count,loads=1,reserved_bytes=(512+128*count)*MIB).items():required(row,key,value)
        current=required(row,"workspace_owned_bytes");minimum=int(target.get("private_owned_bytes",0))
        if not current<old or old-current<minimum:raise ValueError("drop did not release actual checked owner")
        return current
    current=int(first[0]["owned_bytes"])
    for i,name in enumerate(("source","frag_0","frag_1","frag_2")):current=drop(name,7-i,current)
    validations.append(validation(take,config,OUTPUT_NAMES,first[1],expected,1152));before=inventory(take,("parent_0",)+OUTPUT_NAMES,expected)
    if current!=int(before[0]["owned_bytes"]) or before[1]!=[expected[n] for n in ("parent_0",)+OUTPUT_NAMES]:raise ValueError("retained parent/assigned input rows changed across earlier drops")
    spr=take("spr","improved");jobs=[take("spr_job",n) for n in IMPROVED];trials=[take("spr_trial",n) for n in IMPROVED for _ in range(8)];spr_science=audit_spr(spr,jobs,trials,config,assigned)
    for name,job in zip(IMPROVED,jobs):expected[name]=dict(handle=job["handle"],kind="anchored_fragment",nodes=job["assigned_nodes"],edges=job["assigned_edges"],mutations=job["assigned_mutations"],private_owned_bytes=job["output_current_bytes"],private_reserved_bytes=job["output_limit_bytes"])
    ordered=(IMPROVED[0],"parent_0")+IMPROVED[1:];after=inventory(take,ordered+OUTPUT_NAMES,expected);validations.append(validation(take,config,IMPROVED,after[1],expected,1536));readonly=inventory(take,ordered+OUTPUT_NAMES,expected)
    if after!=readonly:raise ValueError("SPR result validation changes copied owner rows")
    current=int(after[0]["owned_bytes"])
    for i,name in enumerate(OUTPUT_NAMES):current=drop(name,6-i,current)
    validations.append(validation(take,config,IMPROVED,after[1],expected,1152));premerge=inventory(take,ordered,expected)
    if current!=int(premerge[0]["owned_bytes"]) or premerge[1]!=after[1][:4]:raise ValueError("parent/SPR rows changed after assigned-source destruction")
    merged=take("merge_clades","joined");requests=[take("merge_clades_request","joined") for _ in range(3)];merge_science=audit_merge(merged,requests,config,binding,[expected[n] for n in IMPROVED])
    expected["joined"]=dict(handle="4:2",kind="merged_result",nodes=merged["output_nodes"],edges=merged["output_edges"],mutations=merged["output_mutations"],private_owned_bytes=merged["output_current_bytes"],private_reserved_bytes=merged["output_limit_bytes"])
    joined=inventory(take,ordered+("joined",),expected);validations.append(validation(take,config,("joined",),joined[1],expected,1216));joined_readonly=inventory(take,ordered+("joined",),expected)
    if joined!=joined_readonly or joined[1][:4]!=premerge[1]:raise ValueError("merge/read-only validation altered either input or independent output")
    current=int(joined[0]["owned_bytes"])
    for i,name in enumerate(("parent_0",)+IMPROVED):current=drop(name,4-i,current)
    validations.append(validation(take,config,("joined",),joined[1],expected,704));survivor=inventory(take,("joined",),expected)
    if current!=int(survivor[0]["owned_bytes"]) or survivor[1]!=joined[1][-1:]:raise ValueError("whole merged result changed after parent/all-fragment destruction")
    current=drop("joined",0,current);cleared=inventory(take,(),expected)
    if current!=int(cleared[0]["owned_bytes"]) or at!=len(rows) or len(rows)!=134:raise ValueError("extra/missing accepted effect/response or final ownership")
    work=[[{key:j[key] for key in VALIDATION_FIELDS} for j in v[1]] for v in validations]
    if any(work[i]!=work[i+1] for i in (0,2,4)) or work[4][0]!={key:merged[key] for key in VALIDATION_FIELDS}:raise ValueError("same semantic role differs after source drops/from actual final merge validation")
    disjoint=required(sample,"total_ns")+required(extraction,"total_ns")+required(fitch,"initialization_ns")+required(fitch,"batch_ns")+required(spr,"total_ns")+required(merged,"total_ns")+sum(required(v[0],"total_ns") for v in validations)
    if disjoint/1e9>float(packet["native_measurements"]["process_wall_seconds"])+1e-6:raise ValueError("disjoint workspace intervals exceed whole CLI wall")
    return dict(science=science,sample=sample,extraction_batch=extraction,extraction_jobs=extracted,fitch=fitch,fitch_jobs=assigned,fitch_science=fitch_science,spr=spr,spr_jobs=jobs,spr_trials=trials,spr_science=spr_science,
        merge=merged,merge_requests=requests,merge_science=merge_science,validations=validations,validation_work=work,inventories=[p[0] for p in (first,second,before,after,readonly,premerge,joined,joined_readonly,survivor,cleared)],graphs=[p[1] for p in (first,second,before,after,readonly,premerge,joined,joined_readonly,survivor,cleared)])


def measurement_row(config,packet,p):
    return config|packet["native_measurements"]|dict(sample_batch_ns=p["sample"]["batch_ns"],extract_batch_ns=p["extraction_batch"]["total_ns"],fitch_batch_ns=p["fitch"]["batch_ns"],spr_total_ns=p["spr"]["total_ns"],
        **{"merge_"+key:p["merge"][key] for key in ("atlas_prepare_ns","bind_ns","validation_ns","total_ns")},merge_add_total_ns=sum(required(request,"add_ns") for request in p["merge_requests"]),merge_snapshot_ns=p["merge"]["merge_snapshot_ns"],
        **{key:p["merge"][key] for key in ("output_nodes","output_edges","output_mutations","output_alleles")},joined_validation_before_ns=p["validations"][4][0]["batch_ns"],joined_validation_survivor_ns=p["validations"][5][0]["batch_ns"],
        joined_current_bytes=p["merge"]["output_current_bytes"],merger_peak_bytes=p["merge"]["merger_peak_bytes"],merge_controller_peak_bytes=p["merge"]["controller_peak_bytes"],final_main_bytes=p["inventories"][-1]["main_owned_bytes"])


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
        manifest=dict(schema=SCHEMA,status="prepared",started_utc=datetime.now(timezone.utc).isoformat(),recipe=recipe,configurations=CONFIGURATIONS,executables=executables,sources=sources,input_binding=binding,observations=[],raw_records=0,platform=platform.platform(),cpu_affinity=sorted(os.sched_getaffinity(0)),
            proof_policy="ZERO exports: copied anchor/source score, actual strict RNG/move/work/UA, checked ordered original+THREE independent substituted native ingestions and final semantic work, both input rows preserved and whole output independently survives drops. NOT full graph/genome, independent optimum/biology or archival multiplicity proof (tiny independent controls)",
            measurement_policy="one whole CLI/config. ONE shared-owner merge transaction, SERIAL workers_used1; eager FULL-parent atlas/name sorting, source binding/maps/rank sort, outside scans, local replacement, snapshot and validation are nested costs, NOT fragment-total/parallel/novelty claims. Mapping accumulates allocation BEFORE add plus map fill INSIDE add: mapping and ordinary-add attempt PARTLY OVERLAP, never sum them as disjoint. SPR/job/native timers also nest; do not sum parallel job durations or owner peaks as wall/simultaneous RSS. All current/LIMIT/VA/RSS scopes differ; not cumulative multi-graft, exact unique-tree count or archival occurrence proof; no timing/allocator/improvement/idempotence gate",
            failure_policy="original argv/stdin/stdout/stderr/wait4 flushed BEFORE checking; stop first failure, no retry/redraw/overwrite/history/preparation/20B/PB/state/script exports")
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
            audit_invocation(packet,command,source);proof=audit_stdout(packet,config,binding);comparable={k:proof[k] for k in ("science","fitch_science","spr_science","merge_science","validation_work")}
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
        print(f"Campaign57 failed: {failure}",file=sys.stderr);return 1


if __name__=="__main__":raise SystemExit(main())
