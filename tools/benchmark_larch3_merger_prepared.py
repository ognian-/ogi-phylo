#!/usr/bin/env python3
"""One chain/P1 retained pair: uncached versus owner-local prepared snapshots.

Only publication spelling differs. Both seed BASE once and perform three full
DONOR validations, fresh independently owned outputs and full output validation.
The unchanged TREE proves cost/lifetime consistency, not cache invalidation
science or a timing/memory win; tiny changed-DAG/weight tests own those proofs.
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

import benchmark_larch3_merger as retained
import benchmark_larch3_merge_subdags_final as prior
from benchmark_larch3_merge_subdags_final import MIB, INPUT, OUTPUT_FIELDS, VALIDATION_FIELDS, SUBDAG_FIELDS
from benchmark_larch3_merge_subdags_final import required, quoted, run_with_input, parse_response, schema, handle, budget
from benchmark_larch3_merge_subdags_final import audit_invocation, identity, build_identity, source_identity, archived

SCHEMA="ogi-phylo-larch3-prepared-merger-measurement-v1"
CONFIGURATIONS=[dict(storage="chain",workers=1,arm=arm) for arm in ("uncached","prepared")]
STATUS_FIELDS=tuple("generation phase intent_count matched_intents reconciled_prefix_nodes dirty nodes edges merger_limit_bytes merger_current_bytes merger_peak_bytes merger_scratch_peak_bytes merger_allocations merger_tracked_copy_bytes workspace_owned_bytes workspace_reserved_bytes workspace_owned_peak_upper_bound_bytes problem problem_offset".split())
BUDGET_FIELDS=tuple("limit_bytes current_bytes peak_bytes scratch_peak_bytes allocations tracked_copy_bytes".split())
WORK_FIELDS=tuple("setup_ns validation_ns local_ns context_ns statistics_ns local_nodes internal_edges context_attachments context_node_scans context_partition_probes statistics_leaf_sets projection_edges projection_mutations projection_alleles projection_shared_updates projection_copied_materializations projection_copied_builds".split())
BEGIN_FIELDS=STATUS_FIELDS+tuple("source initialized base_attempted base_added cancelled initialize_ns add_ns total_ns".split())
STAGE_FIELDS=STATUS_FIELDS+tuple("source cancelled total_ns stage_attempted local_staged retained intent_index stage_intent_count stage_problem stage_problem_offset stage_total_ns".split())+tuple("stage_"+key for key in WORK_FIELDS)+SUBDAG_FIELDS
RECONCILE_FIELDS=tuple("reconcile_attempted waiting ready reconcile_intent_count waiting_intents first_waiting reconcile_prefix_nodes preflight_root_visits preflight_node_scans preflight_partition_probes preflight_matches processed_intents preflight_ns reconcile_total_ns reconcile_problem reconcile_problem_offset".split())
PUBLISH_FIELDS=STATUS_FIELDS+tuple("builder result snapshot_attempted snapshot_complete validated published cancelled output_nodes output_edges output_mutations output_alleles snapshot_ns validation_ns total_ns validated_nodes validated_edges".split())+tuple("output_"+key for key in BUDGET_FIELDS)+RECONCILE_FIELDS+tuple("reconcile_"+key for key in WORK_FIELDS)
RETIRE_FIELDS=STATUS_FIELDS+tuple("released_"+key for key in BUDGET_FIELDS)+("total_ns",)
OBJECT_FIELDS=tuple("graphs has_run main_owned_bytes main_reserved_bytes private_owned_bytes private_reserved_bytes run_owned_bytes run_reserved_bytes owned_bytes reserved_bytes aggregate_limit_bytes loads inspections".split())
PLAN_FIELDS=tuple("""plan_attempted plan_hit plan_built plan_invalidated plan_valid plan_source_nodes plan_source_edges plan_active_edges plan_mutations plan_bytes plan_prepare_ns plan_total_ns plan_key_ns plan_order_ns plan_clade_ns plan_edge_sort_ns plan_mutation_count_ns plan_emit_ns plan_mutation_write_ns plan_transfer_ns plan_transfer_plan_ns plan_seed_check_ns plan_finalize_ns plan_clade_assignments plan_sort_calls plan_mutation_count_edges plan_mutation_write_edges plan_transfer_calls plan_transfer_roots plan_problem plan_problem_offset""".split())
PREPARED_FIELDS=PUBLISH_FIELDS+PLAN_FIELDS
PLAN_SUM_FIELDS=tuple("plan_"+key for key in """prepare_ns total_ns key_ns order_ns clade_ns edge_sort_ns mutation_count_ns emit_ns mutation_write_ns transfer_ns transfer_plan_ns seed_check_ns finalize_ns clade_assignments sort_calls mutation_count_edges mutation_write_edges transfer_calls transfer_roots""".split())
MEASUREMENT_FIELDS=retained.MEASUREMENT_FIELDS+("plan_reported","plan_attempts","plan_hits","plan_builds","plan_invalidations","plan_payload_max_bytes",*PLAN_SUM_FIELDS)


def fixed_recipe():
    base=retained.fixed_recipe()
    return {key:value for key,value in base.items() if key not in (
        "arms","full_donor_validations","base_seeds","snapshot_count","workspace_effects","stdout_lines","inventory_graph_counts",
        "final_handles","probe_handles","control_merge_admission_bytes","retained_begin_admission_bytes","retained_stage_held_bytes",
        "retained_publish_held_bytes","validation_admission_bytes","proof_scope","cost_scope")}|dict(
        arms=["uncached","prepared"],full_donor_validations={"uncached":3,"prepared":3},base_seeds={"uncached":1,"prepared":1},
        snapshot_count={"uncached":3,"prepared":3},workspace_effects={"uncached":33,"prepared":33},stdout_lines={"uncached":63,"prepared":63},
        inventory_graph_counts={arm:[1,1,2,3,2,1,2,1,1,1,1,2,1,0] for arm in ("uncached","prepared")},
        final_handles={arm:"0:2" for arm in ("uncached","prepared")},probe_handles={arm:"1:2" for arm in ("uncached","prepared")},
        begin_admission_bytes=768*MIB,stage_held_bytes=[n*MIB for n in (768,896,896)],publish_held_bytes=[n*MIB for n in (896,1024,1024)],
        validation_admission_bytes={arm:[n*MIB for n in (960,704,704)] for arm in ("uncached","prepared")},
        plan_builds=1,plan_hits=2,plan_invalidations=0,
        proof_scope="Same unchanged original TREE selection three times. Compare copied science/validation/sample and fresh output ownership; tiny changed-DAG/weight/UA tests own cache invalidation and live-weight science, NOT this cost control",
        cost_scope="Both BASE1/full DONOR validation3/snapshot3/full output validation3. Only publication spelling differs. Prepared builds1/hits2, still writes all mutations/transfers genomes into three independent outputs. Plan payload is capacity, NOT extra whole-budget ownership or RSS; MERGE history counted ONCE at retirement plus three outputs. Uncached plan phases UNREPORTED, blank TSV cells mean unknown, NOT zero cost. No timing/memory/statistical/biology gate")


def input_binding(path):return retained.input_binding(path)
def cli_command(workload,config):return retained.cli_command(workload,config)


def stdin_source(path,arm):
    if arm not in ("uncached","prepared"):raise ValueError("unknown frozen prepared-merger arm")
    source=retained.stdin_source(path,"retained")
    return source.replace("merger_publish(","merger_publish_prepared(") if arm=="prepared" else source


def audit_plan(row,binding,index):
    exact=dict(plan_attempted=1,plan_hit=int(index>1),plan_built=int(index==1),plan_invalidated=0,plan_valid=1,
        plan_source_nodes=binding["nodes"],plan_source_edges=binding["edges"],plan_active_edges=binding["edges"],
        plan_mutations=binding["mutations"],plan_clade_assignments=binding["edges"] if index==1 else 0,
        plan_sort_calls=int(index==1),plan_mutation_count_edges=binding["edges"] if index==1 else 0,
        plan_mutation_write_edges=binding["edges"],plan_transfer_calls=1,plan_transfer_roots=binding["nodes"],plan_problem=0,plan_problem_offset=0)
    for key,value in exact.items():required(row,key,value)
    if not 8*binding["nodes"]+32*binding["edges"]<=required(row,"plan_bytes")<required(row,"merger_current_bytes"):raise ValueError("retained plan capacity missing or confused with whole MERGE owner")
    planning=("key","order","clade","edge_sort","mutation_count")
    if index>1:
        for phase in planning:required(row,"plan_"+phase+"_ns",0)
    if sum(required(row,"plan_"+phase+"_ns") for phase in planning)>required(row,"plan_prepare_ns"):raise ValueError("disjoint planning phases exceed nested preparation")
    execution=("emit","mutation_write","transfer","finalize")
    if required(row,"plan_prepare_ns")+sum(required(row,"plan_"+phase+"_ns") for phase in execution)>required(row,"plan_total_ns") or required(row,"plan_total_ns")>required(row,"snapshot_ns"):raise ValueError("current preparation/emission/transfer/finalization exceed native/common snapshot")
    if required(row,"plan_transfer_plan_ns")>required(row,"plan_transfer_ns") or required(row,"plan_seed_check_ns")>required(row,"plan_finalize_ns"):raise ValueError("nested transfer plan/seed check exceeds enclosing phase")


def audit_status(row,binding,intents,matched,prefix,dirty,phase):
    for key,value in dict(generation=1,intent_count=intents,matched_intents=matched,reconciled_prefix_nodes=prefix,dirty=dirty,
            nodes=binding["nodes"],edges=binding["edges"],problem=0,problem_offset=0).items():required(row,key,value)
    if row["phase"]!=phase:raise ValueError("retained phase differs")
    budget(row,"merger",256*MIB,False)
    owned=required(row,"workspace_owned_bytes");reserved=required(row,"workspace_reserved_bytes")
    if not 0<owned<=reserved<=2048*MIB or required(row,"workspace_owned_peak_upper_bound_bytes")<owned:raise ValueError("global retained ownership observation invalid")


def audit_work(row,prefix,exact,total):
    for key in WORK_FIELDS:
        if not key.endswith("_ns") and key not in exact:required(row,prefix+key,0)
    for key,value in exact.items():required(row,prefix+key,value)
    if sum(required(row,prefix+phase+"_ns") for phase in ("setup","validation","local","context","statistics"))>total:raise ValueError("disjoint native work phases exceed current operation")


def audit_stdout(packet,config,binding):
    if config not in CONFIGURATIONS:raise ValueError("configuration outside frozen two-child recipe")
    if packet["returncode"] or packet["timed_out"]:raise RuntimeError("original retained CLI failed: "+packet["stderr"])
    if packet["stderr"]:raise ValueError("successful actual CLI emitted diagnostics")
    for key in ("process_wall_seconds","peak_rss_kib","user_seconds","system_seconds"):
        value=float(packet["native_measurements"].get(key,"nan"))
        if not math.isfinite(value) or value<0:raise ValueError("actual wait4 observation missing/nonfinite")
    rows=[parse_response(text) for text in packet["stdout"].splitlines()];at=0
    def take(kind,name=None):
        nonlocal at
        if at==len(rows) or rows[at][:2]!=(kind,name):raise ValueError(f"unexpected/missing actual response {kind} {name}")
        row=rows[at][2];at+=1;return row
    loaded=take("loaded","source");schema(loaded,("handle","loads"),("handle",));required(loaded,"loads",1)
    if loaded["handle"]!="0:1":raise ValueError("original MAIN input handle differs")
    expected=dict(source=dict(handle="0:1",kind="loaded_dag",nodes=binding["nodes"],edges=binding["edges"],mutations=binding["mutations"]))
    live=["source"];inventories=[];graphs=[];merger_rows=[];last_status=None;active=False;current=0
    def inventory(released=False):
        nonlocal current
        row=take("objects");schema(row,OBJECT_FIELDS);private_count=sum(name!="source" for name in live)
        reserved=(512+128*private_count+256*active)*MIB
        for key,value in dict(graphs=len(live),has_run=0,loads=1,inspections=0,main_reserved_bytes=512*MIB,private_reserved_bytes=private_count*128*MIB,
                run_owned_bytes=0,run_reserved_bytes=0,reserved_bytes=reserved,aggregate_limit_bytes=2048*MIB).items():required(row,key,value)
        observed=[]
        for name in sorted(live,key=lambda name:handle(expected[name]["handle"])[0]):
            item=take("object",name);target=expected[name];private=name!="source"
            fields=("handle","kind","nodes","edges","mutations","load","budget")+(("private_owned_bytes","private_reserved_bytes") if private else ())
            schema(item,fields,("handle","kind","budget"))
            for key in ("handle","kind"):
                if item[key]!=target[key]:raise ValueError("independent graph name/kind/ABA handle differs")
            if item["budget"]!=("private" if private else "main"):raise ValueError("MAIN/private graph role differs")
            for key in ("nodes","edges","mutations"):required(item,key,int(target[key]))
            required(item,"load",int(not private))
            if private:
                for key in ("private_owned_bytes","private_reserved_bytes"):required(item,key,int(target[key]))
                if not 0<required(item,"private_owned_bytes")<=required(item,"private_reserved_bytes",128*MIB):raise ValueError("published owner exceeds quota")
            # An independently published snapshot never changes after staging,
            # dropping inputs, later publication, or builder retirement.
            if "observed" in target and item!=target["observed"]:raise ValueError("previous graph observation changed")
            target["observed"]=item;observed.append(item)
        private=sum(int(item.get("private_owned_bytes",0)) for item in observed);required(row,"private_owned_bytes",private)
        owner=0
        if active:
            status=take("merger","grow");schema(status,STATUS_FIELDS,("phase",))
            for key in STATUS_FIELDS:
                if not key.startswith("workspace_") and status[key]!=last_status[key]:raise ValueError("inventory retained state/history differs")
            owner=required(status,"merger_current_bytes");required(status,"workspace_owned_bytes",required(row,"owned_bytes"));required(status,"workspace_reserved_bytes",reserved)
            if required(status,"workspace_owned_peak_upper_bound_bytes")<required(row,"owned_bytes"):raise ValueError("inventory peak omits held owners")
            merger_rows.append(status)
        required(row,"owned_bytes",required(row,"main_owned_bytes")+private+owner)
        if not 0<required(row,"main_owned_bytes")<=512*MIB or required(row,"owned_bytes")>reserved:raise ValueError("inventory complete owner sum exceeds quotas")
        if released and current!=int(row["owned_bytes"]):raise ValueError("preceding release differs from inventory")
        current=int(row["owned_bytes"]);inventories.append(row);graphs.append(observed);return row,observed
    def status(row,fields,intents,matched,prefix,dirty,phase,reserved):
        nonlocal last_status,current
        strings=[key for key in ("phase","source","builder","result") if key in fields];schema(row,fields,strings)
        audit_status(row,binding,intents,matched,prefix,dirty,phase);required(row,"workspace_reserved_bytes",reserved*MIB)
        if last_status:
            for key in ("merger_peak_bytes","merger_allocations","merger_tracked_copy_bytes"):
                if required(row,key)<required(last_status,key):raise ValueError("retained cumulative allocation/copy/peak history decreased")
        last_status=row;current=required(row,"workspace_owned_bytes")
    def drop(name):
        nonlocal current
        row=take("dropped",name);schema(row,("handle","retained_graphs","loads","workspace_owned_bytes","reserved_bytes"),("handle",))
        if name not in live or row["handle"]!=expected[name]["handle"]:raise ValueError("drop generation/name differs")
        live.remove(name)
        for key,value in dict(retained_graphs=len(live),loads=1,reserved_bytes=(512+128*sum(name!="source" for name in live)+256*active)*MIB).items():required(row,key,value)
        after=required(row,"workspace_owned_bytes")
        if not after<current or current-after<int(expected[name].get("private_owned_bytes",0)):raise ValueError("drop releases no complete source/output owner")
        current=after
    inventory();begin=take("merger_begin","grow");active=True
    status(begin,BEGIN_FIELDS,0,0,binding["nodes"],0,"ready",768)
    if begin["source"]!="0:1":raise ValueError("BASE source differs")
    for key,value in dict(initialized=1,base_attempted=1,base_added=1,cancelled=0).items():required(begin,key,value)
    if required(begin,"initialize_ns")+required(begin,"add_ns")>required(begin,"total_ns"):raise ValueError("BASE setup/add exceed begin")
    inventory();stages=[];publications=[]
    def stage(index,reservation):
        row=take("merger_stage","grow");status(row,STAGE_FIELDS,index+1,index,binding["nodes"] if index else 0,1,"staged",reservation)
        if row["source"]!="0:1":raise ValueError("stage must use ORIGINAL immutable DONOR")
        for key,value in dict(cancelled=0,stage_attempted=1,local_staged=1,retained=1,intent_index=index,stage_intent_count=index+1,stage_problem=0,stage_problem_offset=0).items():required(row,key,value)
        prior.audit_selection(row,binding,required(row,"merger_peak_bytes"))
        audit_work(row,"stage_",dict(local_nodes=696,internal_edges=695,projection_edges=696,projection_mutations=1057,projection_alleles=1057,projection_shared_updates=1057),required(row,"stage_total_ns"))
        if required(row,"stage_total_ns")>required(row,"total_ns") or required(row,"subdag_selection_ns")>required(row,"stage_setup_ns") or required(row,"subdag_alternative_ns")>required(row,"stage_local_ns"):raise ValueError("stage/nested selector/alternative timing containment differs")
        stages.append(row)
    def publish(name,destination,index,reservation):
        row=take("merger_publish_prepared" if config["arm"]=="prepared" else "merger_publish",name)
        status(row,PREPARED_FIELDS if config["arm"]=="prepared" else PUBLISH_FIELDS,index,index,binding["nodes"],0,"ready",reservation)
        if config["arm"]=="prepared":audit_plan(row,binding,index)
        if row["builder"]!="grow" or row["result"]!=destination:raise ValueError("publication builder/result/ABA differs")
        exact=dict(snapshot_attempted=1,snapshot_complete=1,validated=1,published=1,cancelled=0,validated_nodes=binding["nodes"],validated_edges=binding["edges"],
            output_nodes=binding["nodes"],output_edges=binding["edges"],output_mutations=binding["mutations"],output_alleles=binding["source_alleles"],
            reconcile_attempted=1,waiting=0,ready=1,reconcile_intent_count=index,waiting_intents=0,first_waiting=(1<<64)-1,reconcile_prefix_nodes=binding["nodes"],
            preflight_root_visits=1,preflight_node_scans=binding["nodes"]-1,preflight_matches=1,processed_intents=1,reconcile_problem=0,reconcile_problem_offset=0)
        for key,value in exact.items():required(row,key,value)
        if required(row,"preflight_partition_probes")<1 or required(row,"reconcile_context_partition_probes")<1:raise ValueError("preflight/context discovery probes omitted")
        audit_work(row,"reconcile_",dict(context_attachments=1,context_node_scans=binding["nodes"]-1,context_partition_probes=required(row,"reconcile_context_partition_probes")),required(row,"reconcile_total_ns")-required(row,"preflight_ns"))
        if sum(required(row,key) for key in ("reconcile_total_ns","snapshot_ns","validation_ns"))>required(row,"total_ns"):raise ValueError("disjoint current reconcile/snapshot/validation exceed publication")
        budget(row,"output",128*MIB,False)
        expected[name]=dict(handle=destination,kind="merged_result",nodes=row["output_nodes"],edges=row["output_edges"],mutations=row["output_mutations"],private_owned_bytes=row["output_current_bytes"],private_reserved_bytes=row["output_limit_bytes"])
        live.append(name);publications.append(row);inventory()
    stage(0,768);publish("tmp0","1:1",1,896)
    stage(1,896);publish("tmp1","2:1",2,1024)
    drop("tmp0");inventory(True);stage(2,896);drop("source");inventory(True)
    publish("joined","0:2",3,1024);drop("tmp1");joined=inventory(True)
    def validate(name,reservation):
        return prior.single.reference.owners.single.validation(take,config,(name,),graphs[-1],expected,reservation)
    validations=[validate("joined",960)];readonly=inventory()
    if readonly!=joined:raise ValueError("read-only pre-retire validation changes graph/owner observations")
    retire=take("merger_retire","grow");status(retire,RETIRE_FIELDS,3,3,binding["nodes"],0,"ready",896)
    budget(retire,"released",256*MIB,True)
    for key in ("peak_bytes","scratch_peak_bytes","allocations","tracked_copy_bytes"):required(retire,"released_"+key,required(retire,"merger_"+key))
    active=False;retired=inventory()
    if retired[1]!=joined[1] or required(retired[0],"owned_bytes")>=required(retire,"workspace_owned_bytes"):raise ValueError("retiring builder changes snapshot or releases no owner")
    validations.append(validate("joined",704));survivor=inventory()
    if survivor!=retired:raise ValueError("builder-free validation changes final owner")
    probe_batch=take("sample_batch","probe");probe=take("sample_job","probe_0")
    probe_science=prior.single.reference.audit_sample(probe_batch,probe,config,binding,"0:2","1:2",800)
    expected["probe_0"]=dict(handle="1:2",kind="sampled_tree",nodes=probe["selected_nodes"],edges=probe["selected_edges"],mutations=probe["selected_mutations"],private_owned_bytes=probe["output_current_bytes"],private_reserved_bytes=probe["output_limit_bytes"])
    live.append("probe_0");sampled=inventory();drop("joined");validations.append(validate("probe_0",704));inventory(True);drop("probe_0");inventory(True)
    recipe=fixed_recipe()
    if at!=len(rows) or len(rows)!=recipe["stdout_lines"][config["arm"]] or [int(row["graphs"]) for row in inventories]!=recipe["inventory_graph_counts"][config["arm"]] or len(merger_rows)!=8:raise ValueError("frozen response/effect/inventory lifecycle differs")
    work=[[{key:job[key] for key in VALIDATION_FIELDS} for job in validation[1]] for validation in validations]
    if work[0]!=work[1]:raise ValueError("joined validation science changes after builder retirement")
    for entries in work:
        for key,value in dict(tree_fast_path=1,nodes_checked=binding["nodes"],edges_checked=binding["edges"]).items():required(entries[0],key,value)
    sequential=sum(required(row,"total_ns") for row in (begin,*stages,*publications,retire,probe_batch))+sum(required(row[0],"total_ns") for row in validations)
    if sequential/1e9>float(packet["native_measurements"]["process_wall_seconds"]):raise ValueError("disjoint current operation intervals exceed actual whole CLI wall")
    return dict(arm=config["arm"],begin=begin,stages=stages,publications=publications,retire=retire,merger_rows=merger_rows,inventories=inventories,graphs=graphs,probe_batch=probe_batch,probe=probe,probe_science=probe_science,validations=validations,validation_work=work)


def comparison(proof):
    final=proof["merges"][-1] if proof["arm"]=="control" else proof["publications"][-1]
    return {key:proof[key] for key in ("probe_science","validation_work")}|dict(final_geometry={key:final[key] for key in OUTPUT_FIELDS})


def measurement_row(config,packet,proof):
    result=retained.measurement_row(config,packet,proof)
    reported=config["arm"]=="prepared";rows=proof["publications"]
    if reported and len({required(row,"plan_bytes") for row in rows})!=1:raise ValueError("unchanged canonical plan capacity differs across hits")
    return result|dict(plan_reported=int(reported),plan_attempts=3 if reported else "",plan_hits=sum(required(row,"plan_hit") for row in rows) if reported else "",
        plan_builds=sum(required(row,"plan_built") for row in rows) if reported else "",plan_invalidations=sum(required(row,"plan_invalidated") for row in rows) if reported else "",
        plan_payload_max_bytes=max(required(row,"plan_bytes") for row in rows) if reported else "",
        **{key:sum(required(row,key) for row in rows) if reported else "" for key in PLAN_SUM_FIELDS})


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    for key in ("workload","runner","output"):parser.add_argument("--"+key,type=Path,required=True)
    parser.add_argument("--input",type=Path,default=INPUT)
    for key,default in (("source",Path(__file__).resolve().parents[1]),("libogi-source",Path("/home/ogi-agent/github/libogi")),("ckit-source",Path("/home/ogi-agent/github/ckit"))):parser.add_argument("--"+key,type=Path,default=default)
    args=parser.parse_args();manifest=raw=None;owned=False
    try:
        output=archived(args.output);manifest_path,raw_path,failure_path=(Path(str(output)+suffix) for suffix in (".manifest.json",".runs.jsonl.gz",".failure.json"))
        if any(path.exists() for path in (output,manifest_path,raw_path,failure_path)):raise ValueError("epoch exists; retain original attempts and choose fresh paths")
        programs={"workload":args.workload.resolve(),"runner":args.runner.resolve()};executables={key:identity(path)|{"build":build_identity(path)} for key,path in programs.items()}
        repositories={"ogi_phylo":args.source.resolve(),"libogi":args.libogi_source.resolve(),"ckit":args.ckit_source.resolve()};sources={key:source_identity(path) for key,path in repositories.items()}
        binding=input_binding(args.input);recipe=fixed_recipe();scripts={arm:stdin_source(binding["source"]["path"],arm) for arm in recipe["arms"]};output.parent.mkdir(parents=True,exist_ok=True)
        manifest=dict(schema=SCHEMA,status="prepared",started_utc=datetime.now(timezone.utc).isoformat(),recipe=recipe,configurations=CONFIGURATIONS,executables=executables,sources=sources,input_binding=binding,observations=[],raw_records=0,platform=platform.platform(),cpu_affinity=sorted(os.sched_getaffinity(0)),
            proof_policy=recipe["proof_scope"],measurement_policy=recipe["cost_scope"]+" Whole CLI wall/RSS are distinct from nested native/current-call times. Owner peaks are not simultaneous RSS. Private builder history counted once at retire plus three independent outputs; preflight is not free. No timing/quality/statistical gate",
            failure_policy="original argv/stdin/stdout/stderr/wait4 flushed BEFORE checking; stop first failure, no retry/redraw/overwrite/warmup/preparation/history/20B/exports")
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
            source=scripts[config["arm"]];command=cli_command(programs["workload"],config);packet=run_with_input(command,programs["runner"],source,recipe["timeout_seconds"],recipe["address_space_bytes"])
            manifest["raw_records"]+=1;raw.write(json.dumps(dict(raw_sequence=manifest["raw_records"],configuration=config,**packet),sort_keys=True)+"\n");raw.flush();save()
            audit_invocation(packet,command,source);proof=audit_stdout(packet,config,binding);science=comparison(proof)
            if common is not None and science!=common:raise ValueError("TREE-degenerate copied final science/geometry differs")
            if common is None:common=science
            manifest["observations"].append(dict(configuration=config,raw_sequence=manifest["raw_records"],**proof));measurements.append(measurement_row(config,packet,proof));save();recheck();print(f"verified chain-P1-{config['arm']}",flush=True)
        raw.close();raw=None
        with output.open("x",newline="") as stream:
            writer=csv.DictWriter(stream,fieldnames=MEASUREMENT_FIELDS,delimiter="\t");writer.writeheader();writer.writerows({key:row[key] for key in MEASUREMENT_FIELDS} for row in measurements)
        manifest.update(status="complete",completed_utc=datetime.now(timezone.utc).isoformat(),raw_identity=identity(raw_path),output_identity=identity(output));save();print(f"complete: {output}");return 0
    except Exception as failure:
        if raw is not None:raw.close()
        if owned:
            manifest.update(status="failed",failure=str(failure),raw_identity=identity(raw_path));manifest_path.write_text(json.dumps(manifest,indent=2,sort_keys=True)+"\n");failure_path.write_text(json.dumps(dict(error=str(failure),traceback=traceback.format_exc()),indent=2)+"\n")
        print(f"Campaign66 failed: {failure}",file=sys.stderr);return 1


if __name__=="__main__":raise SystemExit(main())

