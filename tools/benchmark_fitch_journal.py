#!/usr/bin/env python3
"""Four paired native Fitch observations: emission (default), events or bulk leaves."""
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
from benchmark_spr import identity, run_command
ARCHIVE=Path("/home/ogi-agent/github/ogi-phylo-results")
INPUT=Path("/home/ogi-agent/github/ogi-phylo/build/workloads/campaign4/real-10k.native.pb")
INPUT_BYTES=956827
INPUT_SHA256="6a6dcf1723af523d406a11b048ecb144993e88938c1bc9d28861351483fef9a8"
SCHEMA="ogi-phylo-fitch-journal-measurement-v1"
MIB=1<<20
MASK=(1<<64)-1
CONFIGURATIONS=[dict(dataset="real10k",storage=s,workers=w) for s in ("chain","cdra") for w in (1,4)]
STRATEGIES=("two_pass","journal")
COLUMNS=("strategy","id","status","nodes","edges","leaves","active_sites","source_score","source_ua_score","score","ua_score","mutations","alleles","dp_passes","tiles","node_site_cells","edge_site_cells","leaf_lookups","workspace_bytes","payload_copied_bytes","leaf_cells","leaf_cursor_initializations","leaf_cursor_advances","leaf_cursor_entries","leaf_cursor_record_bytes","leaf_cursor_capacity","leaf_cursor_workspace_bytes","journal_limit","journal_capacity","journal_record_bytes","journal_workspace_bytes","journal_entries","journal_scattered_records","validation_score","validation_ua_score","validation_tiles","validation_node_site_cells","validation_edge_site_cells","validation_workspace_bytes","validation_leaf_cells","validation_leaf_cursor_initializations","validation_leaf_cursor_entries","candidate_cells","candidate_cursor_initializations","candidate_cursor_entries","candidate_cursor_workspace_bytes","projection_point_lookups","output_genome_entries","owned_live_bytes","owned_peak_bytes","scratch_peak_bytes","allocations","tracked_copy_bytes","discovery_ns","count_ns","emit_ns","finalize_ns","reassignment_ns","validation_semantics_ns","validation_policy_ns","validation_ns")
EXACT=("exact_pair_records_genomes","source_immutable","native_exact_verification","eight_independent_outputs","zero_owned_after_cleanup")
COMPARISONS=("emission","candidate-events","bulk-leaves")
BULK_COLUMNS=tuple(prefix+"_"+field for prefix in ("leaf","validation_leaf") for field in (
    "reference_fill_cells","reference_fill_bytes","sparse_overrides","reference_template_bytes","tile_projection_ns"))


def strategies(comparison="emission"):
    if comparison not in COMPARISONS:raise ValueError("unknown explicit comparison mode")
    return STRATEGIES if comparison=="emission" else ("stream","stream_events") if comparison=="candidate-events" else ("stream_events","stream_bulk")


def columns(comparison="emission"):
    strategies(comparison)
    return COLUMNS if comparison=="emission" else COLUMNS+("candidate_event_comparisons",)+(BULK_COLUMNS if comparison=="bulk-leaves" else ())


def native_schema(comparison="emission"):
    strategies(comparison)
    return "ogi-phylo-fitch-journal-v1" if comparison=="emission" else "ogi-phylo-fitch-"+comparison+"-v1"


def fixed_recipe(comparison="emission"):
    result=dict(children=4,source_imports=1,proof_imports=1,tree_fitch_owners=1,strategy_order=list(strategies(comparison)),
        access="stream",jobs_per_strategy=4,jobs_per_child=8,fresh_batch_controllers=2,artifacts_per_child=1,job_rows=8,
        max_journal_entries=1000000,tile_sites=16,max_active_sites=1000000,max_node_site_work=1000000000,
        source_bytes=128*MIB,proof_bytes=128*MIB,each_output_bytes=128*MIB,each_controller_bytes=32*MIB,
        experiment_limit_sum_bytes=1344*MIB,aggregate_limit_bytes=2048*MIB,timeout_seconds=300,address_space_bytes=256<<30,
        new_pb_exports=0,new_state_exports=0,warmups=0,preparation_children=0,SPR=0,sampling=0,serial_point_controls=0)
    if comparison!="emission":result.update(comparison=comparison,access=list(strategies(comparison)),emission="transition_journal")
    return result


def input_binding(path):
    path=Path(path).resolve();actual=identity(path)
    if path!=INPUT.resolve() or actual["bytes"]!=INPUT_BYTES or actual["sha256"]!=INPUT_SHA256:
        raise ValueError("frozen direct canonical real10k bytes/path/hash changed")
    return dict(source=actual,nodes=13299,edges=13298,leaves=9984,mutations=17054,alleles=17054,reference_bytes=29903,
        active_sites=7150,leaf_genome_entries=361853,endpoint_score=17054,endpoint_ua_score=35,source_is_tree=True,choice_groups=0)


def required(values,key,expected=None):
    v=values.get(key,"")
    if not isinstance(v,str) or not v.isascii() or not v.isdigit() or int(v)>MASK or (expected is not None and int(v)!=expected):
        raise ValueError(f"actual unsigned scalar absent/different {key}={v}, expected {expected}")
    return int(v)


def phase(values,key):
    v=float(values.get(key+"_seconds","nan"))
    if not math.isfinite(v) or v<0:raise ValueError("invalid actual duration "+key)
    return v


def archived(path):
    path=Path(path).resolve()
    if path==ARCHIVE.resolve() or not path.is_relative_to(ARCHIVE.resolve()):
        raise ValueError("all new bulk observations must be outside Git in ogi-phylo-results")
    return path


def read_jobs(path,comparison="emission"):
    with Path(path).open(newline="") as stream:
        reader=csv.DictReader(stream,delimiter="\t")
        if reader.fieldnames!=list(columns(comparison)):raise ValueError("job transcript columns/order differ")
        return list(reader)


def science(j):
    return {k:j[k] for k in ("id","status","nodes","edges","leaves","active_sites","source_score","source_ua_score",
        "score","ua_score","mutations","alleles","validation_score","validation_ua_score","validation_tiles",
        "validation_node_site_cells","validation_edge_site_cells","output_genome_entries")}


def audit_jobs(rows,values,binding,comparison="emission"):
    labels=strategies(comparison);fields=columns(comparison)
    if len(rows)!=8 or [(r.get("strategy"),r.get("id")) for r in rows]!=[(s,str(i)) for s in labels for i in range(4)]:
        raise ValueError("fixed strategy/job order, count or identity differs")
    jobs=[]
    for row in rows:
        if set(row)!=set(fields):raise ValueError("actual job columns differ")
        j={"strategy":row["strategy"]}
        j.update({k:required(row,k) for k in fields[1:]});jobs.append(j)
    for index,j in enumerate(jobs):
        passes=2 if comparison=="emission" and index<4 else 1
        n,e,l,s=(binding[k] for k in ("nodes","edges","leaves","active_sites"));tiles=(s+15)//16;entries=binding["leaf_genome_entries"]
        expected=dict(status=2,nodes=n,edges=e,leaves=l,active_sites=s,source_score=binding["endpoint_score"],
            source_ua_score=binding["endpoint_ua_score"],dp_passes=passes,tiles=passes*tiles,node_site_cells=passes*n*s,
            edge_site_cells=passes*e*s,leaf_lookups=passes*l*s,leaf_cells=passes*l*s,leaf_cursor_initializations=passes*l,
            leaf_cursor_entries=passes*entries,leaf_cursor_advances=passes*(entries+l),projection_point_lookups=0,
            validation_score=j["score"],validation_ua_score=j["ua_score"],validation_tiles=tiles,
            validation_node_site_cells=n*s,validation_edge_site_cells=e*s,validation_leaf_cells=l*s,
            validation_leaf_cursor_initializations=l,validation_leaf_cursor_entries=entries,
            candidate_cells=n*s,candidate_cursor_initializations=n,candidate_cursor_entries=j["output_genome_entries"])
        if any(j[k]!=v for k,v in expected.items()):
            raise ValueError("actual one/two-pass/verification/cursor work or score differs")
        if comparison!="emission" and j["candidate_event_comparisons"]!=(j["output_genome_entries"] if comparison=="bulk-leaves" or index>=4 else 0):
            raise ValueError("expected nonreference event comparisons differ; zero in old mode means unused, EOF guards excluded")
        if comparison=="bulk-leaves":
            bulk=index>=4;template=min(s,16) if bulk and l and s else 0
            for prefix in ("leaf","validation_leaf"):
                expected_bulk=dict(reference_fill_cells=l*s if bulk else 0,reference_fill_bytes=l*s if bulk else 0,
                    sparse_overrides=entries if bulk else 0,reference_template_bytes=template)
                if any(j[prefix+"_"+k]!=v for k,v in expected_bulk.items()):
                    raise ValueError("actual source reference fill/override/template payload differs")
            if j["leaf_tile_projection_ns"]>j["count_ns"]+j["emit_ns"] or j["validation_leaf_tile_projection_ns"]>j["validation_policy_ns"]:
                raise ValueError("source tile projection timer exceeds its enclosing phase")
            if j["leaf_cursor_workspace_bytes"]+j["journal_workspace_bytes"]+j["leaf_reference_template_bytes"]>j["workspace_bytes"] or (n+l)*j["leaf_cursor_record_bytes"]+j["validation_leaf_reference_template_bytes"]>j["validation_workspace_bytes"]:
                raise ValueError("actual source reference template omitted from scratch payload")
            if j["payload_copied_bytes"]!=jobs[j["id"]]["payload_copied_bytes"]:
                raise ValueError("synthesized reference fill changed copied user payload")
        if not 0<=j["ua_score"]<=j["score"]<=j["source_score"] or j["mutations"]!=j["score"] or j["alleles"]!=j["score"] or j["output_genome_entries"]<entries:
            raise ValueError("verified optimum/UA/canonical mutation/genome record differs")
        if comparison=="emission" and index<4:
            if any(j[k] for k in ("journal_limit","journal_capacity","journal_record_bytes","journal_workspace_bytes","journal_entries","journal_scattered_records")):
                raise ValueError("default two-pass allocates/uses a journal")
        elif j["journal_limit"]!=1000000 or j["journal_capacity"]!=min(j["source_score"],j["journal_limit"]) or j["journal_record_bytes"]<1 or j["journal_workspace_bytes"]!=j["journal_capacity"]*j["journal_record_bytes"] or j["journal_entries"]!=j["score"] or j["journal_scattered_records"]!=j["mutations"]:
            raise ValueError("source-witness-bounded journal capacity/entries/scatter differs")
        if j["leaf_cursor_record_bytes"]<1 or j["leaf_cursor_capacity"]<l or j["leaf_cursor_workspace_bytes"]!=j["leaf_cursor_record_bytes"]*j["leaf_cursor_capacity"]:
            raise ValueError("source-leaf cursor record/capacity/payload differs")
        if j["leaf_cursor_workspace_bytes"]+j["journal_workspace_bytes"]>j["workspace_bytes"] or j["workspace_bytes"]>j["scratch_peak_bytes"] or j["validation_workspace_bytes"]>j["scratch_peak_bytes"] or not n*j["leaf_cursor_record_bytes"]<=j["candidate_cursor_workspace_bytes"]<=j["validation_workspace_bytes"] or j["validation_workspace_bytes"]<(n+l)*j["leaf_cursor_record_bytes"]:
            raise ValueError("actual journal/cursor/query scratch omits charged payload")
        if not 0<j["owned_live_bytes"]<=j["owned_peak_bytes"]<=128*MIB or not 0<j["scratch_peak_bytes"]<=j["owned_peak_bytes"] or j["allocations"]<1 or j["tracked_copy_bytes"]<1:
            raise ValueError("actual private output current/peak/copy/allocations differs")
        if sum(j[k] for k in ("discovery_ns","count_ns","emit_ns","finalize_ns"))>j["reassignment_ns"] or j["validation_semantics_ns"]+j["validation_policy_ns"]>j["validation_ns"]:
            raise ValueError("disjoint per-query phase timings exceed their query")
        if j["reassignment_ns"]+j["validation_ns"]>required(values,j["strategy"]+"_batch_ns"):
            raise ValueError("one synchronous job exceeds its joined batch")
        if science(j)!=science(jobs[j["id"]]):
            raise ValueError("live paired scientific records differ by strategy")
    if any({k:v for k,v in science(j).items() if k!="id"}!={k:v for k,v in science(jobs[0]).items() if k!="id"} for j in jobs):
        raise ValueError("repeated source jobs have different scientific records")
    for key,column in (("outputs_current_bytes","owned_live_bytes"),("outputs_peak_sum_bytes","owned_peak_bytes"),
            ("outputs_allocations","allocations"),("outputs_tracked_copy_bytes","tracked_copy_bytes")):
        required(values,key,sum(j[column] for j in jobs))
    for mode,strategy in enumerate(labels):
        part=jobs[mode*4:mode*4+4]
        required(values,strategy+"_native_owned_live_bytes",required(values,"source_current_bytes")+sum(j["owned_live_bytes"] for j in part))
        required(values,strategy+"_native_owned_peak_upper_bound_bytes",required(values,"source_peak_bytes")+required(values,strategy+"_controller_peak_bytes")+sum(j["owned_peak_bytes"] for j in part))
        required(values,strategy+"_native_allocations",required(values,"source_allocations")+required(values,strategy+"_controller_allocations")+sum(j["allocations"] for j in part))
        required(values,strategy+"_native_tracked_copy_bytes",required(values,"source_tracked_copy_bytes")+required(values,strategy+"_controller_tracked_copy_bytes")+sum(j["tracked_copy_bytes"] for j in part))
        required(values,strategy+"_native_reserved_bytes",required(values,"source_current_bytes")+512*MIB+required(values,strategy+"_control_bytes"))
    required(values,"experiment_owned_live_bytes",required(values,"source_current_bytes")+required(values,"proof_current_bytes")+sum(j["owned_live_bytes"] for j in jobs))
    required(values,"experiment_owner_peak_upper_bound_bytes",required(values,"source_peak_bytes")+required(values,"proof_peak_bytes")+sum(j["owned_peak_bytes"] for j in jobs)+sum(required(values,s+"_controller_peak_bytes") for s in labels))
    return [{k:v for k,v in science(j).items() if k!="id"} for j in jobs[:4]]


def check_packet(packet,config,binding,comparison="emission"):
    if packet["returncode"] or packet["timed_out"]:raise RuntimeError("original paired child failed: "+packet["stderr"])
    values=packet["metrics"]
    labels=strategies(comparison)
    if values.get("schema")!=native_schema(comparison) or values.get("comparison","emission")!=comparison or values.get("storage")!=config["storage"] or any(values.get(k)!="pass" for k in EXACT):
        raise ValueError("native paired schema/storage/exact live proofs incomplete")
    for k in ("process_wall_seconds","peak_rss_kib","user_seconds","system_seconds"):
        v=float(packet["native_measurements"].get(k,"nan"))
        if not math.isfinite(v) or v<0:raise ValueError("invalid wait4 measurement")
    for key,expected in dict(workers=config["workers"],source_nodes=binding["nodes"],source_edges=binding["edges"],source_leaves=binding["leaves"],
            source_mutations=binding["mutations"],source_alleles=binding["alleles"],reference_bytes=binding["reference_bytes"],
            source_leaf_genome_entries=binding["leaf_genome_entries"],aggregate_limit_bytes=2048*MIB,experiment_limit_sum_bytes=1344*MIB).items():required(values,key,expected)
    if required(values,"source_genome_entries")<binding["leaf_genome_entries"]:raise ValueError("source genome inventory omits leaves")
    for name in ("source","proof"):
        current,peak=required(values,name+"_current_bytes"),required(values,name+"_peak_bytes")
        if not 0<current<=peak<=128*MIB or required(values,name+"_allocations")<1:raise ValueError("actual source/proof charges differ")
        required(values,name+"_tracked_copy_bytes")
    for strategy in labels:
        for key,n in dict(workers_requested=config["workers"],workers_used=config["workers"],submitted=4,succeeded=4,failed=0,cancelled=0,controller_current_bytes=0).items():required(values,strategy+"_"+key,n)
        if not 1<=required(values,strategy+"_peak_active_job_lifetimes")<=config["workers"]:raise ValueError("actual native job-lifetime overlap differs")
        if not 0<required(values,strategy+"_controller_peak_bytes")<=32*MIB or required(values,strategy+"_controller_allocations")<1:raise ValueError("fresh controller charge/cleanup differs")
        required(values,strategy+"_controller_tracked_copy_bytes")
        if required(values,strategy+"_prepare_ns")+required(values,strategy+"_batch_ns")>required(values,strategy+"_dispatch_ns"):raise ValueError("native prepare/batch exceeds dispatch")
        if not 0<required(values,strategy+"_native_reserved_bytes")<=2048*MIB or required(values,strategy+"_control_bytes")<1:raise ValueError("native phase source-current/private-LIMIT/runtime admission differs")
    if required(values,"experiment_owner_peak_upper_bound_bytes")>1344*MIB:raise ValueError("whole experiment explicit owner limits exceeded")
    required(values,"retained_output_virtual_bytes")
    elapsed=phase(values,"input")+phase(values,"proof_transcript")+phase(values,"cleanup")+sum(required(values,s+"_dispatch_ns")/1e9 for s in labels)
    if elapsed>phase(values,"paired_total")+1e-6 or phase(values,"paired_total")>float(packet["native_measurements"]["process_wall_seconds"])+1e-6:
        raise ValueError("disjoint source/dispatch/proof/cleanup attribution exceeds paired wall")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("workload","runner","output","evidence-directory"):
        parser.add_argument("--"+key,type=Path,required=True)
    parser.add_argument("--input",type=Path,default=INPUT)
    parser.add_argument("--comparison",choices=COMPARISONS,default="emission")
    parser.add_argument("--source",type=Path,default=Path(__file__).resolve().parents[1])
    parser.add_argument("--libogi-source",type=Path,default=Path("/home/ogi-agent/github/libogi"))
    parser.add_argument("--ckit-source",type=Path,default=Path("/home/ogi-agent/github/ckit"))
    args = parser.parse_args(); manifest = raw = None; owned = False
    try:
        output,directory = archived(args.output),archived(args.evidence_directory)
        manifest_path,raw_path,failure_path = (Path(str(output)+suffix) for suffix in (".manifest.json",".runs.jsonl.gz",".failure.json"))
        if any(path.exists() for path in (output,directory,manifest_path,raw_path,failure_path)):
            raise ValueError("epoch exists; retain original attempts and choose fresh paths")
        if directory == output or output.is_relative_to(directory) or directory.is_relative_to(output):
            raise ValueError("distinct output and evidence-directory paths required")
        comparison=args.comparison;labels=strategies(comparison);recipe = fixed_recipe(comparison); source = args.source.resolve()
        programs = {"workload":args.workload.resolve(),"runner":args.runner.resolve()}
        repositories = {"ogi_phylo":source,"libogi":args.libogi_source.resolve(),"ckit":args.ckit_source.resolve()}
        executables = {key:identity(path)|{"build":build_identity(path)} for key,path in programs.items()}
        sources = {key:source_identity(path) for key,path in repositories.items()}
        binding = input_binding(args.input)
        output.parent.mkdir(parents=True,exist_ok=True); directory.mkdir()
        manifest = {"schema":SCHEMA,"status":"prepared","started_utc":datetime.now(timezone.utc).isoformat(),
            "recipe":recipe,"configurations":CONFIGURATIONS,"executables":executables,"sources":sources,"input_binding":binding,
            "observations":[],"raw_records":0,"platform":platform.platform(),"cpu_affinity":sorted(os.sched_getaffinity(0)),
            "proof_policy":"one direct canonical source plus separate full-source reference; one actual-UA tree_fitch owner; four stream/two-pass then four stream/journal jobs with fresh controllers; every output exact-native-verified and full live graph/payload/weight/ordered-genome compared by pair and to control0; source science/budget/genome history preserved; all charged owners cleaned. Large controls share kernels; independent dense/canonical oracle is tiny-test scope",
            "measurement_policy":"assignment/verification per-job, native preparation/joined batch/dispatch and paired wall/RSS separate. Native phase budgets count source once plus only its four outputs/controller, excluding proof and held other-phase outputs; experiment owner-peak sum includes all budgets but is not simultaneous RSS. Job-lifetime overlap is observed, not CPU/intratree concurrency. Sequential two-pass then journal order is one observation, no statistics/timing/allocator gate",
            "scope_limits":"one no-choice canonical source repeated4, not topology enrichment; exact science versus existing two-pass control, no independently retained output decode. Actual endpoint source_score INCLUDING UA witnesses journal capacity, not mutation/allele record count. Journal generation cap does not weaken exact verification. No SPR/sampling/point controls/history/PB/state/warmups",
            "failure_policy":"original raw child retained/flushed before validation, stop and preserve original failure/partial TSVs, never overwrite/retry/redraw; explicitly fresh paths for authorized later attempts"}
        if comparison=="candidate-events":manifest.update(schema="ogi-phylo-fitch-candidate-events-measurement-v1",comparison=comparison,
            proof_policy="one direct canonical source plus separate full-source reference; one actual-UA tree_fitch owner; four journal/stream then four journal/stream_events jobs with fresh controllers; every output exact-native-verified and full live graph/payload/weight/ordered-genome compared by pair and to control0; source science/budget/genome history preserved; all charged owners cleaned. Large controls share kernels; independent dense/canonical oracle is tiny-test scope",
            measurement_policy="assignment/verification per-job, native preparation/joined batch/dispatch and paired wall/RSS separate. Both policies retain identical one-pass generation, logical DP cells and cursor work; candidate event comparisons count expected nonreference checks, exclude EOF guards; old stream zero is UNUSED, not no verification. Native phase budgets omit proof/held other-phase outputs; experiment owner-peak sum is not simultaneous RSS. Overlap is job lifetime, not CPU/intratree concurrency. Sequential policy order is one observation, no statistics/timing/allocator gate",
            scope_limits="one no-choice canonical source repeated4, not topology enrichment; science versus stream exact verifier and full live outputs, no independently retained output decode. Both modes use witness-bounded transition journal and full DP. Only candidate checks become sparse, not DP/genome-trie work or overall speed. No SPR/sampling/point controls/history/PB/state/warmups")
        elif comparison=="bulk-leaves":manifest.update(schema="ogi-phylo-fitch-bulk-leaves-measurement-v1",comparison=comparison,
            proof_policy="one direct canonical source plus separate full-source reference; one actual-UA tree_fitch owner; four journal/stream_events then four journal/stream_bulk jobs with fresh controllers; all outputs exact-native-verified and full live graph/payload/weight/ordered-genome compared by pair and control0; source science/budget/genome history preserved and all charged owners cleaned. Large controls share kernels; independent dense/canonical oracle is tiny-test scope",
            measurement_policy="per-job assignment/verification, native preparation/joined batch/dispatch and paired wall/RSS separate. Source tile timers measure existing scalar-events AND bulk helper work within enclosing phases, may be zero, are not disjoint from those phases. Bulk reference fills count synthesized mask cells/bytes, not copied user payload or hardware traffic; actual template payload/allocations/peaks may differ. Logical DP/cursor/candidate-event work is unchanged. Native phase budgets omit proof/held other-phase outputs; experiment owner-peak sum is not simultaneous RSS. Sequential policy order is one observation, no statistics/timing/allocator gate",
            scope_limits="one no-choice canonical source repeated4, not topology enrichment; full live science comparison, not independently retained output decode. Both policies retain one-pass witness-bounded journal generation, full DP and event-exact verifier. Only source-leaf tile projection changes, with a private effective-width reference-mask template; no matrix/cache/source writes. Fill work is not fewer logical cells or a DP-speed claim. No SPR/sampling/point/history/PB/state/warmups")
        with manifest_path.open("x") as stream:
            stream.write(json.dumps(manifest,indent=2,sort_keys=True)+"\n")
        owned = True; raw = gzip.open(raw_path,"xt",encoding="utf-8")

        def save():
            manifest_path.write_text(json.dumps(manifest,indent=2,sort_keys=True)+"\n")

        def recheck():
            for key,path in programs.items():
                if identity(path)|{"build":build_identity(path)} != executables[key]:
                    raise ValueError("frozen executable/build changed")
            for key,path in repositories.items():
                now = source_identity(path)
                if any(now[field] != sources[key][field] for field in ("commit","source_sha256")):
                    raise ValueError("frozen source code changed")
            if input_binding(args.input) != binding:
                raise ValueError("frozen direct input bytes/identity changed")

        reference = None; rows = []; manifest["status"] = "running"; save()
        for config in CONFIGURATIONS:
            prefix = directory/f"real10k-{config['storage']}-workers-{config['workers']}"
            command = [str(programs["workload"]),"--input",binding["source"]["path"],"--storage",config["storage"],
                "--workers",str(config["workers"]),"--export-prefix",str(prefix)]
            if comparison!="emission":command += ["--comparison",comparison]
            packet = run_command(command,programs["runner"],recipe["timeout_seconds"],recipe["address_space_bytes"])
            manifest["raw_records"] += 1
            raw.write(json.dumps({"raw_sequence":manifest["raw_records"],"configuration":config,**packet},sort_keys=True)+"\n"); raw.flush(); save()
            check_packet(packet,config,binding,comparison)
            artifact=identity(Path(str(prefix)+".jobs.tsv"));science_rows=audit_jobs(read_jobs(artifact["path"],comparison),packet["metrics"],binding,comparison)
            if reference is not None and science_rows != reference:
                raise ValueError("actual reported scientific records/work differ across backings/worker counts")
            reference = science_rows
            manifest["observations"].append({"configuration":config,"raw_sequence":manifest["raw_records"],"science":science_rows,"artifact":artifact})
            rows.append(config|packet["metrics"]|packet["native_measurements"]); save()
            times=" ".join(f"{s}={int(packet['metrics'][s+'_batch_ns'])/1e9:.6f}s" for s in labels)
            print(f"verified {config['storage']}-P{config['workers']}: {times}",flush=True)
            recheck()
        raw.close(); raw = None
        fields=("dataset","storage","workers")+tuple(s+"_"+suffix for suffix in ("batch_ns","dispatch_ns","peak_active_job_lifetimes","controller_peak_bytes") for s in labels)+(
            "input_seconds","proof_transcript_seconds","cleanup_seconds","paired_total_seconds","process_wall_seconds","peak_rss_kib",
            "experiment_limit_sum_bytes","aggregate_limit_bytes","experiment_owned_live_bytes","experiment_owner_peak_upper_bound_bytes",
            "outputs_current_bytes","outputs_peak_sum_bytes","outputs_allocations","outputs_tracked_copy_bytes","retained_output_virtual_bytes")
        with output.open("x",newline="") as stream:
            writer = csv.DictWriter(stream,fieldnames=fields,delimiter="\t"); writer.writeheader()
            for row in rows:
                writer.writerow({key:row[key] for key in fields})
        manifest.update(status="complete",completed_utc=datetime.now(timezone.utc).isoformat(),raw_identity=identity(raw_path),output_identity=identity(output)); save()
        print(f"complete: {output}"); return 0
    except Exception as failure:
        if raw is not None:
            raw.close()
        if owned:
            manifest.update(status="failed",failure=str(failure),failed_utc=datetime.now(timezone.utc).isoformat())
            manifest_path.write_text(json.dumps(manifest,indent=2,sort_keys=True)+"\n")
            failure_path.write_text(json.dumps({"error":str(failure),"traceback":traceback.format_exc()},indent=2)+"\n")
        print(f"Campaign{ {'emission':44,'candidate-events':45,'bulk-leaves':46}[args.comparison]} failed: {failure}",file=sys.stderr); return 1


if __name__ == "__main__":
    raise SystemExit(main())
