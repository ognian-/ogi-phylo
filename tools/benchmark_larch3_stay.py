#!/usr/bin/env python3
"""Campaign50: actual CLI setup-to-stdin handoff, paired with old literal input.

Complete projected PB bytes are the large control, not independent biology or
archival cached-genome equality. Tiny choice-rich scientific tests are separate.
"""
import argparse
import csv
from datetime import datetime, timezone
import gzip
import hashlib
import json
import math
import os
from pathlib import Path
import platform
import resource
import signal
import subprocess
import tempfile
import time
import traceback
import sys
from benchmark_loaders import build_identity, source_identity
from benchmark_larch3_sample_batch import INPUT, SUMMARY_FIELDS, JOB_FIELDS, archived, input_binding, required
from benchmark_spr import files_equal, identity

MIB=1<<20
SCHEMA="ogi-phylo-larch3-stay-measurement-v1"
MODES=("literal","stay")
CONFIGURATIONS=[dict(storage=s,workers=w) for s in ("chain","cdra") for w in (1,4)]
ARTIFACTS=("source-before","source-after","sample-12","sample-13","sample-14","sample-15")
OBJECT_FIELDS=("graphs","has_run","main_owned_bytes","main_reserved_bytes","private_owned_bytes","private_reserved_bytes","run_owned_bytes","run_reserved_bytes","owned_bytes","reserved_bytes","aggregate_limit_bytes","loads","inspections")
SAVE_FIELDS=("nodes","edges","mutations","alleles","encoded_bytes","bytes_written","write_calls","buffer_bytes","scratch_charge_bytes","allocations","tracked_copy_bytes","total_ns")
SCIENCE_FIELDS=("selected_nodes","selected_edges","selected_mutations","selected_alleles","clades","choice_groups","rng_draws","source_edges_examined","selection_signature","validation_nodes","validation_edges","validation_clades","validation_leaves")


def fixed_recipe():
    return dict(children=8,configurations=4,mode_order=list(MODES),resident_loads=1,seed=1979,start=12,count=4,
        logical_ids=[12,13,14,15],workspace_effects=18,stdin_effects_after_setup=17,setup_effects=1,
        objects_graph_counts=[1,4,0],objects_load_counts=[1,1,1],objects_inspection_counts=[0,1,1],
        pb_exports_per_child=6,pb_exports=48,setup_files=1,extra_stdin_files=0,warmups=0,retries=0,
        preparation_children=0,history_walks=0,runs_20B=0,Fitch=0,SPR=0,
        main_bytes=512*MIB,parser_bytes=16*MIB,controller_bytes=32*MIB,output_bytes=128*MIB,aggregate_bytes=2048*MIB,
        sampling_outer_reservation_bytes=1056*MIB,retained_reservation_bytes=1024*MIB,writer_limit_bytes=128<<10,
        timeout_seconds=300,address_space_bytes=256<<30)


def quoted(path):
    text=str(path)
    if not text or len(text.encode())>4095 or any(c in text for c in ("\0","\n","\r")):
        raise ValueError("unsupported bounded recipe path")
    return '"'+text.replace("\\","\\\\").replace('"','\\"')+'"'


def setup_source(path):
    return "const data="+quoted(path)+";\nconst input=data;\nload(source,input);\n"


def stdin_source(mode,path,prefix):
    if mode not in MODES:raise ValueError("unknown fixed workflow mode")
    lines=[] if mode=="stay" else ["load(source,"+quoted(path)+");"]
    lines += ["objects;","stats(source);","save(source,"+quoted(str(prefix)+".source-before.pb")+");",
        "sample_batch(out,source,1979,12,4);","save(source,"+quoted(str(prefix)+".source-after.pb")+");",
        "drop(source);","objects;"]
    lines += [f"save(out_{i},"+quoted(str(prefix)+f".sample-{12+i}.pb")+");" for i in range(4)]
    lines += [f"drop(out_{i});" for i in range(4)]
    return "\n".join(lines+["objects;","quit;"])+"\n"


def cli_command(workload,config,mode,setup):
    recipe=fixed_recipe();command=[str(workload),"--storage",config["storage"],"--workers",str(config["workers"])]
    for flag,key in (("memory-bytes","main_bytes"),("parser-bytes","parser_bytes"),("controller-bytes","controller_bytes"),
            ("output-bytes","output_bytes"),("aggregate-bytes","aggregate_bytes")):
        command += ["--"+flag,str(recipe[key])]
    if mode=="stay":command += ["--script",str(setup),"--script-mode","submission","--stay"]
    elif mode!="literal":raise ValueError("unknown fixed CLI mode")
    return command


def run_with_input(command,runner,source,timeout,address_space):
    """One runner-owned child; explicit pipe input, original failures retained."""
    def cap():resource.setrlimit(resource.RLIMIT_AS,(address_space,address_space))
    start=time.monotonic();record=dict(command=command,stdin=source,stdin_sha256=hashlib.sha256(source.encode()).hexdigest())
    with tempfile.TemporaryFile(mode="w+t") as measurements:
        try:
            child=subprocess.Popen([str(runner),"--metrics-fd",str(measurements.fileno()),*command],stdin=subprocess.PIPE,
                stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True,pass_fds=(measurements.fileno(),),start_new_session=True,preexec_fn=cap)
        except OSError as failure:
            return record|dict(returncode=127,timed_out=False,stdout="",stderr=str(failure),native_measurements={},startup_error=True,driver_seconds=time.monotonic()-start)
        timed_out=False
        try:stdout,stderr=child.communicate(input=source,timeout=timeout)
        except subprocess.TimeoutExpired:
            timed_out=True;os.killpg(child.pid,signal.SIGTERM)
            try:stdout,stderr=child.communicate(timeout=5)
            except subprocess.TimeoutExpired:
                os.killpg(child.pid,signal.SIGKILL);stdout,stderr=child.communicate()
        measurements.seek(0);native=dict(line.rstrip("\n").split("\t",1) for line in measurements if "\t" in line)
    return record|dict(returncode=child.returncode,timed_out=timed_out,stdout=stdout,stderr=stderr,
        native_measurements=native,driver_seconds=time.monotonic()-start)


def response(line):
    parts=line.split()
    if not parts:raise ValueError("empty CLI response")
    kind=parts.pop(0);name=None
    if kind!="objects":
        if not parts:raise ValueError("missing CLI response name")
        name=parts.pop(0)
    fields={}
    for item in parts:
        key,separator,value=item.partition("=")
        if not separator or not key or not value or key in fields:raise ValueError("malformed/duplicate response field")
        fields[key]=value
    return kind,name,fields


def schema(row,keys,text=()):
    if set(row)!=set(keys):raise ValueError("fixed CLI response schema differs")
    for key in keys:
        if key not in text:required(row,key)


def handle(text):
    parts=text.split(":")
    if len(parts)!=2:raise ValueError("malformed object handle")
    values={str(i):v for i,v in enumerate(parts)}
    return tuple(required(values,str(i)) for i in range(2))


def audit_invocation(packet,command,source):
    if packet["command"]!=command or packet["stdin"]!=source or packet["stdin_sha256"]!=hashlib.sha256(source.encode()).hexdigest():
        raise ValueError("actual CLI argv/stdin differs from frozen request")


def audit_stdout(packet,config,binding):
    if packet["returncode"] or packet["timed_out"]:raise RuntimeError("original CLI child failed: "+packet["stderr"])
    if packet["stderr"]:raise ValueError("successful CLI emitted diagnostics")
    for key in ("process_wall_seconds","peak_rss_kib","user_seconds","system_seconds"):
        n=float(packet["native_measurements"].get(key,"nan"))
        if not math.isfinite(n) or n<0:raise ValueError("missing/nonfinite wait4 observation")
    rows=[response(line) for line in packet["stdout"].splitlines()];at=0
    def take(kind,name=None):
        nonlocal at
        if at==len(rows) or rows[at][:2]!=(kind,name):raise ValueError(f"unexpected/missing actual CLI response {kind} {name}")
        fields=rows[at][2];at+=1;return fields
    def inventory(names,inspections):
        row=take("objects");schema(row,OBJECT_FIELDS)
        private=sum(name!="source" for name in names)
        for key,n in dict(graphs=len(names),has_run=0,main_reserved_bytes=512*MIB,private_reserved_bytes=private*128*MIB,
                run_owned_bytes=0,run_reserved_bytes=0,reserved_bytes=(512+128*private)*MIB,
                aggregate_limit_bytes=2048*MIB,loads=1,inspections=inspections).items():required(row,key,n)
        main,owned=required(row,"main_owned_bytes"),required(row,"private_owned_bytes")
        required(row,"owned_bytes",main+owned)
        if main>512*MIB or owned>private*128*MIB or (private==0 and owned):raise ValueError("actual main/private reservation accounting differs")
        objects=[]
        for name in names:
            graph=take("object",name);is_private=name!="source"
            keys=("handle","kind","nodes","edges","mutations","load","budget")+(("private_owned_bytes","private_reserved_bytes") if is_private else ())
            schema(graph,keys,("handle","kind","budget"));expected=(0,1) if not is_private else (int(name[-1])+1,1)
            if handle(graph["handle"])!=expected or graph["kind"]!=("sampled_tree" if is_private else "loaded_dag") or graph["budget"]!=("private" if is_private else "main"):
                raise ValueError("retained object name/handle/kind/owner differs")
            for key,n in dict(nodes=binding["nodes"],edges=binding["edges"],mutations=binding["mutations"],load=0 if is_private else 1).items():required(graph,key,n)
            if is_private and not 0<required(graph,"private_owned_bytes")<=required(graph,"private_reserved_bytes",128*MIB):raise ValueError("invalid private sample owner")
            objects.append(graph)
        if sum(int(g["private_owned_bytes"]) for g in objects if g["budget"]=="private")!=owned:raise ValueError("unique private owners do not sum")
        return row,objects
    def saved(name):
        row=take("saved",name);schema(row,("handle",)+SAVE_FIELDS,("handle",))
        if handle(row["handle"])!=((0,1) if name=="source" else (int(name[-1])+1,1)):raise ValueError("saved graph handle differs")
        for key,n in dict(nodes=binding["nodes"],edges=binding["edges"],mutations=binding["mutations"],alleles=binding["source_alleles"],buffer_bytes=65536).items():required(row,key,n)
        if not required(row,"encoded_bytes")==required(row,"bytes_written") or not required(row,"write_calls") or not 65536<=required(row,"scratch_charge_bytes")<=128<<10 or not required(row,"allocations"):
            raise ValueError("actual writer bytes/work/scratch differs")
        return row
    loaded=take("loaded","source");schema(loaded,("handle","loads"),("handle",));required(loaded,"loads",1)
    if handle(loaded["handle"])!=(0,1):raise ValueError("unexpected loaded source handle")
    first,_=inventory(["source"],0)
    stats=take("stats","source");schema(stats,("handle","nodes","edges","mutations","workspace_owned_bytes","load","kind","reserved_bytes"),("handle",))
    if stats["handle"]!=loaded["handle"]:raise ValueError("setup graph did not survive to stdin stats")
    for key,n in dict(nodes=binding["nodes"],edges=binding["edges"],mutations=binding["mutations"],load=1,kind=0,reserved_bytes=512*MIB).items():required(stats,key,n)
    required(stats,"workspace_owned_bytes",int(first["owned_bytes"]))
    saves=[saved("source")];batch=take("sample_batch","out");schema(batch,("source",)+SUMMARY_FIELDS,("source",))
    if batch["source"]!=loaded["handle"]:raise ValueError("sample batch did not use retained source")
    for key,n in dict(seed=1979,start=12,count=4,published=4,reserved_bytes=1056*MIB,source_prepared=1,cancelled=0,
            workers_requested=config["workers"],workers_used=config["workers"],submitted=4,succeeded=4,failed=0,cancelled_jobs=0,
            controller_limit_bytes=32*MIB,controller_current_bytes=0).items():required(batch,key,n)
    if not 0<required(batch,"controller_peak_bytes")<=32*MIB or sum(required(batch,k) for k in ("source_prepare_ns","batch_prepare_ns","batch_ns"))>required(batch,"total_ns"):
        raise ValueError("actual source/runtime/batch controller scope differs")
    if not 512*MIB<required(batch,"native_aggregate_reserved_bytes")<=1056*MIB or required(batch,"native_owned_live_bytes")>required(batch,"native_owned_peak_upper_bound_bytes") or required(batch,"native_owned_peak_upper_bound_bytes")>1056*MIB:
        raise ValueError("actual native reservation/current/owner-peak bounds differ")
    jobs=[]
    for i in range(4):
        job=take("sample_job",f"out_{i}");schema(job,("id","handle")+JOB_FIELDS,("handle",))
        if handle(job["handle"])!=(i+1,1):raise ValueError("sample outputs alias/change slots")
        for key,n in dict(id=12+i,status=2,problem=0,problem_offset=0,selected_nodes=binding["nodes"],selected_edges=binding["edges"],
                selected_mutations=binding["mutations"],selected_alleles=binding["source_alleles"],clades=binding["edges"],choice_groups=0,rng_draws=0,
                source_edges_examined=binding["edges"],validation_nodes=binding["nodes"],validation_edges=binding["edges"],validation_clades=binding["edges"],
                validation_leaves=binding["leaves"],output_limit_bytes=128*MIB).items():required(job,key,n)
        if not 0<required(job,"output_current_bytes")<=required(job,"output_peak_bytes")<=128*MIB or required(job,"output_scratch_peak_bytes")>required(job,"output_peak_bytes") or required(job,"payload_copied_bytes")>required(job,"output_tracked_copy_bytes"):
            raise ValueError("invalid actual sample budget/work")
        if any(required(job,k)<1 for k in ("workspace_bytes","payload_copied_bytes","output_allocations","output_scratch_peak_bytes")) or required(job,"workspace_bytes")>required(job,"output_peak_bytes"):
            raise ValueError("actual sampled work omits positive charged scratch/payload")
        if sum(required(job,k) for k in ("plan_ns","emit_ns","genome_ns","finalize_ns"))>required(job,"sampling_ns") or required(job,"semantics_ns")+required(job,"embedding_ns")>required(job,"validation_ns") or required(job,"sampling_ns")+required(job,"validation_ns")>required(batch,"batch_ns"):
            raise ValueError("actual query timings exceed their enclosing phase")
        jobs.append(job)
    saves.append(saved("source"));dropped=take("dropped","source")
    schema(dropped,("handle","retained_graphs","loads","workspace_owned_bytes","reserved_bytes"),("handle",))
    if dropped["handle"]!=loaded["handle"]:raise ValueError("different source dropped")
    required(dropped,"retained_graphs",4);required(dropped,"loads",1);required(dropped,"reserved_bytes",1024*MIB)
    retained,objects=inventory([f"out_{i}" for i in range(4)],1)
    required(dropped,"workspace_owned_bytes",int(retained["owned_bytes"]))
    for job,graph in zip(jobs,objects):required(job,"output_current_bytes",int(graph["private_owned_bytes"]))
    saves.extend(saved(f"out_{i}") for i in range(4))
    for i in range(4):
        row=take("dropped",f"out_{i}");schema(row,("handle","retained_graphs","loads","workspace_owned_bytes","reserved_bytes"),("handle",))
        if row["handle"]!=jobs[i]["handle"]:raise ValueError("different sampled output dropped")
        required(row,"retained_graphs",3-i);required(row,"loads",1);required(row,"reserved_bytes",(512+128*(3-i))*MIB)
        if required(row,"workspace_owned_bytes")>required(row,"reserved_bytes"):raise ValueError("drop ownership exceeds reservation")
    final,_=inventory([],1)
    required(row,"workspace_owned_bytes",int(final["owned_bytes"]))
    if at!=len(rows):raise ValueError("extra CLI output/prompt/operation")
    science=[{key:job[key] for key in SCIENCE_FIELDS} for job in jobs]
    if any(j!=science[0] for j in science):raise ValueError("no-choice samples have different scientific records")
    return dict(science=science,batch=batch,saves=saves,inventories=[first,retained,final],load_count=1,final_graphs=0,
        final_private_bytes=0,source_handle=loaded["handle"],job_ids=[j["id"] for j in jobs])


def audit_artifacts(prefix,saves):
    artifacts={key:identity(Path(str(prefix)+"."+key+".pb")) for key in ARTIFACTS}
    for key,row in zip(ARTIFACTS,saves):
        if artifacts[key]["bytes"]!=int(row["bytes_written"]):raise ValueError("saved response differs from actual PB size")
    if not files_equal(Path(artifacts["source-before"]["path"]),Path(artifacts["source-after"]["path"])):raise ValueError("actual projected source changed after sampling")
    if any(not files_equal(Path(artifacts["sample-12"]["path"]),Path(artifacts[key]["path"])) for key in ARTIFACTS[2:]):raise ValueError("no-choice sample PBs differ")
    return artifacts


def compare_artifacts(reference,actual):
    for key in ARTIFACTS:
        if not files_equal(Path(reference[key]["path"]),Path(actual[key]["path"])):raise ValueError("complete projected PB differs from matched/cross-configuration control: "+key)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    for key in ("workload","runner","output","evidence-directory"):parser.add_argument("--"+key,type=Path,required=True)
    parser.add_argument("--input",type=Path,default=INPUT)
    parser.add_argument("--source",type=Path,default=Path(__file__).resolve().parents[1])
    parser.add_argument("--libogi-source",type=Path,default=Path("/home/ogi-agent/github/libogi"))
    parser.add_argument("--ckit-source",type=Path,default=Path("/home/ogi-agent/github/ckit"))
    args=parser.parse_args();manifest=raw=None;owned=False
    try:
        output,directory=archived(args.output),archived(args.evidence_directory)
        manifest_path,raw_path,failure_path=(Path(str(output)+suffix) for suffix in (".manifest.json",".runs.jsonl.gz",".failure.json"))
        if any(p.exists() for p in (output,directory,manifest_path,raw_path,failure_path)):raise ValueError("epoch exists; preserve original attempts and choose fresh paths")
        if output==directory or output.is_relative_to(directory) or directory.is_relative_to(output):raise ValueError("distinct output/evidence paths required")
        programs={"workload":args.workload.resolve(),"runner":args.runner.resolve()}
        executables={k:identity(p)|{"build":build_identity(p)} for k,p in programs.items()}
        repositories={"ogi_phylo":args.source.resolve(),"libogi":args.libogi_source.resolve(),"ckit":args.ckit_source.resolve()}
        sources={k:source_identity(p) for k,p in repositories.items()};binding=input_binding(args.input);recipe=fixed_recipe()
        output.parent.mkdir(parents=True,exist_ok=True);directory.mkdir();setup=directory/"setup.l3"
        with setup.open("x") as stream:stream.write(setup_source(binding["source"]["path"]))
        setup_identity=identity(setup)
        manifest=dict(schema=SCHEMA,status="prepared",started_utc=datetime.now(timezone.utc).isoformat(),recipe=recipe,
            configurations=CONFIGURATIONS,executables=executables,sources=sources,input_binding=binding,setup_identity=setup_identity,
            observations=[],raw_records=0,platform=platform.platform(),cpu_affinity=sorted(os.sched_getaffinity(0)),
            proof_policy="eight original actual CLI children, literal stdin then setup-file --stay per configuration; one retained load/name/handle, four verified independent samples, source drop before sample saves, all drops and exit0 cleanup guard. Complete projected source-before/source-after and all four sample PB bytes compare matched/cross configurations; not hashes-only proof or independent biology/cached-genome archive. Tiny diverse scientific controls remain separate",
            measurement_policy="one process observation per mode/configuration, whole actual CLI wall/maxRSS includes setup/startup/handoff/sampling/saves/drops/cleanup, not isolated phase/scaling/allocator gate. Prepared pool workers are not observed overlap/CPU. Main shared budget includes frontend implementation; ckit parser arena/RSS and graph LIMIT/owner-current/reservation/VA are distinct. Final objects0 may retain main descriptors; CLI exit0 checks shared budget zero AFTER destruction",
            failure_policy="flush original stdin/stdout/stderr/argv/wait4 packet before checking; preserve original failures/partial files with no retry/redraw/overwrite; all bulk outside Git")
        with manifest_path.open("x") as stream:stream.write(json.dumps(manifest,indent=2,sort_keys=True)+"\n")
        owned=True;raw=gzip.open(raw_path,"xt",encoding="utf-8")
        def save():manifest_path.write_text(json.dumps(manifest,indent=2,sort_keys=True)+"\n")
        def recheck():
            if identity(setup)!=setup_identity or input_binding(args.input)!=binding:raise ValueError("frozen setup/input bytes changed")
            for k,p in programs.items():
                if identity(p)|{"build":build_identity(p)}!=executables[k]:raise ValueError("frozen executable/build changed")
            for k,p in repositories.items():
                now=source_identity(p)
                if any(now[f]!=sources[k][f] for f in ("commit","source_sha256")):raise ValueError("frozen source code changed")
        reference=reference_science=None;rows=[];manifest["status"]="running";save()
        for config in CONFIGURATIONS:
            paired=None
            for mode in MODES:
                prefix=directory/f"{config['storage']}-P{config['workers']}-{mode}"
                source=stdin_source(mode,binding["source"]["path"],prefix)
                command=cli_command(programs["workload"],config,mode,setup)
                packet=run_with_input(command,programs["runner"],source,recipe["timeout_seconds"],recipe["address_space_bytes"])
                manifest["raw_records"]+=1
                raw.write(json.dumps(dict(raw_sequence=manifest["raw_records"],configuration=config,mode=mode,**packet),sort_keys=True)+"\n");raw.flush();save()
                audit_invocation(packet,command,source)
                proof=audit_stdout(packet,config,binding);artifacts=audit_artifacts(prefix,proof["saves"])
                if paired is not None:compare_artifacts(paired,artifacts)
                if reference is not None:compare_artifacts(reference,artifacts)
                if reference_science is not None and proof["science"]!=reference_science:raise ValueError("reported scientific work differs across CLI controls")
                if reference is None:reference=artifacts;reference_science=proof["science"]
                paired=artifacts
                manifest["observations"].append(dict(configuration=config,mode=mode,raw_sequence=manifest["raw_records"],artifacts=artifacts,
                    science=proof["science"],inventories=proof["inventories"],source_handle=proof["source_handle"],job_ids=proof["job_ids"],load_count=1,final_graphs=0))
                rows.append(config|dict(mode=mode,**packet["native_measurements"],batch_ns=proof["batch"]["batch_ns"],source_prepare_ns=proof["batch"]["source_prepare_ns"],
                    native_reserved_bytes=proof["batch"]["native_aggregate_reserved_bytes"],private_output_bytes=proof["inventories"][1]["private_owned_bytes"],
                    retained_owned_bytes=proof["inventories"][1]["owned_bytes"],final_main_bytes=proof["inventories"][2]["main_owned_bytes"],pb_bytes=sum(a["bytes"] for a in artifacts.values())))
                save();recheck();print(f"verified {config['storage']}-P{config['workers']}-{mode}",flush=True)
        raw.close();raw=None
        fields=("storage","workers","mode","process_wall_seconds","peak_rss_kib","user_seconds","system_seconds","batch_ns","source_prepare_ns","native_reserved_bytes","private_output_bytes","retained_owned_bytes","final_main_bytes","pb_bytes")
        with output.open("x",newline="") as stream:
            writer=csv.DictWriter(stream,fieldnames=fields,delimiter="\t");writer.writeheader();writer.writerows({k:row[k] for k in fields} for row in rows)
        manifest.update(status="complete",completed_utc=datetime.now(timezone.utc).isoformat(),raw_identity=identity(raw_path),output_identity=identity(output));save()
        print(f"complete: {output}");return 0
    except Exception as failure:
        if raw is not None:raw.close()
        if owned:
            manifest.update(status="failed",failure=str(failure));manifest_path.write_text(json.dumps(manifest,indent=2,sort_keys=True)+"\n")
            failure_path.write_text(json.dumps(dict(error=str(failure),traceback=traceback.format_exc()),indent=2)+"\n")
        print(f"Campaign50 failed: {failure}",file=sys.stderr);return 1


if __name__=="__main__":raise SystemExit(main())
