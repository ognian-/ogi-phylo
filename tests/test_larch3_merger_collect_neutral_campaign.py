"""Synthetic neutral packets only; no larch3 process or historical raw packet."""
import gzip
import hashlib
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools"))
import benchmark_larch3_merger_collect_neutral as campaign
from test_larch3_merger_collect_campaign import packet as strict_packet
from test_larch3_spr_min_feedback_campaign import line,mutate

prior=campaign.prior


def packet(config=None):
    # Construct NEW mock wire records, never normalize a real captured packet.
    config=config or campaign.CONFIGURATIONS[0];result=strict_packet(config)
    original=[prior.parse_response(s) for s in result["stdout"].splitlines()]
    active_ranks=[d for t,n,d in original if t=="merger_collect_rank"][:2]
    active_moves=[d for t,n,d in original if t=="merger_collect_move"][:6]
    rows=[];call=-1;rank=-1
    for tag,name,old in original:
        d=dict(old)
        if tag=="merger_collect":call+=1
        if call==1 and tag.startswith("merger_collect"):
            tag=tag.replace("merger_collect",campaign.NEUTRAL_TAG,1)
            if tag==campaign.NEUTRAL_TAG:
                d.update(selection_mode=1,alternatives_added=6,cumulative_graphs_added=19,cumulative_source_nodes=191,cumulative_source_edges=174,
                    cumulative_duplicate_nodes=150,cumulative_duplicate_edges=133,cumulative_add_calls=19,cumulative_add_successes=19,
                    cumulative_projection_edges=172,cumulative_projection_mutations=52,cumulative_projection_alleles=52,cumulative_projection_shared_updates=52)
            elif tag.endswith("_after"):d.update(nodes=23,edges=41)
            elif tag.endswith("_job"):
                d.update(publication_status=2,ranked_moves=2,working_attempted=30,working_applied=22,working_node_slots=32,working_edge_slots=97,
                    working_trial_started=22,working_trial_rolled_back=22,last_publication_ns=1000)
            elif tag.endswith("_rank"):
                rank=int(d["rank"]);d=dict(active_ranks[rank])
            elif tag.endswith("_move"):
                index=int(d["index"]);d=dict(active_moves[rank*3+index]);w=((1,2,4,1,2),(4,2,5,1,2))[rank]
                d.update(id=3+index,candidate_index=w[0],src=w[1],dst=w[2],lca=w[3],score=w[4],assigned_score=2,
                    assigned_compact_mutations=2,assigned_mutations=2,assigned_alleles=2)
        if tag=="merger" and call==1:d.update(nodes=23,edges=41)
        if tag=="merger_publish_prepared":
            d.update(nodes=23,edges=41,output_nodes=23,output_edges=41,output_mutations=22,output_alleles=22,validated_nodes=23,validated_edges=41,
                plan_hit=0,plan_built=1,plan_invalidated=1,plan_source_nodes=23,plan_source_edges=41,plan_active_edges=41,plan_mutations=22,plan_bytes=1496,
                plan_prepare_ns=100,plan_total_ns=500,plan_key_ns=20,plan_order_ns=20,plan_clade_ns=20,plan_edge_sort_ns=20,plan_mutation_count_ns=20,
                plan_clade_assignments=41,plan_sort_calls=1,plan_mutation_count_edges=41,plan_mutation_write_edges=41,plan_transfer_roots=23)
        if tag=="merger_retire":d.update(nodes=23,edges=41)
        if tag=="object" and name=="joined":d.update(nodes=23,edges=41,mutations=22)
        if tag=="validation_job" and name=="joined":
            # Validation's scientific work uses its own concrete source fields.
            for key in ("nodes","validation_nodes","nodes_checked"):
                if key in d:d[key]=23
            for key in ("edges","validation_edges","edges_checked"):
                if key in d:d[key]=41
            for key in ("mutations","alleles"):
                if key in d:d[key]=22
        if tag=="sample_min_many":d.update(minimum_source_nodes=23,minimum_source_edges=41,minimum_dp_nodes=23,minimum_dp_edges=41,minimum_dp_clades=35,minimum_payload_bytes=184)
        if tag=="sample_min_job":
            i=int(d["id"]);d.update(choice_groups=1,rng_draws=1,source_edges_examined=(11,14,11)[i])
        rows.append(line(tag,name,**d))
    script=campaign.stdin_source("/mock/source.pb")
    result.update(stdin=script,stdin_sha256=hashlib.sha256(script.encode()).hexdigest(),stdout="\n".join(rows)+"\n")
    return result


class NeutralCampaign(unittest.TestCase):
    def proof(self,p=None,c=None):return campaign.audit_stdout(p or packet(c),c or campaign.CONFIGURATIONS[0],{})

    def test_positive_shared_lifecycle_and_once_owner_histories(self):
        p=packet();a=self.proof(p);c=campaign.CONFIGURATIONS[1];b=self.proof(packet(c),c)
        self.assertEqual(campaign.comparison(a),campaign.comparison(b))
        row=campaign.measurement_row(campaign.CONFIGURATIONS[0],p,a)
        self.assertEqual(tuple(int(row[k]) for k in ("cumulative_inputs","scan_pairs","scan_queries","assigned_ranks","baseline_ingestions","rank_ingestions","final_nodes","final_edges","final_mutations")),(19,168,126,12,6,12,23,41,22))
        self.assertEqual((row["private_allocations"],row["private_copied_bytes"]),(2325,22000))
        self.assertEqual((len(p["stdout"].splitlines()),len(campaign.stdin_source("/input").splitlines())),(77,21))
        self.assertEqual((len(campaign.SUMMARY_FIELDS),len(prior.SUMMARY_FIELDS)),(100,99))

    def test_exact_new_tag_schema_and_strict_old_default(self):
        self.assertEqual(prior.audit_stdout(strict_packet(),prior.CONFIGURATIONS[0],{})["calls"][1]["summary"]["alternatives_added"],"0")
        p=packet()
        for suffix,key in (("","SUMMARY"),("_before",None),("_after",None),("_phase","PHASE"),("_view","VIEW"),("_job","JOB"),("_rank","RANK"),("_move","MOVE"),("_owner","OWNER")):
            for field in getattr(campaign,key+"_FIELDS",getattr(prior,key+"_FIELDS",())) if key else prior.retained.STATUS_FIELDS:
                with self.subTest(suffix=suffix,field=field),self.assertRaises(ValueError):self.proof(mutate(p,campaign.NEUTRAL_TAG+suffix,0,field,remove=True))
        for field,value in (("selection_mode",0),("published",1),("builder_slot",0)):
            with self.assertRaises(ValueError):self.proof(mutate(p,campaign.NEUTRAL_TAG,0,field,value))
        with self.assertRaises(ValueError):self.proof(mutate(p,"merger_collect",0,"selection_mode",1))

    def test_equal_rank_witnesses_not_profitable_or_committed(self):
        p=packet()
        for suffix,i,key,value in (("",0,"cumulative_graphs_added",22),("",0,"cumulative_source_nodes",221),("",0,"cumulative_projection_mutations",40),
            ("_job",0,"profitable_pairs",4),("_job",0,"ties",0),("_job",0,"ranked_moves",0),("_job",0,"working_trial_committed",1),
            ("_move",0,"candidate_index",7),("_move",0,"src",4),("_move",0,"score",1),("_move",0,"ua_score",1),("_move",0,"assigned_compact_mutations",5),("_move",0,"rolled_back",0),
            ("_after",0,"nodes",19)):
            with self.subTest(key=key),self.assertRaises(ValueError):self.proof(mutate(p,campaign.NEUTRAL_TAG+suffix,i,key,value))

    def test_independent_stream_and_three_optimal_source_choices(self):
        self.assertEqual(campaign.survivor_draws(),dict(raw=[16443824047552897747,15071871524804306724,2443636203354207632],choices=[1,0,2],draws=[1,1,1],probes=[11,14,11]))
        for i in range(3):
            for key,value in (("choice_groups",0),("rng_draws",0),("source_edges_examined",12)):
                with self.assertRaises(ValueError):self.proof(mutate(packet(),"sample_min_job",i,key,value))
        with self.assertRaises(ValueError):self.proof(mutate(packet(),"sample_min_many",0,"minimum_dp_clades",27))

    def test_geometry_invalidation_build_not_fake_hit(self):
        for key,value in (("plan_hit",1),("plan_built",0),("plan_invalidated",0),("plan_bytes",1495),("output_mutations",25),("plan_clade_assignments",0),("plan_mutation_count_edges",0)):
            with self.assertRaises(ValueError):self.proof(mutate(packet(),"merger_publish_prepared",0,key,value))

    def test_current_limits_workers_default_validation_and_cleanup(self):
        c=campaign.CONFIGURATIONS[1];p=packet(c)
        for tag,i,key,value in ((campaign.NEUTRAL_TAG+"_phase",0,"sampling_workers_used",3),(campaign.NEUTRAL_TAG+"_phase",0,"search_workers_used",4),
            (campaign.NEUTRAL_TAG+"_phase",0,"search_source_current_bytes",0),(campaign.NEUTRAL_TAG+"_rank",0,"assignment_workers_used",4),
            (campaign.NEUTRAL_TAG,0,"reserved_bytes",1696*campaign.MIB-1),(campaign.NEUTRAL_TAG,0,"temporary_source_current_bytes",1),
            (campaign.NEUTRAL_TAG+"_owner",0,"assigned_current_bytes",1),("objects",5,"main_owned_bytes",193),("sample_min_job",0,"handle","0:1")):
            with self.subTest(key=key),self.assertRaises(ValueError):self.proof(mutate(p,tag,i,key,value),c)
        for i,limit in ((0,800),(1,1312)):
            for delta in (-1,1):
                with self.assertRaises(ValueError):self.proof(mutate(p,"validated",i,"reserved_bytes",limit*campaign.MIB+delta),c)

    def test_literal_binding_and_recipe_before_any_mocked_child(self):
        recipe=campaign.fixed_recipe();self.assertEqual((recipe["total_ingestions"],recipe["snapshot_builds"],recipe["snapshot_hits"]),(19,3,0))
        self.assertEqual(recipe["world_costs"],[2,2,2,3,4,5,8]);self.assertEqual(recipe["rank_ingestions"],[6,6])
        self.assertEqual(hashlib.sha256(campaign.fixture_bytes()).hexdigest(),"82155a6af93ea8dc7e59e6321a291cd0b79f6318fc9b9136f2805fefa40e7647")
        with tempfile.TemporaryDirectory() as tmp,patch.object(prior,"archived",side_effect=lambda p:Path(p).resolve()):
            path=Path(tmp)/"input.pb";path.write_bytes(campaign.fixture_bytes());binding=campaign.input_binding(path)
            self.assertEqual((binding["call_minima"],binding["final_mutations"],binding["rank_ingestions"]),([5,2],22,[6,6]))
            path.write_bytes(path.read_bytes()+b"x")
            with self.assertRaises(ValueError):campaign.input_binding(path)

    def test_capture_original_raw_before_check_stop_first_no_overwrite(self):
        for failure in (0,1,2):
            with tempfile.TemporaryDirectory() as tmp:
                root=Path(tmp);binary=root/"larch3";runner=root/"runner";binary.write_bytes(b"mock");runner.write_bytes(b"mock");output=root/"epoch.tsv";calls=[]
                def run(command,runner,script,*limits):
                    c=campaign.CONFIGURATIONS[len(calls)];calls.append(c);p=packet(c);p.update(command=command,stdin=script,stdin_sha256=hashlib.sha256(script.encode()).hexdigest())
                    if len(calls)==failure:p.update(returncode=1,stderr="synthetic failure")
                    return p
                original=campaign.audit_stdout
                def audit(p,c,binding):
                    with gzip.open(str(output)+".runs.jsonl.gz","rt") as f:records=[json.loads(f.readline()) for _ in calls]
                    self.assertEqual(records[-1]["stdout"],p["stdout"]);return original(p,c,binding)
                args=["campaign","--workload",str(binary),"--runner",str(runner),"--output",str(output),"--source",str(root),"--libogi-source",str(root),"--ckit-source",str(root)]
                with patch.object(sys,"argv",args),patch.object(prior,"archived",side_effect=lambda p:Path(p).resolve()),patch.object(prior,"build_identity",return_value={}),patch.object(prior,"source_identity",return_value=dict(commit="frozen",source_sha256={})),patch.object(prior,"run_with_input",side_effect=run),patch.object(campaign,"audit_stdout",side_effect=audit):
                    self.assertEqual(campaign.main(),int(failure>0));self.assertEqual(len(calls),1 if failure==1 else 2)
                    before={p.name:p.read_bytes() for p in root.iterdir() if p.is_file()};self.assertEqual(campaign.main(),1);self.assertEqual(before,{p.name:p.read_bytes() for p in root.iterdir() if p.is_file()})
                manifest=json.loads(Path(str(output)+".manifest.json").read_text());self.assertEqual(manifest["status"],"failed" if failure else "complete")
                self.assertEqual(manifest["raw_identity"],prior.identity(Path(str(output)+".runs.jsonl.gz")));self.assertEqual(output.exists(),not failure)


if __name__=="__main__":unittest.main()
