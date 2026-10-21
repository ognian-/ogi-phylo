"""Pure App71 synthetic protocol controls, independent of native executions."""
import copy
import gzip
import hashlib
import json
from pathlib import Path
import struct
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools"))
import benchmark_larch3_spr_min_best as campaign


def line(tag,name=None,**fields):
    return " ".join([tag]+([name] if name is not None else [])+[key+"="+str(value) for key,value in fields.items()])


def wire_fields(data):
    # Independent read-only protobuf decoder for the literal fixture's wire
    # types; no production loader, mutation projector or tree selector called.
    def unsigned(at):
        value=0;shift=0
        while True:
            byte=data[at];at+=1;value|=(byte&127)<<shift
            if byte<128:return value,at
            shift+=7
            if shift>=70:raise ValueError("invalid fixture varint")
    at=0;rows=[]
    while at<len(data):
        tag,at=unsigned(at);field,kind=tag>>3,tag&7
        if kind==0:value,at=unsigned(at)
        elif kind==2:
            size,at=unsigned(at);value=data[at:at+size];at+=size
        elif kind==5:value=data[at:at+4];at+=4
        else:raise ValueError("unexpected fixture wire type")
        if at>len(data):raise ValueError("truncated fixture")
        rows.append((field,kind,value))
    return rows


def literal_wire():
    top=wire_fields(campaign.fixture_bytes());reference=[v for f,k,v in top if f==4];nodes={};edges=[]
    for field,_,message in top:
        if field==2:
            fields=wire_fields(message);node=next(v for f,k,v in fields if f==1);names=[v for f,k,v in fields if f==2]
            nodes[node]=names
        elif field==1:
            fields=wire_fields(message);integers={f:v for f,k,v in fields if k==0};mutations=[]
            for f,k,v in fields:
                if f==5:
                    change=wire_fields(v);mutations.append((next(x for a,b,x in change if a==1),next(x for a,b,x in change if a==2),next(x for a,b,x in change if a==3)))
            weights=[struct.unpack("<f",v)[0] for f,k,v in fields if f==6]
            edges.append((integers[2],integers[4],integers[3],weights,mutations))
    return reference,nodes,edges


def packet(config=None):
    config=config or campaign.CONFIGURATIONS[0];workers=config["workers"];M=campaign.MIB;records=[];live=["source"]
    def emit(tag,name=None,**fields):records.append(line(tag,name,**fields))
    def charge(prefix,limit,current=0,peak=500000):
        return {prefix+"_"+key:value for key,value in dict(limit_bytes=limit*M,current_bytes=current,peak_bytes=peak,scratch_peak_bytes=peak//2,allocations=5,tracked_copy_bytes=1000).items()}
    def main_current():return (10020 if "source" in live else 192)+4320*sum(name!="source" for name in live)
    defs=dict(source=dict(handle="0:1",kind="loaded_dag",nodes=7,edges=8,mutations=4,load=1,budget="main"))
    def current():return main_current()+sum(defs[name].get("private_owned_bytes",0) for name in live)
    def reserved():return (512+128*sum(name!="source" for name in live))*M
    def objects():
        emit("objects",graphs=len(live),has_run=0,loads=1,inspections=0,main_owned_bytes=main_current(),main_reserved_bytes=512*M,private_owned_bytes=current()-main_current(),private_reserved_bytes=128*M*sum(name!="source" for name in live),run_owned_bytes=0,run_reserved_bytes=0,owned_bytes=current(),reserved_bytes=reserved(),aggregate_limit_bytes=2048*M)
        for name in sorted(live,key=lambda name:campaign.handle(defs[name]["handle"])[0]):emit("object",name,**defs[name])
    def drop(name):
        live.remove(name);emit("dropped",name,handle=defs[name]["handle"],retained_graphs=len(live),loads=1,workspace_owned_bytes=current(),reserved_bytes=reserved())
    emit("loaded","source",handle="0:1",loads=1);objects()
    control=100000 if workers==1 else 300000
    summary={key:0 for key in campaign.SUMMARY_FIELDS}
    summary.update(start=12,count=3,radius=2,pair_cap=8,published=3,reserved_bytes=1312*M,runtime_workers_requested=workers,runtime_workers_prepared=workers,runtime_prepare_ns=100,prepare_ns=5000,total_ns=40000,
        source_slot=0,source_generation=1,sample_seed=1979,source_prepare_ns=1000,sampling_ns=2000,sampling_workers_requested=workers,sampling_workers_used=workers,sampling_submitted=3,sampling_succeeded=3,sampling_reserved_bytes=10020+control+72+3*128*M,sampling_owned_live_bytes=10020+control+72+1536,sampling_owned_peak_upper_bound_bytes=1000000,sampling_scratch_peak_upper_bound_bytes=1000000,sampling_allocations=30,sampling_tracked_copy_bytes=0,sampling_planned_bytes=1000,sampling_runtime_reserved_bytes=1000,sampling_metadata_bytes=1000,sampling_prepare_ns=100,sampling_batch_ns=1500,
        native_source_current_bytes=10020,native_controller_current_bytes=control+72,search_source_current_bytes=20000,search_controller_current_bytes=control,publication_source_current_bytes=30000,publication_controller_current_bytes=control,
        minimum_attempted=1,minimum_prepared=1,minimum_source_nodes=7,minimum_source_edges=8,minimum_mutations=2,minimum_dp_nodes=7,minimum_dp_edges=8,minimum_dp_clades=7,minimum_payload_bytes=56,minimum_validation_ns=100,minimum_dp_ns=100,minimum_total_ns=300,minimum_budget_current_bytes=4000,minimum_budget_peak_bytes=10000)
    summary.update(charge("controller",32))
    for key in ("queue_bytes","stack_bytes","frame_bytes","scope_bytes","control_bytes","planned_bytes","reserved_bytes","metadata_bytes"):summary["runtime_"+key]=1000
    for phase,source,ns in (("search",20000,10000),("publication",30000,15000)):
        summary.update({phase+"_"+key:value for key,value in dict(started=1,workers_requested=workers,workers_used=min(workers,3),submitted=3,succeeded=3,failed=0,cancelled=0,reserved_bytes=source+control+3*256*M,ns=ns).items()})
    emit("spr_min_best_many","best",**summary)
    for i in range(3):
        view={key:0 for key in campaign.VIEW_FIELDS};view.update(id=12+i,source="0:1",status=2,selected_nodes=6,selected_edges=5,selected_mutations=2,selected_alleles=2,clades=5,source_edges_examined=6,selection_signature=123456,workspace_bytes=224,plan_ns=100,sampling_ns=200,validation_nodes=6,validation_edges=5,validation_clades=5,validation_leaves=3,semantics_ns=0,embedding_ns=100,validation_ns=200,retained_bytes=512)
        emit("spr_min_best_view","best_"+str(i),**view)
    for i in range(3):
        job={key:0 for key in campaign.JOB_FIELDS}
        job.update(id=12+i,source="0:1",handle=str(i+1)+":1",initialized=1,status=2,search_status=2,publication_status=2,scan_attempted=1,complete=1,selected=1,committed=1,baseline_score=2,baseline_ua_score=1,final_score=1,best_score=1,best_index=3,winner_src=3,winner_dst=5,winner_lca=1,pairs=8,invalid_pairs=4,scored_pairs=4,improving=2,ties=2,query_count=5,initial_nodes=6,initial_edges=5,initial_node_slots=6,initial_edge_slots=5,live_nodes=6,live_edges=5,node_slots=11,edge_slots=25,
            baseline_ns=100,scan_ns=500,replay_ns=100,topology_validation_ns=50,query_ns=500,scan_total_ns=1000,scan_allocations=5,scan_tracked_copy_bytes=0,winner_old_parent=1,winner_old_destination_parent=2,winner_new_parent=10,winner_bridge_child=2,winner_removed_count=4,winner_new_count=4,winner_suppressed=1,
            winner_removed_edge0=2,winner_removed_edge1=0,winner_removed_edge2=1,winner_removed_edge3=4,winner_new_edge0=21,winner_new_edge1=22,winner_new_edge2=23,winner_new_edge3=24,
            working_attempted=9,working_applied=5,working_rejected=4,working_local_checks=5,working_live_nodes=6,working_live_edges=5,working_node_slots=11,working_edge_slots=25,working_planned_additional_node_slots=9,working_trial_started=5,working_trial_committed=1,working_trial_rolled_back=4,
            compact_nodes=6,compact_edges=5,compact_mutations=2,compact_count_edges=5,compact_write_edges=5,compact_samples=3,compact_ns=100,publication_source_score=2,assigned_mutations=1,assigned_alleles=1,assigned_dp_passes=1,assigned_leaf_lookups=3,assigned_ns=100,validation_ns=100,prepare_ns=500,search_ns=2000,publication_ns=3000)
        for prefix in ("assigned_","validation_"):job.update({prefix+key:value for key,value in dict(nodes=6,edges=5,leaves=3,active_sites=1,score=1,ua_score=0,node_site_cells=6,edge_site_cells=5,tiles=1).items()})
        job.update(charge("working",128));job.update(charge("output",128,40000))
        name="best_"+str(i);emit("spr_min_best_job",name,**job);defs[name]=dict(handle=str(i+1)+":1",kind="fitch_tree",nodes=6,edges=5,mutations=1,load=0,budget="private",private_owned_bytes=40000,private_reserved_bytes=128*M);live.append(name)
    objects();drop("source")
    validator=campaign.prior.min_campaign.validator
    validation={key:0 for key in validator.VALIDATION_SUMMARY_FIELDS};validation.update(count=3,workers_requested=workers,workers_used=min(3,workers),submitted=3,succeeded=3,peak_active_job_lifetimes=min(3,workers),reserved_bytes=1312*M,native_aggregate_reserved_bytes=120000+3*128*M+10000,control_bytes=10000,total_ns=1000,prepare_ns=100,batch_ns=500);validation.update(charge("controller",32))
    emit("validated",**validation)
    for i in range(3):
        job={key:0 for key in validator.VALIDATION_JOB_FIELDS};job.update(input=i,source_slot=i+1,source_generation=1,status=2,scratch_limit_bytes=128*M,scratch_peak_bytes=10000,scratch_tagged_peak_bytes=10000,scratch_allocations=5,nodes_checked=6,edges_checked=5,tree_fast_path=1,validation_ns=100)
        emit("validation_job","best_"+str(i),**job)
    objects()
    for i in range(3):drop("best_"+str(i))
    objects();source=campaign.stdin_source("literal.native.pb")
    return dict(command=campaign.cli_command(Path("larch3"),config),stdin=source,stdin_sha256=hashlib.sha256(source.encode()).hexdigest(),stdout="\n".join(records)+"\n",stderr="",returncode=0,timed_out=False,driver_seconds=0.01,native_measurements=dict(process_wall_seconds="1.000000",peak_rss_kib="10000",user_seconds="0.01",system_seconds="0.001"))


def corrupt(config,tag,key,value,name=None,occurrence=0):
    raw=packet(config);rows=raw["stdout"].splitlines();seen=0
    for i,text in enumerate(rows):
        t,n,d=campaign.parse_response(text)
        if t==tag and (name is None or n==name):
            if seen<occurrence:seen+=1;continue
            if value is None:del d[key]
            else:d[key]=value
            rows[i]=line(t,n,**d);break
    else:raise AssertionError("synthetic target absent")
    raw["stdout"]="\n".join(rows)+"\n";return raw


class RadiusBestCheckerTests(unittest.TestCase):
    def test_literal_wire_genuine_DAG_four_records_NOT_five_and_exact_names(self):
        reference,nodes,edges=literal_wire();self.assertEqual(reference,[b"A"]);self.assertEqual(set(nodes),set(range(7)))
        self.assertEqual({i:n for i,n in nodes.items() if n},{3:[b"c"],4:[b"a"],5:[b"b"]})
        self.assertEqual([tuple(edge[:3]) for edge in edges],[(0,1,0),(1,2,0),(1,3,1),(2,4,0),(2,5,1),(1,6,0),(6,4,0),(6,5,1)])
        self.assertTrue(all(edge[3]==[1.0] for edge in edges))
        self.assertEqual([(p,c,changes) for p,c,_,_,changes in edges if changes],[(1,3,[(1,0,b"\x01")]),(2,5,[(1,0,b"\x01")]),(1,6,[(1,0,b"\x01")]),(6,4,[(1,1,b"\x00")])])
        self.assertEqual(sum(len(edge[4]) for edge in edges),4)
        self.assertEqual(campaign.PAIRS,((2,3),(3,2),(3,4),(3,5),(4,5),(4,3),(5,4),(5,3)))
        self.assertEqual(campaign.CANDIDATE_SCORES,(None,None,2,1,None,2,None,1))

    def test_frozen12commands_28responses98_29_139_schemas_and_explicit_limits(self):
        self.assertEqual((len(campaign.SUMMARY_FIELDS),len(campaign.VIEW_FIELDS),len(campaign.JOB_FIELDS),len(campaign.MEASUREMENT_FIELDS)),(98,29,139,46))
        recipe=campaign.fixed_recipe();source=campaign.stdin_source("literal.native.pb");self.assertEqual(len(source.splitlines()),12)
        self.assertIn("spr_min_best_many(best,source,1979,12,3,2,8);",source);self.assertLess(source.index("drop(source)"),source.index("validate(best_0"));self.assertNotIn("save(",source)
        self.assertEqual(recipe["responses_per_child"],28);self.assertEqual(recipe["inventory_graph_counts"],[1,4,3,0])
        self.assertEqual((recipe["pairs_per_job"],recipe["scored_pairs_per_job"],recipe["queries_per_job"],recipe["candidate_rollbacks_per_job"],recipe["winner_commits_per_job"]),(8,4,5,4,1))
        for config in campaign.CONFIGURATIONS:
            argv=campaign.cli_command(Path("larch3"),config)
            for key,value in (("memory-bytes",512),("controller-bytes",32),("working-bytes",128),("output-bytes",128),("score-bytes",128),("aggregate-bytes",2048)):self.assertEqual(argv[argv.index("--"+key)+1],str(value*campaign.MIB))

    def test_positive_P1_P4_complete_policy_science_and_sourcefree_owned_outputs(self):
        common=None
        for config in campaign.CONFIGURATIONS:
            raw=packet(config);proof=campaign.audit_stdout(raw,config,{});science=campaign.comparison(proof)
            if common is None:common=science
            self.assertEqual(science,common);self.assertEqual([int(j["committed"]) for j in proof["jobs"]],[1]*3)
            self.assertEqual([int(j["compact_mutations"]) for j in proof["jobs"]],[2]*3);self.assertEqual([int(j["assigned_mutations"]) for j in proof["jobs"]],[1]*3)
            self.assertEqual([int(row["graphs"]) for row in proof["inventories"]],[1,4,3,0]);self.assertEqual(proof["inventories"][-1]["main_owned_bytes"],"192")
            row=campaign.measurement_row(config,raw,proof);self.assertEqual(set(row),set(campaign.MEASUREMENT_FIELDS));self.assertEqual((row["pairs"],row["scored_pairs"],row["query_count"],row["committed"]),(24,12,15,3))

    def test_exact_distinct_schemas_NO_random_trials_or_candidate_rows(self):
        config=campaign.CONFIGURATIONS[1]
        for tag,fields,name in (("spr_min_best_many",campaign.SUMMARY_FIELDS,"best"),("spr_min_best_view",campaign.VIEW_FIELDS,"best_0"),("spr_min_best_job",campaign.JOB_FIELDS,"best_0")):
            for key in fields:
                with self.subTest(tag=tag,key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,tag,key,None,name),config,{})
        for key in ("seed","trials","initial_rng_state","candidate0"):
            with self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"spr_min_best_many",key,"1"),config,{})
        raw=packet(config);raw["stdout"]=raw["stdout"].replace("spr_min_best_many best","spr_min_many best",1)
        with self.assertRaises(ValueError):campaign.audit_stdout(raw,config,{})
        raw=packet(config);raw["stdout"]+=line("spr_min_best_candidate","best_0",pair=0)+"\n"
        with self.assertRaises(ValueError):campaign.audit_stdout(raw,config,{})

    def test_complete_not_prefix_best_counts_lex_winner_and_replayed_journal(self):
        config=campaign.CONFIGURATIONS[0]
        for key,value in (("complete","0"),("incomplete","1"),("selected","0"),("committed","0"),("baseline_ua_score","0"),("pairs","4"),("scored_pairs","2"),("query_count","4"),("best_index","7"),("winner_src","5"),("winner_dst","3"),("node_slots","10"),("edge_slots","21"),
                ("winner_new_parent","7"),("winner_removed_edge0","0"),("winner_new_edge0","5"),("working_attempted","8"),("working_trial_started","4"),("working_trial_committed","0"),("working_trial_rolled_back","3"),("working_planned_additional_node_slots","1")):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"spr_min_best_job",key,value,"best_1"),config,{})
        for key,value in (("radius","1"),("pair_cap","4")):
            with self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"spr_min_best_many",key,value),config,{})

    def test_actual_MAIN_phase_CURRENT_not_payload_private_source_or_PEAK(self):
        for config in campaign.CONFIGURATIONS:
            proof=campaign.audit_stdout(packet(config),config,{});s=proof["summary"]
            self.assertLess(int(s["native_source_current_bytes"]),int(s["search_source_current_bytes"]));self.assertLess(int(s["search_source_current_bytes"]),int(s["publication_source_current_bytes"]))
            for phase in ("search","publication"):
                actual=int(s[phase+"_reserved_bytes"])
                for wrong in (actual-1,actual+1,1312*campaign.MIB,actual-int(s[phase+"_source_current_bytes"]),actual-int(s[phase+"_controller_current_bytes"])):
                    with self.subTest(phase=phase,wrong=wrong),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"spr_min_best_many",phase+"_reserved_bytes",str(wrong)),config,{})
            for key in ("native_source_current_bytes","native_controller_current_bytes","search_source_current_bytes","search_controller_current_bytes","publication_source_current_bytes","publication_controller_current_bytes","sampling_owned_live_bytes","sampling_reserved_bytes"):
                for wrong in (int(s[key])-1,int(s[key])+1):
                    with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"spr_min_best_many",key,str(wrong)),config,{})

    def test_correct_pool_roles_and_exact128_validator_scoped_admission(self):
        config=campaign.CONFIGURATIONS[1];proof=campaign.audit_stdout(packet(config),config,{})
        for key,value in (("runtime_workers_prepared","3"),("sampling_workers_used","3"),("search_workers_used","4"),("publication_workers_used","4"),("reserved_bytes",str(1440*campaign.MIB))):
            with self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"spr_min_best_many",key,value),config,{})
        for key,value in (("workers_used","4"),("reserved_bytes",str(1024*campaign.MIB)),("native_aggregate_reserved_bytes",str(int(proof["validations"][0]["native_aggregate_reserved_bytes"])+1))):
            with self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"validated",key,value),config,{})
        with self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,"validation_job","scratch_limit_bytes",str(32*campaign.MIB),"best_0"),config,{})

    def test_final_assignment_rejects_stale_compact_genomes_and_checks_nested_times(self):
        config=campaign.CONFIGURATIONS[1]
        for tag,key,value,name in (("spr_min_best_job","assigned_mutations","2","best_0"),("spr_min_best_job","final_score","2","best_0"),("spr_min_best_job","assigned_node_site_cells","12","best_1"),
                ("spr_min_best_job","topology_validation_ns","101","best_1"),("spr_min_best_job","query_ns","601","best_2"),("spr_min_best_job","scan_allocations","99999","best_1"),
                ("spr_min_best_many","minimum_total_ns","199",None),("spr_min_best_many","sampling_prepare_ns","101",None),("spr_min_best_many","sampling_ns","1499",None),("spr_min_best_many","total_ns","1",None),
                ("object","kind","sampled_tree","best_0"),("dropped","handle","0:2","source"),("validation_job","source_generation","2","best_1")):
            with self.subTest(tag=tag,key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(config,tag,key,value,name),config,{})

    def run_main(self,root,failure=None,existing_input=False):
        output=root/"epoch.tsv";workload=root/"larch3";runner=root/"measure"
        for path in (workload,runner):path.write_bytes(b"synthetic")
        input_path=root/"campaign71-radius-fixture.native.pb"
        if existing_input:input_path.write_bytes(campaign.fixture_bytes())
        before=input_path.read_bytes() if existing_input else None
        def invoked(command,runner,source,timeout,address_space):
            config=dict(storage="chain",workers=int(command[command.index("--workers")+1]));raw=packet(config);raw.update(command=command,stdin=source,stdin_sha256=hashlib.sha256(source.encode()).hexdigest())
            if failure=="native":raw.update(returncode=7,stderr="original mocked native failure")
            if failure=="checker":raw["stdout"]=raw["stdout"].replace("complete=1","complete=0",1)
            if failure=="second" and config["workers"]==4:raw["stdout"]=raw["stdout"].replace("committed=1","committed=0",1)
            self.assertEqual((timeout,address_space),(300,256<<30));return raw
        argv=["checker","--workload",str(workload),"--runner",str(runner),"--output",str(output)]
        with patch.object(sys,"argv",argv),patch.object(campaign,"archived",side_effect=lambda p:Path(p).resolve()),patch.object(campaign,"build_identity",return_value={}),patch.object(campaign,"source_identity",return_value=dict(commit="synthetic",source_sha256={})),patch.object(campaign,"run_with_input",side_effect=invoked) as run:
            self.assertEqual(campaign.main(),1 if failure else 0);count=1 if failure in ("native","checker") else 2;self.assertEqual(run.call_count,count)
            manifest=Path(str(output)+".manifest.json").read_bytes();input_before=input_path.read_bytes()
            self.assertEqual(campaign.main(),1);self.assertEqual(run.call_count,count);self.assertEqual(Path(str(output)+".manifest.json").read_bytes(),manifest);self.assertEqual(input_path.read_bytes(),input_before)
        if before is not None:self.assertEqual(before,input_path.read_bytes())
        with gzip.open(str(output)+".runs.jsonl.gz","rt") as stream:raw=[json.loads(l) for l in stream]
        return json.loads(Path(str(output)+".manifest.json").read_text()),raw

    def test_exclusive_literal_input_original_raw_stop_first_no_overwrite(self):
        for failure in (None,"native","checker","second"):
            with self.subTest(failure=failure),tempfile.TemporaryDirectory() as temp:
                root=Path(temp);manifest,raw=self.run_main(root,failure,existing_input=failure=="second");count=1 if failure in ("native","checker") else 2
                self.assertEqual((manifest["raw_records"],len(raw)),(count,count));self.assertEqual(manifest["status"],"failed" if failure else "complete")
                self.assertEqual(manifest["raw_identity"],campaign.identity(Path(str(root/"epoch.tsv")+".runs.jsonl.gz")))
                self.assertEqual(manifest["input_binding"]["source"],campaign.identity(root/"campaign71-radius-fixture.native.pb"))
                if failure:self.assertFalse((root/"epoch.tsv").exists());self.assertTrue((root/"epoch.tsv.failure.json").exists())
                else:self.assertEqual(len((root/"epoch.tsv").read_text().splitlines()),3)
        with tempfile.TemporaryDirectory() as temp:
            root=Path(temp);bad=root/"bad.pb";bad.write_bytes(b"wrong immutable original")
            with patch.object(campaign,"archived",side_effect=lambda p:Path(p).resolve()),self.assertRaises(ValueError):campaign.input_binding(bad)
            self.assertEqual(bad.read_bytes(),b"wrong immutable original")


if __name__=="__main__":unittest.main()




