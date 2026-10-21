"""Synthetic C55 report-checker regressions, NOT native/biological oracles."""
import copy
import gzip
import hashlib
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools"))
import benchmark_larch3_fragment_spr as campaign
from test_larch3_extract_many_campaign import packet as previous_fixture, line, BINDING, CONFIG


def packet(config=CONFIG,improve=True):
    p=previous_fixture(config);prefix=p["stdout"].splitlines()[:-4];old=[campaign.parse_response(l) for l in prefix]
    sources=[r[2] for r in old if r[0]=="fitch_job"];oldgraphs={n:r for tag,n,r in old if tag=="object" and n in campaign.OUTPUT_NAMES}
    s={k:0 for k in campaign.native.SUMMARY_FIELDS};s.update(seed=2718,start=12,trials=8,count=3,published=3,reserved_bytes=1696*campaign.MIB,
        runtime_workers_requested=config["workers"],runtime_workers_prepared=config["workers"],runtime_queue_bytes=10,runtime_stack_bytes=20,runtime_frame_bytes=10,
        runtime_scope_bytes=10,runtime_control_bytes=10,runtime_planned_bytes=50,runtime_reserved_bytes=100,runtime_metadata_bytes=10,
        prepare_ns=1000,runtime_prepare_ns=100,search_ns=100000,publication_ns=10000,total_ns=120000,controller_limit_bytes=32*campaign.MIB,
        controller_peak_bytes=100000,controller_scratch_peak_bytes=90000,controller_allocations=10)
    for phase in ("search","publication"):
        s.update({phase+"_"+k:v for k,v in dict(started=1,workers_requested=config["workers"],workers_used=min(3,config["workers"]),submitted=3,succeeded=3,reserved_bytes=769*campaign.MIB).items()})
    jobs=[];trials=[];newgraphs={}
    def query(n,e,l,sites,node_slots,edge_slots):
        return dict(nodes=n,edges=e,leaves=l,active_sites=sites,tiles=(sites+15)//16,dp_passes=1,node_site_cells=n*sites,edge_site_cells=e*sites,leaf_lookups=l*sites,
            leaf_point_lookups=0,leaf_cursor_initializations=l,leaf_cursor_entries=l,leaf_cursor_advances=2*l,workspace_bytes=l*8+100,node_slots=node_slots,edge_slots=edge_slots,
            leaf_cursor_record_bytes=8,leaf_cursor_capacity=l,leaf_cursor_workspace_bytes=l*8)
    for i,source in enumerate(sources):
        n,e,l,sites=(int(source[k]) for k in ("nodes","edges","leaves","active_sites"));score=int(source["score"]);ua=int(source["ua_score"])
        state=campaign.native.keyed(2718,12+i);j={k:0 for k in campaign.native.JOB_FIELDS};j.update(id=12+i,initialized=1,status=2,search_status=2,publication_status=2,
            initial_score=score,initial_ua_score=ua,initial_rng_state=state,initial_node_slots=n,initial_edge_slots=e,completed_trials=8,query_count=9,
            working_planned_additional_node_slots=8,working_trial_started=8,working_local_checks=8,working_applied=8,prepare_ns=100,search_ns=20000,publication_ns=3000,
            compact_strings=29903,compact_samples=l,compact_remap_bytes=8*(n+8),compact_payload_copied_bytes=9,compact_ns=200,assigned_ns=300,validation_ns=200,
            assigned_workspace_bytes=20,assigned_payload_copied_bytes=10,working_planned_bytes=1000,working_reserved_bytes=1000,working_index_bytes=100)
        for k,v in query(n,e,l,sites,n,e).items():j["initial_"+("query_"+k if k in ("node_slots","edge_slots") else k)]=v
        active=list(range(n));edges=set(range(e));node_slots=n;edge_slots=e;attempts=invalid=accepted=ties=worse=0
        for index in range(8):
            t={k:0 for k in campaign.native.TRIAL_FIELDS};t.update(id=12+i,trial=index,state_before=state,incumbent_score=score,incumbent_ua_score=ua,
                proposal_ns=10,query_ns=20,decision_ns=10,query_allocations=2)
            count=0
            while True:
                count+=1;state,a=campaign.native.draw(state);state,b=campaign.native.draw(state);src=active[a%len(active)];dst=active[b%len(active)]
                if src not in (0,1) and dst and src!=dst:break
            suppress=index%2;parent=next(k for k in active if k and k not in (src,dst));t.update(state_after=state,attempts=count,invalid_proposals=count-1,src=src,dst=dst,
                old_parent=parent,old_destination_parent=0,new_parent=node_slots,bridge_child=next(k for k in active if k not in (0,src,parent)) if suppress else campaign.native.MASK,
                suppressed=suppress,removed_count=4 if suppress else 2,new_count=4 if suppress else 3)
            removed=sorted(edges)[:t["removed_count"]];new=list(range(edge_slots,edge_slots+t["new_count"]))
            for k,v in enumerate(removed):t["removed_edge"+str(k)]=v
            for k,v in enumerate(new):t["new_edge"+str(k)]=v
            candidate=len(active)+1-suppress;node_slots+=1;edge_slots+=t["new_count"]
            take=improve and index in (2,5);tie=index in (0,3,6);candidate_score=score-1 if take else score if tie else score+3;candidate_ua=max(0,ua-1) if take else 0 if tie else ua+1
            t.update(node_slots=node_slots,edge_slots=edge_slots,candidate_nodes=candidate,candidate_edges=candidate-1,candidate_score=candidate_score,candidate_ua_score=candidate_ua,
                query_score=candidate_score,query_ua_score=candidate_ua,accepted=int(take))
            t.update({"query_"+k:v for k,v in query(candidate,candidate-1,l,sites,node_slots,edge_slots).items()})
            if take:
                accepted+=1;score=candidate_score;ua=candidate_ua
                if suppress:position=active.index(parent);active[position]=active[-1];active.pop()
                active.append(t["new_parent"]);edges.difference_update(removed);edges.update(new)
            elif tie:ties+=1
            else:worse+=1
            t.update(retained_nodes=len(active),retained_edges=len(edges));attempts+=count;invalid+=count-1;trials.append(t)
        j.update(final_rng_state=state,final_score=score,final_ua_score=ua,accepted=accepted,ties=ties,worse=worse,working_attempted=attempts,working_rejected=invalid,
            working_trial_committed=accepted,working_trial_rolled_back=8-accepted,working_node_slots=node_slots,working_edge_slots=edge_slots,working_live_nodes=len(active),working_live_edges=len(edges),
            compact_nodes=len(active),compact_edges=len(edges),compact_count_edges=len(edges),compact_write_edges=len(edges),compact_mutations=score+3,publication_source_score=score+3,publication_source_ua_score=ua+1,
            assigned_dp_passes=1,assigned_leaf_lookups=l*sites,assigned_mutations=score,assigned_alleles=score)
        for phase in ("assigned_","validation_"):
            j.update({phase+k:v for k,v in dict(nodes=len(active),edges=len(edges),leaves=l,active_sites=sites,score=score,ua_score=ua,node_site_cells=len(active)*sites,edge_site_cells=len(edges)*sites,tiles=(sites+15)//16).items()})
        for phase in ("working","output"):
            j.update({phase+"_"+k:v for k,v in dict(limit_bytes=128*campaign.MIB,current_bytes=0 if phase=="working" else 100000+i*10000,peak_bytes=500000+i*10000,scratch_peak_bytes=400000,
                allocations=10,tracked_copy_bytes=100).items()})
        jobs.append(j);newgraphs[f"improved_{i}"]=dict(handle=f"{i}:2",kind="anchored_fragment",nodes=len(active),edges=len(edges),mutations=score,load=0,budget="private",private_owned_bytes=j["output_current_bytes"],private_reserved_bytes=128*campaign.MIB)
    result=prefix+[line("spr","improved",**s)]
    result += [line("spr_job",f"improved_{i}",source=f"{5+i}:1",handle=f"{i}:2",**j) for i,j in enumerate(jobs)]
    result += [line("spr_trial",f"improved_{i//8}",**t) for i,t in enumerate(trials)]
    def inventory(names,main=20):
        graphs=[newgraphs[n] if n in newgraphs else oldgraphs[n] for n in names];private=sum(int(g["private_owned_bytes"]) for g in graphs)
        result.append(line("objects",graphs=len(names),has_run=0,main_owned_bytes=main,main_reserved_bytes=512*campaign.MIB,private_owned_bytes=private,private_reserved_bytes=len(names)*128*campaign.MIB,
            run_owned_bytes=0,run_reserved_bytes=0,owned_bytes=main+private,reserved_bytes=(512+128*len(names))*campaign.MIB,aggregate_limit_bytes=2048*campaign.MIB,loads=1,inspections=0))
        result.extend(line("object",n,**g) for n,g in zip(names,graphs))
    def validate(reservation):
        summary={k:0 for k in campaign.VALIDATION_SUMMARY_FIELDS};summary.update(count=3,workers_requested=config["workers"],workers_used=min(3,config["workers"]),submitted=3,succeeded=3,
            peak_active_job_lifetimes=min(3,config["workers"]),reserved_bytes=reservation*campaign.MIB,control_bytes=100,total_ns=300,prepare_ns=50,batch_ns=200,
            native_aggregate_reserved_bytes=sum(j["output_current_bytes"] for j in jobs)+96*campaign.MIB+100,controller_limit_bytes=32*campaign.MIB,controller_peak_bytes=150,controller_allocations=3)
        result.append(line("validated",**summary))
        for i,j in enumerate(jobs):
            v={k:0 for k in campaign.VALIDATION_JOB_FIELDS};v.update(input=i,source_slot=i,source_generation=2,status=2,validation_ns=100,scratch_limit_bytes=32*campaign.MIB,scratch_peak_bytes=160,
                scratch_tagged_peak_bytes=128,scratch_allocations=3,tree_fast_path=1,nodes_checked=j["assigned_nodes"],edges_checked=j["assigned_edges"],genome_branch_visits=200+i)
            result.append(line("validation_job",f"improved_{i}",**v))
    names=campaign.IMPROVED+campaign.OUTPUT_NAMES;inventory(names);validate(1408);inventory(names)
    private=sum(j["output_current_bytes"] for j in jobs)+sum(int(g["private_owned_bytes"]) for g in oldgraphs.values())
    for i,name in enumerate(campaign.OUTPUT_NAMES):
        private-=int(oldgraphs[name]["private_owned_bytes"]);result.append(line("dropped",name,handle=f"{5+i}:1",retained_graphs=5-i,loads=1,workspace_owned_bytes=20+private,reserved_bytes=(512+128*(5-i))*campaign.MIB))
    validate(1024);inventory(campaign.IMPROVED)
    for i,name in enumerate(campaign.IMPROVED):
        private-=jobs[i]["output_current_bytes"];result.append(line("dropped",name,handle=f"{i}:2",retained_graphs=2-i,loads=1,workspace_owned_bytes=20+private,reserved_bytes=(512+128*(2-i))*campaign.MIB))
    inventory(());p["stdout"]="\n".join(result)+"\n";return p


def corrupt(kind,key,value,name=None,occurrence=0):
    p=packet();lines=p["stdout"].splitlines()
    for i,text in enumerate(lines):
        tag,who,fields=campaign.parse_response(text)
        if tag==kind and (name is None or who==name):
            if occurrence:occurrence-=1;continue
            fields[key]=value;lines[i]=line(tag,who,**fields);break
    else:raise AssertionError("bad synthetic mutation")
    p["stdout"]="\n".join(lines)+"\n";return p


class FragmentSprCheckerTests(unittest.TestCase):
    def test_fixed_four_child_28_command_107_line_recipe_and_exact_budgets(self):
        r=campaign.fixed_recipe();self.assertEqual((r["children"],r["workspace_effects"],r["stdout_lines"],r["valid_trials"],r["search_queries"],r["validation_jobs"]),(4,28,107,24,27,12))
        self.assertEqual(r["inventory_graph_counts"],[8,8,3,6,6,3,0]);self.assertEqual((r["spr_admission_bytes"],r["spr_before_input_drops_admission_bytes"],r["spr_retained_bytes"],r["spr_validation_before_drops_bytes"]),tuple(v*campaign.MIB for v in (1696,2208,1280,1408)))
        self.assertEqual((len(campaign.MEASUREMENT_FIELDS),len(campaign.native.SUMMARY_FIELDS),len(campaign.native.JOB_FIELDS),len(campaign.native.TRIAL_FIELDS)),(24,51,139,66))
        self.assertTrue(all(r[k]==0 for k in ("pb_exports","state_exports","script_exports","warmups","preparation_children","retries","history_walks","runs_20B")))

    def test_actual_script_explicit_working_limit_and_no_new_exports(self):
        source=campaign.stdin_source("source.pb");self.assertEqual(len(source.splitlines()),28);self.assertIn("spr(improved,2718,12,8,assigned_0,assigned_1,assigned_2);",source)
        self.assertLess(source.index("drop(frag_2)"),source.index("spr("));self.assertLess(source.index("drop(assigned_2)"),source.rindex("validate("));self.assertNotIn("save(",source)
        command=campaign.cli_command("larch3",CONFIG)
        for key,value in (("working-bytes",str(128*campaign.MIB)),("fitch-genome-access","stream-bulk"),("fitch-emission","journal"),("max-search-nodes","4096")):
            self.assertEqual(command[command.index("--"+key)+1],value)

    def test_all_configs_actual_generation_kinds_dynamic_growth_and_signature_string(self):
        for config in campaign.CONFIGURATIONS:
            p=packet(config);self.assertEqual(len(p["stdout"].splitlines()),107);proof=campaign.audit_stdout(p,config,BINDING)
            self.assertEqual([v["graphs"] for v in proof["inventories"]],["8","8","3","6","6","3","0"])
            self.assertEqual([g["handle"] for g in proof["graphs"][5]],["0:2","1:2","2:2"]);self.assertEqual(proof["science"]["selection_signature"],"18292765387683707212")
            self.assertTrue(all(g["kind"]=="anchored_fragment" for g in proof["graphs"][5]));self.assertEqual(len(proof["spr_trials"]),24)
            self.assertEqual([int(j["assigned_nodes"])-c["nodes"] for j,c in zip(proof["spr_jobs"],campaign.CLADES)],[1,1,1])

    def test_no_accepted_improvement_gate_and_ties_do_not_replace_UA(self):
        p=packet(improve=False);proof=campaign.audit_stdout(p,CONFIG,BINDING);self.assertTrue(all(j["accepted"]=="0" for j in proof["spr_jobs"]))
        self.assertEqual([j["initial_score"] for j in proof["spr_jobs"]],[j["final_score"] for j in proof["spr_jobs"]])
        self.assertTrue(all(j["initial_ua_score"]==j["final_ua_score"] for j in proof["spr_jobs"]))

    def test_source_initial_optimum_binding_and_not_boundary_31_or_raw_pool_invariant(self):
        for key,value in (("source","2:1"),("initial_score","1057"),("initial_ua_score","1001"),("handle","0:1"),("id","13")):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt("spr_job",key,value,"improved_0"),CONFIG,BINDING)
        proof=campaign.audit_stdout(packet(),CONFIG,BINDING);self.assertNotEqual(proof["spr_jobs"][0]["initial_score"],proof["fitch_jobs"][0]["source_score"])
        # Coherent, IN-RANGE wrong initial UA: propagate the altered incumbent
        # through the first acceptance. The later accepted/final UA is intact;
        # range/chain checks alone cannot detect this false input optimum.
        p=packet();lines=[];before_accept=True
        for text in p["stdout"].splitlines():
            tag,name,fields=campaign.parse_response(text)
            if tag=="spr_job" and name=="improved_0":fields["initial_ua_score"]=str(int(fields["initial_ua_score"])+1)
            if tag=="spr_trial" and name=="improved_0" and before_accept:
                fields["incumbent_ua_score"]=str(int(fields["incumbent_ua_score"])+1)
                before_accept=fields["accepted"]=="0"
            lines.append(line(tag,name,**fields))
        p["stdout"]="\n".join(lines)+"\n"
        records=[campaign.parse_response(text) for text in lines];sources=[copy.deepcopy(fields) for tag,_,fields in records if tag=="fitch_job"]
        sources[0]["ua_score"]=str(int(sources[0]["ua_score"])+1)
        campaign.audit_spr(next(fields for tag,_,fields in records if tag=="spr"),[fields for tag,_,fields in records if tag=="spr_job"],
            [fields for tag,_,fields in records if tag=="spr_trial"],CONFIG,sources)
        with self.assertRaises(ValueError):campaign.audit_stdout(p,CONFIG,BINDING)

    def test_prepared_capacity_vs_effective_three_and_full_reservation_scopes(self):
        for key,value in (("runtime_workers_prepared","3"),("search_workers_used","4"),("publication_workers_used","4"),("reserved_bytes",str(1280*campaign.MIB)),("search_reserved_bytes",str(1697*campaign.MIB)),("runtime_owned_live_bytes","1"),("controller_current_bytes","1"),("controller_allocations","0")):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt("spr",key,value,"improved"),CONFIG,BINDING)

    def test_every_trial_RNG_attempt_and_strict_decision_chain(self):
        for key,value,index in (("state_before","1",0),("state_after","1",7),("attempts","0",0),("invalid_proposals","1",0),("incumbent_score","1",3),
                ("incumbent_ua_score","31",4),("accepted","1",0),("query_score","1",2),("query_ua_score","9999",5),("trial","0",7),("id","14",0)):
            with self.subTest(key=key,index=index),self.assertRaises(ValueError):campaign.audit_stdout(corrupt("spr_trial",key,value,"improved_0",index),CONFIG,BINDING)

    def test_real_stable_slots_edge_inventory_and_tombstones_not_fixed_input_geometry(self):
        for key,value,index in (("new_parent","1",2),("node_slots","697",7),("new_edge0","0",2),("removed_edge0","999999",4),("suppressed","2",0),
                ("bridge_child","18446744073709551615",1),("retained_nodes","697",2),("candidate_edges","1",5),("src","0",6)):
            with self.subTest(key=key,index=index),self.assertRaises(ValueError):campaign.audit_stdout(corrupt("spr_trial",key,value,"improved_0",index),CONFIG,BINDING)

    def test_actual_logical_query_work_and_cursor_payload_fields(self):
        for kind,key,value in (("spr_job","initial_leaf_point_lookups","1"),("spr_job","initial_query_node_slots","1"),("spr_job","initial_node_site_cells","1"),
                ("spr_trial","query_leaf_cursor_advances","1"),("spr_trial","query_leaf_cursor_workspace_bytes","1"),("spr_trial","query_node_site_cells","1"),("spr_trial","query_active_sites","1")):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(kind,key,value,"improved_0"),CONFIG,BINDING)

    def test_publication_optimum_geometry_projection_and_budget_cleanup(self):
        for key,value in (("final_score","1"),("final_ua_score","31"),("working_current_bytes","1"),("working_planned_additional_node_slots","1"),("working_trial_committed","8"),
                ("working_edge_slots","1"),("exhausted","1"),("query_count","8"),("assigned_nodes","697"),("assigned_dp_passes","2"),("assigned_score","1"),("validation_ua_score","31"),
                ("compact_mutations","0"),("publication_source_score","1"),("output_current_bytes","0"),("output_limit_bytes","1"),("output_peak_bytes","20")):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt("spr_job",key,value,"improved_0"),CONFIG,BINDING)

    def test_per_input_kind_generations_readonly_owner_and_all_source_drop_survival(self):
        for kind,key,value,name,occurrence in (("object","kind","fitch_tree","improved_0",0),("object","handle","0:1","improved_0",0),("object","private_owned_bytes","99999","improved_0",2),
                ("objects","inspections","1",None,4),("dropped","reserved_bytes","1","assigned_2",0),("dropped","handle","0:1","improved_0",0),("validation_job","source_generation","1","improved_0",1)):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(kind,key,value,name,occurrence),CONFIG,BINDING)
        for field in campaign.VALIDATION_FIELDS:
            with self.subTest(field=field),self.assertRaises(ValueError):campaign.audit_stdout(corrupt("validation_job",field,"999999","improved_0",1),CONFIG,BINDING)

    def test_strict_schemas_unsigned_raw_invocation_and_disjoint_phase_timers(self):
        for bad in ("-1","nan","1.0","１２",str(1<<64)):
            with self.subTest(bad=bad),self.assertRaises(ValueError):campaign.audit_stdout(corrupt("spr_trial","state_before",bad,"improved_0"),CONFIG,BINDING)
        for kind,key,value,name in (("spr_job","invented_metric","1","improved_0"),("spr_trial","query_ns","999999","improved_0"),("spr","total_ns","1","improved")):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(kind,key,value,name),CONFIG,BINDING)
        p=packet();campaign.audit_invocation(p,p["command"],p["stdin"])
        for key in ("command","stdin","stdin_sha256"):
            q=copy.deepcopy(p);q[key]="wrong"
            with self.assertRaises(ValueError):campaign.audit_invocation(q,p["command"],p["stdin"])

    def test_whole_process_finite_and_zero_clock_observations_allowed(self):
        for value in ("nan","inf","-1","0.0000001"):
            p=packet();p["native_measurements"]["process_wall_seconds"]=value
            with self.assertRaises(ValueError):campaign.audit_stdout(p,CONFIG,BINDING)
        p=packet();lines=[]
        for text in p["stdout"].splitlines():
            tag,name,fields=campaign.parse_response(text)
            if tag in ("spr","spr_job","spr_trial"):fields={k:(0 if k.endswith("_ns") else v) for k,v in fields.items()}
            lines.append(line(tag,name,**fields))
        p["stdout"]="\n".join(lines)+"\n";campaign.audit_stdout(p,CONFIG,BINDING)

    def run_main(self,root,failure=None):
        output=root/"epoch.tsv";workload=root/"larch3";runner=root/"measure";source=root/"source.pb"
        for path in (workload,runner,source):path.write_bytes(b"synthetic")
        def invoked(command,runner,stdin,timeout,address_space):
            config=dict(storage=command[command.index("--storage")+1],workers=int(command[command.index("--workers")+1]));p=packet(config)
            p.update(command=command,stdin=stdin,stdin_sha256=hashlib.sha256(stdin.encode()).hexdigest())
            if failure=="native":p.update(returncode=7,stderr="preserved original synthetic failure")
            if failure=="checker":p["stdout"]=p["stdout"].replace("initial_score=1000","initial_score=999",1)
            self.assertEqual((timeout,address_space),(300,256<<30));return p
        argv=["checker","--workload",str(workload),"--runner",str(runner),"--input",str(source),"--output",str(output)]
        with patch.object(sys,"argv",argv),patch.object(campaign,"archived",side_effect=lambda p:Path(p).resolve()),patch.object(campaign,"build_identity",return_value={}),\
                patch.object(campaign,"source_identity",return_value=dict(commit="synthetic",source_sha256={})),patch.object(campaign,"input_binding",return_value=BINDING|dict(source=campaign.identity(source),parent_sample_count=1,parent_sample_id=12)),\
                patch.object(campaign,"run_with_input",side_effect=invoked) as run:
            self.assertEqual(campaign.main(),1 if failure else 0);self.assertEqual(run.call_count,1 if failure else 4)
            original=Path(str(output)+".manifest.json").read_bytes();self.assertEqual(campaign.main(),1);self.assertEqual(run.call_count,1 if failure else 4)
            self.assertEqual(Path(str(output)+".manifest.json").read_bytes(),original)
        with gzip.open(str(output)+".runs.jsonl.gz","rt") as stream:raw=[json.loads(l) for l in stream]
        return json.loads(Path(str(output)+".manifest.json").read_text()),raw

    def test_four_synthetic_children_and_full_original_failure_packet_preservation(self):
        for failure in (None,"native","checker"):
            with self.subTest(failure=failure),tempfile.TemporaryDirectory() as temporary:
                root=Path(temporary);manifest,raw=self.run_main(root,failure);count=1 if failure else 4
                self.assertEqual((manifest["raw_records"],len(raw)),(count,count));self.assertEqual(manifest["status"],"failed" if failure else "complete")
                self.assertTrue(raw[0]["stdin"] and raw[0]["stdout"]);self.assertEqual(len(list(root.glob("*.pb"))),1)
                if failure:self.assertTrue((root/"epoch.tsv.failure.json").exists());self.assertFalse((root/"epoch.tsv").exists())
                else:self.assertEqual(len((root/"epoch.tsv").read_text().splitlines()),5)


if __name__=="__main__":unittest.main()
