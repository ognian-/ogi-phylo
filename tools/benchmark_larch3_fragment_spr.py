#!/usr/bin/env python3
"""Four fixed-UA fragment SPR workflows; copied reports, no graph exports.

Tiny independent native tests own full topology/genome/optimum proof. These
actual CLI children check journals, work, kinds and owner survival honestly.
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
import benchmark_larch3_extract_many as previous
import benchmark_larch3_spr_batch as native
from benchmark_larch3_extract_many import MIB, CONFIGURATIONS, INPUT, CLADES, INPUT_NAMES, OUTPUT_NAMES
from benchmark_larch3_extract_many import required, quoted, run_with_input, parse_response, schema, handle, audit_invocation, identity, build_identity, source_identity, archived
from benchmark_larch3_fragment_fitch import OBJECT_FIELDS, VALIDATION_FIELDS, VALIDATION_SUMMARY_FIELDS, VALIDATION_JOB_FIELDS

SCHEMA="ogi-phylo-larch3-fragment-spr-measurement-v1"
IMPROVED=tuple(f"improved_{i}" for i in range(3))
MEASUREMENT_FIELDS=("storage","workers","process_wall_seconds","peak_rss_kib","user_seconds","system_seconds","sample_batch_ns","atlas_prepare_ns","extract_batch_ns","fitch_batch_ns",
    "spr_prepare_ns","spr_search_ns","spr_publication_ns","spr_total_ns","completed_trials","search_queries","accepted","ties","worse","validation_before_spr_ns","validation_spr_survivor_ns",
    "spr_output_current_bytes","working_peak_sum_bytes","final_main_bytes")


def fixed_recipe():
    return previous.fixed_recipe()|dict(workspace_effects=28,stdout_lines=107,inventory_graph_counts=[8,8,3,6,6,3,0],validation_counts=[3,3,3,3],validation_jobs=12,
        working_bytes=128*MIB,spr_seed=2718,spr_start=12,spr_ids=[12,13,14],spr_trials=8,spr_attempts=1000,spr_jobs=3,valid_trials=24,search_queries=27,spr_publications=3,
        spr_admission_bytes=1696*MIB,spr_before_input_drops_admission_bytes=2208*MIB,spr_retained_bytes=1280*MIB,spr_validation_before_drops_bytes=1408*MIB)


def input_binding(path):
    return previous.input_binding(path)|dict(spr_seed=2718,spr_start=12,spr_ids=[12,13,14],spr_trials=8)


def cli_command(workload,config):
    return previous.cli_command(workload,config)+["--working-bytes",str(128*MIB)]


def stdin_source(path):
    prefix=previous.stdin_source(path).splitlines()[:-5]
    return "\n".join(prefix+["spr(improved,2718,12,8,assigned_0,assigned_1,assigned_2);","objects;","validate(improved_0,improved_1,improved_2);","objects;"]+
        [f"drop({n});" for n in OUTPUT_NAMES]+["validate(improved_0,improved_1,improved_2);","objects;"]+[f"drop({n});" for n in IMPROVED]+["objects;","quit;"])+"\n"


def audit_spr(summary,jobs,trials,config,sources):
    schema(summary,native.SUMMARY_FIELDS)
    for k,n in dict(seed=2718,start=12,trials=8,count=3,published=3,reserved_bytes=1696*MIB,cancelled=0,
            runtime_workers_requested=config["workers"],runtime_workers_prepared=config["workers"],controller_limit_bytes=32*MIB,controller_current_bytes=0).items():required(summary,k,n)
    previous.flow.extraction.budget(summary,"controller",32*MIB,True)
    for k in ("aggregate_reserved_bytes","owned_live_bytes","owned_peak_upper_bound_bytes","allocations","tracked_copy_bytes","index_bytes"):required(summary,"runtime_"+k,0)
    for k in ("queue_bytes","stack_bytes","frame_bytes","scope_bytes","control_bytes","planned_bytes","reserved_bytes","metadata_bytes"):
        if not required(summary,"runtime_"+k):raise ValueError("prepared runtime geometry absent")
    if any(required(summary,"runtime_"+k)>required(summary,"controller_peak_bytes") for k in ("reserved_bytes","control_bytes")):raise ValueError("runtime charged roots exceed controller peak")
    for phase in ("search","publication"):
        for k,n in dict(started=1,workers_requested=config["workers"],workers_used=min(3,config["workers"]),submitted=3,succeeded=3,failed=0,cancelled=0).items():required(summary,phase+"_"+k,n)
        if not 768*MIB<required(summary,phase+"_reserved_bytes")<=1696*MIB:raise ValueError("native current/private-LIMIT admission exceeds workspace LIMIT scope")
    if sum(required(summary,k) for k in ("prepare_ns","runtime_prepare_ns","search_ns","publication_ns"))>required(summary,"total_ns"):raise ValueError("disjoint SPR phases exceed wrapper total")
    normalized=[];journal=[]
    for i,(row,source) in enumerate(zip(jobs,sources)):
        schema(row,("id","source","handle")+native.JOB_FIELDS,("source","handle"))
        if handle(row["source"])!=(5+i,1) or handle(row["handle"])!=(i,2):raise ValueError("SPR source or fresh ABA publication identity differs")
        j={k:int(v) for k,v in row.items() if k not in ("source","handle")};n,e,l,s=(int(source[k]) for k in ("nodes","edges","leaves","active_sites"))
        # Both kernels count the fixed-boundary root optimum, independently of
        # tie reconstruction. Bind to this verified input, NOT boundary size31.
        expected=dict(id=12+i,initialized=1,status=2,search_status=2,publication_status=2,problem=0,problem_offset=0,initial_score=int(source["score"]),initial_ua_score=int(source["ua_score"]),
            initial_node_slots=n,initial_edge_slots=e,completed_trials=8,query_count=9,exhausted=0,working_planned_additional_node_slots=8,working_inventory_growths=0,
            working_inventory_copied_bytes=0,working_budget_failures=0,working_trial_started=8,working_local_checks=8)
        for k,v in expected.items():required(row,k,v)
        if not 0<=j["initial_ua_score"]<=j["initial_score"]:raise ValueError("initial query UA component outside its exact optimum")
        state=native.keyed(2718,12+i);required(row,"initial_rng_state",state)
        initial=j|dict(initial_node_slots=j["initial_query_node_slots"],initial_edge_slots=j["initial_query_edge_slots"])
        native.direct_work(initial,"initial_",n,e,l,s,n,e)
        active=list(range(n));edges=set(range(e));node_slots=n;edge_slots=e;score=j["initial_score"];ua=j["initial_ua_score"];accepted=ties=worse=attempts=invalid=0;elapsed=0
        for tindex,trow in enumerate(trials[i*8:(i+1)*8]):
            schema(trow,("id","trial")+native.TRIAL_FIELDS);t={k:int(v) for k,v in trow.items()}
            for k,v in dict(id=12+i,trial=tindex,state_before=state,incumbent_score=score,incumbent_ua_score=ua).items():required(trow,k,v)
            if not 1<=t["attempts"]<=1000 or t["invalid_proposals"]+1!=t["attempts"]:raise ValueError("valid trial attempt prefix differs")
            for _ in range(t["attempts"]):state,a=native.draw(state);state,b=native.draw(state)
            if t["state_after"]!=state or (t["src"],t["dst"])!=(active[a%len(active)],active[b%len(active)]):raise ValueError("continued keyed RNG/active-inventory proposal differs")
            if t["src"]==t["dst"] or not t["src"] or not t["dst"] or t["old_parent"] not in active or not t["old_parent"] or t["old_destination_parent"] not in active:raise ValueError("resolved move endpoints/parents are not live")
            suppress=t["suppressed"]
            if suppress not in (0,1) or t["new_parent"]!=node_slots or t["new_count"]!=(4 if suppress else 3) or t["removed_count"]!=(4 if suppress else 2):raise ValueError("stable graft/suppression cardinality differs")
            removed=[t["removed_edge"+str(k)] for k in range(t["removed_count"])];new=[t["new_edge"+str(k)] for k in range(t["new_count"])]
            if len(set(removed))!=len(removed) or not set(removed)<=edges or new!=list(range(edge_slots,edge_slots+t["new_count"])) or any(t["removed_edge"+str(k)] for k in range(t["removed_count"],4)) or any(t["new_edge"+str(k)] for k in range(t["new_count"],4)):raise ValueError("actual edge tombstone/append journal differs")
            if (t["bridge_child"] not in active if suppress else t["bridge_child"]!=native.MASK):raise ValueError("suppression bridge identity differs")
            candidate=len(active)+1-suppress;node_slots+=1;edge_slots+=t["new_count"]
            for k,v in dict(node_slots=node_slots,edge_slots=edge_slots,candidate_nodes=candidate,candidate_edges=candidate-1,query_score=t["candidate_score"],query_ua_score=t["candidate_ua_score"]).items():required(trow,k,v)
            if not 0<=t["candidate_ua_score"]<=t["candidate_score"]:raise ValueError("candidate UA exceeds actual query score")
            take=int(t["candidate_score"]<score);required(trow,"accepted",take)
            if take:
                accepted+=1;score=t["candidate_score"];ua=t["candidate_ua_score"]
                if suppress:position=active.index(t["old_parent"]);active[position]=active[-1];active.pop()
                active.append(t["new_parent"]);edges.difference_update(removed);edges.update(new)
            elif t["candidate_score"]==score:ties+=1
            else:worse+=1
            required(trow,"retained_nodes",len(active));required(trow,"retained_edges",len(edges))
            native.direct_work(t,"query_",candidate,candidate-1,l,s,node_slots,edge_slots)
            attempts+=t["attempts"];invalid+=t["invalid_proposals"];elapsed+=t["proposal_ns"]+t["query_ns"]+t["decision_ns"];journal.append(native.science_signature(trow))
        expected=dict(final_rng_state=state,final_score=score,final_ua_score=ua,accepted=accepted,ties=ties,worse=worse,working_attempted=attempts,working_applied=8,working_rejected=invalid,
            working_trial_committed=accepted,working_trial_rolled_back=8-accepted,working_node_slots=node_slots,working_edge_slots=edge_slots,working_live_nodes=len(active),working_live_edges=len(edges))
        for k,v in expected.items():required(row,k,v)
        for p in ("assigned_","validation_"):
            for k,v in dict(nodes=len(active),edges=len(edges),leaves=l,active_sites=s,score=score,ua_score=ua,node_site_cells=len(active)*s,edge_site_cells=len(edges)*s,tiles=(s+15)//16).items():required(row,p+k,v)
        for k,v in dict(assigned_dp_passes=1,assigned_leaf_lookups=l*s,assigned_mutations=score,assigned_alleles=score,compact_nodes=len(active),compact_edges=len(edges),compact_count_edges=len(edges),compact_write_edges=len(edges),compact_mutations=j["publication_source_score"]).items():required(row,k,v)
        if j["publication_source_score"]<score or not 0<=j["publication_source_ua_score"]<=j["publication_source_score"] or j["compact_samples"]!=l or j["compact_strings"]<29903 or not j["compact_remap_bytes"]:raise ValueError("final unassigned projection/assigned endpoint observations differ")
        for prefix in ("working","output"):previous.flow.extraction.budget(row,prefix,128*MIB,prefix=="working")
        if j["assigned_workspace_bytes"]>j["output_peak_bytes"] or not 0<j["assigned_payload_copied_bytes"]<=j["output_tracked_copy_bytes"] or j["compact_payload_copied_bytes"]>j["working_tracked_copy_bytes"]:raise ValueError("publication/projection payload histories differ")
        if elapsed>j["search_ns"] or j["compact_ns"]+j["assigned_ns"]+j["validation_ns"]>j["publication_ns"] or j["search_ns"]>required(summary,"search_ns") or j["publication_ns"]>required(summary,"publication_ns"):raise ValueError("nested query/publication timings exceed joined phases")
        normalized.append(native.science_signature(row))
    if sum(required(j,"prepare_ns") for j in jobs)>required(summary,"prepare_ns"):raise ValueError("serial working preparations exceed wrapper preparation")
    return dict(jobs=normalized,trials=journal)


def inventory(take,names,expected):
    row=take("objects");schema(row,OBJECT_FIELDS)
    for k,v in dict(graphs=len(names),has_run=0,loads=1,inspections=0,main_reserved_bytes=512*MIB,private_reserved_bytes=128*MIB*len(names),run_owned_bytes=0,run_reserved_bytes=0,reserved_bytes=(512+128*len(names))*MIB,aggregate_limit_bytes=2048*MIB).items():required(row,k,v)
    graphs=[]
    for name in names:
        g=take("object",name);schema(g,("handle","kind","nodes","edges","mutations","load","budget","private_owned_bytes","private_reserved_bytes"),("handle","kind","budget"))
        target=expected[name]
        if g["handle"]!=target["handle"] or g["kind"]!="anchored_fragment" or g["budget"]!="private":raise ValueError("per-input fragment kind/generation/independent budget differs")
        for k in ("nodes","edges","mutations","private_owned_bytes","private_reserved_bytes"):required(g,k,int(target[k]))
        required(g,"load",0);graphs.append(g)
    private=sum(int(g["private_owned_bytes"]) for g in graphs);required(row,"private_owned_bytes",private);required(row,"owned_bytes",required(row,"main_owned_bytes")+private)
    if not 0<required(row,"main_owned_bytes")<=512*MIB or required(row,"owned_bytes")>required(row,"reserved_bytes"):raise ValueError("actual unique owner accounting exceeds limits")
    return row,graphs


def validation(take,config,names,graphs,reservation):
    s=take("validated");schema(s,VALIDATION_SUMMARY_FIELDS)
    for k,v in dict(count=3,workers_requested=config["workers"],workers_used=min(3,config["workers"]),submitted=3,succeeded=3,failed=0,cancelled=0,reserved_bytes=reservation*MIB,controller_limit_bytes=32*MIB,controller_current_bytes=0).items():required(s,k,v)
    previous.flow.extraction.budget(s,"controller",32*MIB,True)
    if not 1<=required(s,"peak_active_job_lifetimes")<=min(3,config["workers"]) or required(s,"control_bytes")>required(s,"controller_peak_bytes") or not required(s,"control_bytes") or required(s,"prepare_ns")+required(s,"batch_ns")>required(s,"total_ns"):raise ValueError("validator capacity/controller/phase scope differs")
    rows=[];owners={g["handle"]:g for g in graphs}
    for i,name in enumerate(names):
        j=take("validation_job",name);schema(j,VALIDATION_JOB_FIELDS);g=next(g for g in graphs if g["handle"]==f"{i}:2");slot,generation=handle(g["handle"])
        for k,v in dict(input=i,source_slot=slot,source_generation=generation,status=2,problem=0,problem_offset=0,scratch_limit_bytes=32*MIB,scratch_current_bytes=0,tree_fast_path=1,nodes_checked=int(g["nodes"]),edges_checked=int(g["edges"])).items():required(j,k,v)
        for k in VALIDATION_FIELDS[3:11]:required(j,k,0)
        previous.flow.extraction.budget(j,"scratch",32*MIB,True,"tagged_peak_bytes")
        if required(j,"validation_ns")>required(s,"batch_ns"):raise ValueError("one validator exceeds joined phase")
        rows.append(j)
    required(s,"native_aggregate_reserved_bytes",sum(int(owners[f"{i}:2"]["private_owned_bytes"]) for i in range(3))+96*MIB+required(s,"control_bytes"))
    return s,rows


def audit_stdout(packet,config,binding):
    if packet["returncode"] or packet["timed_out"]:raise RuntimeError("original fragment-SPR CLI failed: "+packet["stderr"])
    if packet["stderr"]:raise ValueError("successful actual CLI emitted diagnostics")
    for k in ("process_wall_seconds","peak_rss_kib","user_seconds","system_seconds"):
        v=float(packet["native_measurements"].get(k,"nan"))
        if not math.isfinite(v) or v<0:raise ValueError("actual wait4 observation absent/nonfinite")
    rows=[parse_response(l) for l in packet["stdout"].splitlines()];at=0
    def take(kind,name=None):
        nonlocal at
        if at==len(rows) or rows[at][:2]!=(kind,name):raise ValueError(f"unexpected/missing response {kind} {name}")
        r=rows[at][2];at+=1;return r
    loaded=take("loaded","source");schema(loaded,("handle","loads"),("handle",));required(loaded,"loads",1)
    if handle(loaded["handle"])!=(0,1):raise ValueError("loaded source identity differs")
    sample=take("sample_batch","parent");parent=take("sample_job","parent_0");science=previous.flow.extraction.audit_sample(sample,parent,config,binding)
    batch=take("extract_many","frag");extracted=[take("extract_job",f"frag_{i}") for i in range(3)];previous.audit_extract_batch(batch,extracted,binding)
    fitch=take("fitch","assigned");assigned=[take("fitch_job",n) for n in OUTPUT_NAMES];fitch_science=previous.flow.audit_fitch(fitch,assigned,config)
    for e,j,(score,ua) in zip(extracted,assigned,previous.CANONICAL_FRAGMENT_ENDPOINTS):required(e,"output_mutations",score);required(j,"source_score",score);required(j,"source_ua_score",ua)
    first=previous.flow.inventory(take,INPUT_NAMES+OUTPUT_NAMES,binding,assigned)
    for j,g in zip([parent]+extracted+assigned,first[1][1:]):required(j,"output_current_bytes",int(g["private_owned_bytes"]))
    validators=[previous.flow.validation(take,config,binding,assigned,first[1],True)];second=previous.flow.inventory(take,INPUT_NAMES+OUTPUT_NAMES,binding,assigned)
    if first!=second:raise ValueError("read-only initial validation changed copied owners")
    def drop(name,slot,generation,count,previous_owned,minimum):
        d=take("dropped",name);schema(d,("handle","retained_graphs","loads","workspace_owned_bytes","reserved_bytes"),("handle",))
        if handle(d["handle"])!=(slot,generation):raise ValueError("drop generation/name identity differs")
        for k,v in dict(retained_graphs=count,loads=1,reserved_bytes=(512+128*count)*MIB).items():required(d,k,v)
        now=required(d,"workspace_owned_bytes")
        if not now<previous_owned or previous_owned-now<minimum:raise ValueError("drop did not release its real independent owner")
        return now
    current=int(first[0]["owned_bytes"])
    for i,name in enumerate(INPUT_NAMES):current=drop(name,i,1,7-i,current,0 if i==0 else int(first[1][i]["private_owned_bytes"]))
    validators.append(previous.flow.validation(take,config,binding,assigned,first[1],False));before=previous.flow.inventory(take,OUTPUT_NAMES,binding,assigned)
    if current!=int(before[0]["owned_bytes"]) or before[1]!=first[1][5:]:raise ValueError("assigned input owners changed across five earlier drops")
    spr=take("spr","improved");jobs=[take("spr_job",name) for name in IMPROVED];trials=[take("spr_trial",name) for name in IMPROVED for _ in range(8)];spr_science=audit_spr(spr,jobs,trials,config,assigned)
    expected={n:g for n,g in zip(OUTPUT_NAMES,before[1])}
    for name,j in zip(IMPROVED,jobs):expected[name]=dict(handle=j["handle"],nodes=j["assigned_nodes"],edges=j["assigned_edges"],mutations=j["assigned_mutations"],private_owned_bytes=j["output_current_bytes"],private_reserved_bytes=j["output_limit_bytes"])
    after=inventory(take,IMPROVED+OUTPUT_NAMES,expected);validators.append(validation(take,config,IMPROVED,after[1],1408));readonly=inventory(take,IMPROVED+OUTPUT_NAMES,expected)
    if after!=readonly:raise ValueError("read-only SPR output validation changes actual owners")
    current=int(after[0]["owned_bytes"])
    for i,name in enumerate(OUTPUT_NAMES):current=drop(name,5+i,1,5-i,current,int(expected[name]["private_owned_bytes"]))
    validators.append(validation(take,config,IMPROVED,after[1],1024));survivors=inventory(take,IMPROVED,expected)
    if current!=int(survivors[0]["owned_bytes"]) or survivors[1]!=after[1][:3]:raise ValueError("SPR outputs changed after all assigned sources dropped")
    for i,name in enumerate(IMPROVED):current=drop(name,i,2,2-i,current,int(expected[name]["private_owned_bytes"]))
    cleared=inventory(take,(),expected)
    if current!=int(cleared[0]["owned_bytes"]) or at!=len(rows) or len(rows)!=107:raise ValueError("missing/extra effect/response or final owner accounting")
    work=[[{k:j[k] for k in VALIDATION_FIELDS} for j in v[1]] for v in validators]
    if work[0]!=work[1] or work[2]!=work[3]:raise ValueError("same role semantic work changes after all source drops")
    elapsed=required(sample,"total_ns")+required(batch,"total_ns")+required(fitch,"initialization_ns")+required(fitch,"batch_ns")+required(spr,"total_ns")+sum(required(v[0],"total_ns") for v in validators)
    if elapsed/1e9>float(packet["native_measurements"]["process_wall_seconds"])+1e-6:raise ValueError("disjoint workspace/native phases exceed whole CLI wall")
    return dict(science=science,sample=sample,extraction_batch=batch,extraction_jobs=extracted,fitch=fitch,fitch_jobs=assigned,fitch_science=fitch_science,spr=spr,spr_jobs=jobs,spr_trials=trials,spr_science=spr_science,
        validations=validators,validation_work=work,inventories=[p[0] for p in (first,second,before,after,readonly,survivors,cleared)],graphs=[p[1] for p in (first,second,before,after,readonly,survivors,cleared)])


def measurement_row(config,packet,p):
    return config|packet["native_measurements"]|dict(sample_batch_ns=p["sample"]["batch_ns"],atlas_prepare_ns=p["extraction_batch"]["atlas_prepare_ns"],extract_batch_ns=p["extraction_batch"]["total_ns"],fitch_batch_ns=p["fitch"]["batch_ns"],
        **{"spr_"+k:p["spr"][k] for k in ("prepare_ns","search_ns","publication_ns","total_ns")},completed_trials=sum(required(j,"completed_trials") for j in p["spr_jobs"]),search_queries=sum(required(j,"query_count") for j in p["spr_jobs"]),
        **{k:sum(required(j,k) for j in p["spr_jobs"]) for k in ("accepted","ties","worse")},validation_before_spr_ns=p["validations"][1][0]["batch_ns"],validation_spr_survivor_ns=p["validations"][3][0]["batch_ns"],
        spr_output_current_bytes=p["inventories"][5]["private_owned_bytes"],working_peak_sum_bytes=sum(required(j,"working_peak_bytes") for j in p["spr_jobs"]),final_main_bytes=p["inventories"][-1]["main_owned_bytes"])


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
            proof_policy="ZERO exports: copied canonical anchor/source score, actual strict RNG/move/trial/work/UA chain, fragment kinds and private owner survival; NOT full graph/genome or independent optimum proof (tiny independent native tests)",
            measurement_policy="one whole CLI/config; atlas/extraction/Fitch and SPR wrappers differ. SPR prepare/runtime/search/publication nest in total; per-job queries/compact/assignment/verify nest further, parallel job times NOT summed as batch wall. Owner peaks/current/LIMIT/VA/RSS differ. Prepared P4 vs effective3 is capacity, NOT observed CPU overlap; no improvement/timing/allocator gate",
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
            audit_invocation(packet,command,source);proof=audit_stdout(packet,config,binding);comparable={k:proof[k] for k in ("science","fitch_science","spr_science","validation_work")}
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
        print(f"Campaign55 failed: {failure}",file=sys.stderr);return 1


if __name__=="__main__":raise SystemExit(main())
