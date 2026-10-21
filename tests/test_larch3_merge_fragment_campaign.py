"""Synthetic Campaign60 host-checker controls, not a native/scientific oracle."""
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
import benchmark_larch3_merge_fragment as campaign
from benchmark_larch3_validate import VALIDATION_SUMMARY_FIELDS, VALIDATION_JOB_FIELDS

BINDING=dict(source=dict(path="canonical.pb"),nodes=13299,edges=13298,leaves=9984,
    mutations=17054,source_alleles=17054,reference_bytes=29903,source_is_tree=True)
CONFIG=dict(storage="chain",workers=1)


def line(tag,name=None,**fields):
    return " ".join([tag]+([name] if name is not None else [])+[key+"="+str(value) for key,value in fields.items()])


def charged(row,prefix,limit,current=0,peak=60000):
    row.update({prefix+"_"+key:value for key,value in dict(limit_bytes=limit*campaign.MIB,
        current_bytes=current,peak_bytes=peak,scratch_peak_bytes=1000,allocations=5,tracked_copy_bytes=3000).items()})


def sample_rows(config,source,destination,reservation):
    summary={key:0 for key in campaign.SUMMARY_FIELDS}
    summary.update(source=source,seed=1979,start=12,count=1,published=1,reserved_bytes=reservation*campaign.MIB,
        source_prepared=1,workers_requested=config["workers"],workers_used=config["workers"],submitted=1,succeeded=1,
        native_aggregate_reserved_bytes=129*campaign.MIB,native_owned_live_bytes=1000,native_owned_peak_upper_bound_bytes=2000,
        source_prepare_ns=10,batch_prepare_ns=10,batch_ns=100,total_ns=200)
    charged(summary,"controller",32)
    job={key:0 for key in campaign.JOB_FIELDS}
    job.update(id=12,handle=destination,status=2,selected_nodes=13299,selected_edges=13298,selected_mutations=17054,
        selected_alleles=17054,clades=13298,source_edges_examined=13298,selection_signature=12345,
        workspace_bytes=500,payload_copied_bytes=600,plan_ns=10,emit_ns=10,genome_ns=10,finalize_ns=10,sampling_ns=50,
        validation_nodes=13299,validation_edges=13298,validation_clades=13298,validation_leaves=9984,
        semantics_ns=10,embedding_ns=10,validation_ns=30)
    charged(job,"output",128,current=10000)
    return summary,job


def packet(config=None):
    config=config or CONFIG
    recipe=campaign.fixed_recipe();sample,parent=sample_rows(config,"0:1","1:1",672)
    probe_batch,probe=sample_rows(config,"3:1","0:2",800)
    batch={key:0 for key in campaign.extraction.BATCH_FIELDS}
    batch.update(source_slot=1,source_generation=1,count=1,published=1,reserved_bytes=800*campaign.MIB,
        atlas_prepared=1,atlas_nodes=13299,atlas_edges=13298,atlas_leaves=9984,atlas_index_bytes=32*13299,
        atlas_validation_ns=10,atlas_plan_ns=10,atlas_total_ns=30,atlas_prepare_ns=40,total_ns=200)
    charged(batch,"controller",32,peak=500000)
    fragment={key:0 for key in campaign.extraction.EXTRACT_JOB_FIELDS}
    fragment.update(input=0,handle_slot=2,handle_generation=1,source_node=12,source_parent=5,source_edge=11,
        preorder_begin=73,preorder_end=769,subtree_nodes=696,subtree_leaves=516,boundary_entries=31,
        anchor_prepared=1,extracted=1,verified=1,published=1,anchor_prepare_ns=10,extract_ns=100,verification_ns=20,
        extraction_nodes=697,extraction_edges=696,extraction_leaves=516,output_mutations=1057,output_alleles=1057,
        extraction_workspace_bytes=500,extraction_payload_copied_bytes=600,extraction_plan_ns=10,
        extraction_emit_ns=10,extraction_finalize_ns=10,extraction_total_ns=50)
    charged(fragment,"output",128,current=20000)
    merged={key:0 for key in campaign.MERGE_FIELDS}
    merged.update(handle="3:1",count=2,added=2,published=1,reserved_bytes=1152*campaign.MIB,
        workers_requested=config["workers"],workers_used=1,snapshot_attempted=1,snapshot_complete=1,validated=1,
        graphs_added=1,source_nodes=13299,source_edges=13298,duplicate_nodes=696,duplicate_edges=696,
        add_calls=1,add_successes=1,projection_edges=13298,projection_mutations=17054,projection_alleles=17054,
        projection_shared_updates=17054,alternative_scanned_edges=13298,snapshot_clade_assignments=13298,
        validated_nodes=13299,validated_edges=13298,initialize_ns=10,add_attempt_ns=80,snapshot_ns=100,
        validation_ns=100,total_ns=500,fragment_calls=1,fragment_successes=1,fragment_attempt_ns=80,
        fragment_setup_ns=10,fragment_validation_ns=10,fragment_local_ns=10,fragment_context_ns=10,fragment_statistics_ns=10,
        fragment_local_nodes=696,fragment_internal_edges=695,fragment_context_attachments=1,fragment_context_node_scans=13298,
        fragment_context_partition_probes=20000,fragment_projection_edges=696,fragment_projection_mutations=1057,
        fragment_projection_alleles=1057,fragment_projection_shared_updates=1057,snapshot_calls=1,
        output_nodes=13299,output_edges=13298,output_mutations=17054,output_alleles=17054)
    charged(merged,"merger",256);charged(merged,"output",128,current=30000)
    graphdefs=dict(source=dict(handle="0:1",kind="loaded_dag",nodes=13299,edges=13298,mutations=17054,load=1,budget="main"))
    for name,owner,kind,n,e,m,current in (("parent_0","1:1","sampled_tree",13299,13298,17054,10000),
            ("frag_0","2:1","anchored_fragment",697,696,1057,20000),
            ("joined","3:1","merged_result",13299,13298,17054,30000),
            ("probe_0","0:2","sampled_tree",13299,13298,17054,10000)):
        graphdefs[name]=dict(handle=owner,kind=kind,nodes=n,edges=e,mutations=m,load=0,budget="private",
            private_owned_bytes=current,private_reserved_bytes=128*campaign.MIB)
    result=[];live=["source","parent_0","frag_0"];main=1000020
    def emit(tag,name=None,**fields):result.append(line(tag,name,**fields))
    def objects():
        private=sum(graphdefs[name].get("private_owned_bytes",0) for name in live)
        count=sum(name!="source" for name in live)
        emit("objects",graphs=len(live),has_run=0,loads=1,inspections=0,main_owned_bytes=main,
            main_reserved_bytes=512*campaign.MIB,private_owned_bytes=private,private_reserved_bytes=count*128*campaign.MIB,
            run_owned_bytes=0,run_reserved_bytes=0,owned_bytes=main+private,reserved_bytes=(512+128*count)*campaign.MIB,
            aggregate_limit_bytes=2048*campaign.MIB)
        for name in live:emit("object",name,**graphdefs[name])
    def validate(name):
        graph=graphdefs[name];slot,generation=campaign.handle(graph["handle"])
        summary={key:0 for key in VALIDATION_SUMMARY_FIELDS}
        summary.update(count=1,workers_requested=config["workers"],workers_used=1,submitted=1,succeeded=1,
            peak_active_job_lifetimes=1,reserved_bytes=(512+128*sum(n!="source" for n in live)+64)*campaign.MIB,
            native_aggregate_reserved_bytes=graph["private_owned_bytes"]+32*campaign.MIB+1000,control_bytes=1000,
            total_ns=200,prepare_ns=10,batch_ns=100)
        charged(summary,"controller",32)
        job={key:0 for key in VALIDATION_JOB_FIELDS}
        job.update(input=0,source_slot=slot,source_generation=generation,status=2,validation_ns=30,
            scratch_limit_bytes=32*campaign.MIB,scratch_peak_bytes=4000,scratch_tagged_peak_bytes=2000,scratch_allocations=5,
            tree_fast_path=1,nodes_checked=13299,edges_checked=13298)
        emit("validated",**summary);emit("validation_job",name,**job)
    def drop(name):
        nonlocal main
        live.remove(name)
        if name=="source":main=20
        emit("dropped",name,handle=graphdefs[name]["handle"],retained_graphs=len(live),loads=1,
            workspace_owned_bytes=main+sum(graphdefs[n].get("private_owned_bytes",0) for n in live),
            reserved_bytes=(512+128*sum(n!="source" for n in live))*campaign.MIB)
    emit("loaded","source",handle="0:1",loads=1)
    emit("sample_batch","parent",**sample);emit("sample_job","parent_0",**parent)
    emit("extract_many","frag",**batch);emit("extract_job","frag_0",**fragment);objects()
    emit("merge_fragment","joined",**merged)
    for index,source in enumerate(("0:1","2:1")):
        emit("merge_fragment_input","joined",index=index,source=source,attempted=1,added=1,problem=0,problem_offset=0,add_ns=100)
    live.append("joined");objects();validate("joined");objects()
    for name in ("source","parent_0","frag_0"):drop(name)
    validate("joined");objects()
    emit("sample_batch","probe",**probe_batch);emit("sample_job","probe_0",**probe)
    live=["probe_0","joined"];objects();drop("joined");validate("probe_0");objects();drop("probe_0");objects()
    source=campaign.stdin_source("canonical.pb");command=campaign.cli_command(Path("larch3"),config)
    return dict(command=command,stdin=source,stdin_sha256=hashlib.sha256(source.encode()).hexdigest(),returncode=0,
        timed_out=False,stderr="",stdout="\n".join(result)+"\n",native_measurements=dict(process_wall_seconds="1",peak_rss_kib="50000",user_seconds="0.2",system_seconds="0.1"))


def corrupt(tag,key,value,name=None,occurrence=0):
    result=packet();lines=result["stdout"].splitlines()
    for index,text in enumerate(lines):
        kind,who,fields=campaign.parse_response(text)
        if kind==tag and (name is None or name==who):
            if occurrence:occurrence-=1;continue
            fields[key]=value;lines[index]=line(kind,who,**fields);break
    else:raise AssertionError("missing synthetic mutation target")
    result["stdout"]="\n".join(lines)+"\n";return result


class FragmentCampaignCheckerTests(unittest.TestCase):
    def test_exact_finite_recipe_commands_owners_and_no_exports(self):
        recipe=campaign.fixed_recipe();source=campaign.stdin_source("canonical.pb")
        self.assertEqual((recipe["children"],len(campaign.CONFIGURATIONS),len(source.splitlines()),recipe["stdout_lines"]),(4,4,21,43))
        self.assertIn("sample_batch(parent,source,1979,12,1);",source)
        self.assertIn("extract_many(frag,parent_0,12);",source)
        self.assertIn("merge_fragment(joined,source,frag_0);",source)
        self.assertLess(source.index("drop(frag_0)"),source.index("sample_batch(probe"))
        self.assertEqual((len(campaign.MERGE_FIELDS),len(campaign.INPUT_FIELDS)),(76,7))
        self.assertEqual(recipe["validation_admission_bytes"],[n*campaign.MIB for n in (960,704,704)])
        self.assertTrue(all(recipe[key]==0 for key in ("pb_exports","state_exports","script_exports","warmups","preparation_children","retries","history_walks","runs_20B","fitch_jobs","spr_jobs")))
        for text in ("save(","spr(","fitch(","merge_clade("):self.assertNotIn(text,source)

    def test_direct_canonical_binding_without_history_or_native_work(self):
        with patch.object(campaign.extraction.flow,"input_binding",return_value=BINDING) as binding:
            result=campaign.input_binding(Path("canonical.pb"))
        binding.assert_called_once_with(Path("canonical.pb"))
        self.assertEqual((result["extract_node"],result["fragment_nodes"],result["fragment_leaves"]),(12,697,516))

    def test_all_four_configurations_exact_work_source_free_sample_and_ABA(self):
        reference=None
        for config in campaign.CONFIGURATIONS:
            raw=packet(config);proof=campaign.audit_stdout(raw,config,BINDING)
            self.assertEqual(len(raw["stdout"].splitlines()),43)
            self.assertEqual([int(row["graphs"]) for row in proof["inventories"]],[3,4,4,1,2,1,0])
            self.assertEqual(proof["graphs"][4][0]["handle"],"0:2")
            self.assertEqual(proof["graphs"][5],proof["graphs"][4][:1])
            comparable=campaign.comparison(proof)
            if reference is None:reference=comparable
            self.assertEqual(comparable,reference)
            self.assertEqual(set(campaign.MEASUREMENT_FIELDS)-set(campaign.measurement_row(config,raw,proof)),set())

    def test_all_fragment_work_complete_history_and_single_snapshot_checked(self):
        for key,value in (("graphs_added","2"),("source_nodes","13995"),("source_edges","13994"),("add_calls","2"),
                ("fragment_calls","0"),("fragment_successes","0"),("fragment_failures","1"),("fragment_local_nodes","697"),
                ("fragment_internal_edges","696"),("fragment_context_attachments","0"),("fragment_context_node_scans","0"),
                ("fragment_context_partition_probes","0"),("fragment_projection_edges","695"),("fragment_projection_mutations","0"),
                ("fragment_projection_shared_updates","0"),("fragment_projection_copied_builds","1"),("snapshot_calls","2"),
                ("anchored_calls","1"),("anchored_outside_node_scans","13299"),("workers_used","4"),
                ("reserved_bytes",str(1184*campaign.MIB)),("duplicate_nodes","0"),("output_mutations","1")):
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt("merge_fragment",key,value),CONFIG,BINDING)

    def test_ordered_ingestion_and_private_main_owner_lifetimes(self):
        for tag,key,value,name,occurrence in (("merge_fragment_input","source","2:1",None,0),
                ("merge_fragment_input","source","0:1",None,1),("merge_fragment_input","added","0",None,1),
                ("merge_fragment_input","problem","1",None,1),("object","budget","private","source",0),
                ("sample_job","handle","0:1","probe_0",0),("sample_batch","source","0:1","probe",0),
                ("dropped","handle","3:2","joined",0),("objects","private_reserved_bytes","1",None,0),
                ("object","private_owned_bytes","1","joined",2),("object","mutations","1","probe_0",1)):
            with self.subTest(tag=tag,key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(tag,key,value,name,occurrence),CONFIG,BINDING)

    def test_native_timers_do_not_hide_underflow_or_counter_tolerance(self):
        for tag,key,value,name in (("merge_fragment","add_attempt_ns","101",None),
                ("merge_fragment","fragment_attempt_ns","101",None),("merge_fragment","fragment_local_ns","81",None),
                ("merge_fragment","total_ns","409",None),("extract_many","atlas_total_ns","19",None),
                ("sample_batch","batch_ns","1","probe")):
            with self.subTest(tag=tag,key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt(tag,key,value,name),CONFIG,BINDING)

    def test_all_survivor_validation_work_preserved_and_strict_unsigned_schema(self):
        for key in campaign.VALIDATION_FIELDS:
            with self.subTest(key=key),self.assertRaises(ValueError):campaign.audit_stdout(corrupt("validation_job",key,"9999999","joined",1),CONFIG,BINDING)
        for value in ("-1","nan","1.0","１２",str(1<<64)):
            with self.subTest(value=value),self.assertRaises(ValueError):campaign.audit_stdout(corrupt("merge_fragment","fragment_calls",value),CONFIG,BINDING)
        for value in ("nan","inf","-1","0.000001"):
            current=packet();current["native_measurements"]["process_wall_seconds"]=value
            with self.assertRaises(ValueError):campaign.audit_stdout(current,CONFIG,BINDING)
        current=packet();campaign.audit_invocation(current,current["command"],current["stdin"])
        current["stdin_sha256"]="changed"
        with self.assertRaises(ValueError):campaign.audit_invocation(current,current["command"],current["stdin"])

    def run_main(self,root,failure=None):
        output=root/"epoch.tsv";workload=root/"larch3";runner=root/"measure";source=root/"source.pb"
        for path in (workload,runner,source):path.write_bytes(b"synthetic")
        calls=[]
        def invoked(command,runner,stdin,timeout,address_space):
            config=dict(storage=command[command.index("--storage")+1],workers=int(command[command.index("--workers")+1]))
            result=packet(config);result.update(command=command,stdin=stdin,stdin_sha256=hashlib.sha256(stdin.encode()).hexdigest());calls.append(config)
            if failure=="native":result.update(returncode=7,stderr="retained original synthetic failure")
            if failure=="checker":result["stdout"]=result["stdout"].replace("graphs_added=1","graphs_added=2",1)
            if failure=="timeout":result.update(returncode=-15,timed_out=True,stderr="retained original synthetic timeout")
            self.assertEqual((timeout,address_space),(300,256<<30));return result
        argv=["checker","--workload",str(workload),"--runner",str(runner),"--input",str(source),"--output",str(output)]
        with patch.object(sys,"argv",argv),patch.object(campaign,"archived",side_effect=lambda path:Path(path).resolve()),\
                patch.object(campaign,"build_identity",return_value={}),patch.object(campaign,"source_identity",return_value=dict(commit="synthetic",source_sha256={})),\
                patch.object(campaign,"input_binding",return_value=BINDING|dict(source=campaign.identity(source))),patch.object(campaign,"run_with_input",side_effect=invoked) as run:
            self.assertEqual(campaign.main(),1 if failure else 0);self.assertEqual(run.call_count,1 if failure else 4)
            original=Path(str(output)+".manifest.json").read_bytes()
            self.assertEqual(campaign.main(),1);self.assertEqual(run.call_count,1 if failure else 4)
            self.assertEqual(Path(str(output)+".manifest.json").read_bytes(),original)
        with gzip.open(str(output)+".runs.jsonl.gz","rt") as stream:raw=[json.loads(text) for text in stream]
        return json.loads(Path(str(output)+".manifest.json").read_text()),raw,calls

    def test_finite_main_archives_original_before_check_and_stops_first_failure(self):
        for failure in (None,"native","checker","timeout"):
            with self.subTest(failure=failure),tempfile.TemporaryDirectory() as temporary:
                root=Path(temporary);manifest,raw,calls=self.run_main(root,failure)
                self.assertEqual((manifest["raw_records"],len(raw)),(1,1) if failure else (4,4))
                self.assertEqual(manifest["status"],"failed" if failure else "complete")
                self.assertTrue(raw[0]["stdin"] and raw[0]["stdout"])
                self.assertEqual(manifest["raw_identity"],campaign.identity(Path(str(root/"epoch.tsv")+".runs.jsonl.gz")))
                if failure:self.assertTrue((root/"epoch.tsv.failure.json").exists());self.assertFalse((root/"epoch.tsv").exists())
                else:self.assertEqual(calls,campaign.CONFIGURATIONS);self.assertEqual(len((root/"epoch.tsv").read_text().splitlines()),5)


if __name__=="__main__":unittest.main()
