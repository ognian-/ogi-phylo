#include "fixtures.hpp"
#include <ogi_phylo/native_grammar_literal.hpp>
#include <ogi_phylo/native_context_boundary.hpp>

namespace {
using namespace grammar_literal_original;
inline native_grammar_literal_limits limits(){return {.max_source_nodes=32,.max_source_edges=64,.max_literal_nodes=32,.max_literal_edges=64,.max_output_nodes=32,.max_output_edges=64,.max_plan_nodes=32,.max_plan_edges=64,.max_work=50000000};}
inline native_grammar_literal_port port(){return {.parent=1,.clade=0,.anchor=2};}
void exact_build(unsigned form,unsigned unary) {
  stage="literal geometry and owned plan";
  memory_budget sm{32*mib},pm{32*mib},qm{32*mib},dm{32*mib},om{32*mib},lm{32*mib};
  {
    const auto f=current(),part=local(form,unary);graph source,output;error err{};
    build_fixture(f,sm,source,err);const auto before=fingerprint(source);
    native_grammar_literal_preparation prep;native_grammar_literal_preparation_report initialized{};
    GP_CALL(prep.initialize(source,pm,qm,limits(),initialized,err));NC_CHECK(initialized.prepared&&!qm.current());
    native_grammar_literal_plan plan{dm};native_grammar_literal_plan_report planned{};
    {
      graph literal;build_fixture(part,lm,literal,err);const auto literal_before=fingerprint(literal);
      GP_CALL(prep.plan(source,literal,local_root(part),port(),plan,qm,planned,err));
      NC_CHECK(planned.completed&&planned.changed&&plan.usable()&&fingerprint(literal)==literal_before&&!qm.current());
    }
    NC_CHECK(!lm.current()); // No literal-graph borrow survives the plan.
    const auto view=plan.view();NC_CHECK(view.current==&source&&view.row_count==planned.productions&&view.row_count>0&&view.row_count<=5);
    size_t unary_rows{},hard_rows{};for(size_t r=0;r<view.row_count;++r){unary_rows+=view.rows[r].count==1;hard_rows+=view.rows[r].count==4;}
    NC_CHECK(unary_rows==unary&&hard_rows==(form==2));
    native_grammar_literal_preparation_report after_plan{};GP_CALL(prep.inspect(after_plan,err));
    NC_CHECK(after_plan.plan_calls==1&&after_plan.work==initialized.work+planned.work);
    native_grammar_literal_build_report built{};GP_CALL(prep.build(source,view,output,options(om),qm,built,err));
    NC_CHECK(built.completed&&built.changed&&built.prefix_preserved&&built.observations_preserved&&built.single_port&&built.canonical_keys_unique&&built.old_parses_preserved&&built.old_payload_preserved&&built.acyclic&&!qm.current());
    NC_CHECK(built.production_count==view.row_count&&output.nodes.size()==source.nodes.size()+view.row_count);
    prefix(f,source,output,err);old_payload(source,output);new_payload(source,output,2,err);GP_CALL(validate_genome_consistency(output,options(qm),err));
    const auto actual=graph_fixture(f,output),expected=expected_addition(f,part);
    same_language(actual,expected);NC_CHECK(unique_shapes(actual)==2);
    const auto old_value=whole(f).minimum,new_value=whole(actual).minimum,q=whole(whole_local(part)).minimum;
    NC_CHECK(new_value<=old_value&&new_value<=q);
    if(form==1)NC_CHECK(new_value==6&&new_value<old_value);else NC_CHECK(new_value==8);
    // Neither the local synthetic UA nor its nonoptimal TTT internal labels
    // supply Current payload or a fixed-exterior whole score.
    if(form==1)NC_CHECK(whole(part).minimum==4&&q==6);
    NC_CHECK(fingerprint(source)==before);
    native_grammar_literal_preparation_report after_build{};GP_CALL(prep.inspect(after_build,err));
    NC_CHECK(after_build.build_calls==1&&after_build.work==after_plan.work+built.work&&after_build.work<=limits().max_work);
    plan.reset();prep.reset();
  }
  NC_CHECK(!sm.current()&&!pm.current()&&!qm.current()&&!dm.current()&&!om.current()&&!lm.current());
}
void represented_and_zero_row() {
  stage="complete Current extras and zero-row attachment";
  for(unsigned attached=0;attached<2;++attached){
    memory_budget sm{32*mib},pm{32*mib},qm{32*mib},dm{32*mib},om{32*mib},lm{32*mib};
    {
      const auto f=foreign(true,false,attached),part=local(1);graph source,literal,output;error err{};
      build_fixture(f,sm,source,err);build_fixture(part,lm,literal,err);const auto before=fingerprint(source);
      native_grammar_literal_preparation prep;native_grammar_literal_preparation_report init{};GP_CALL(prep.initialize(source,pm,qm,limits(),init,err));
      native_grammar_literal_plan plan{dm};native_grammar_literal_plan_report pr{};GP_CALL(prep.plan(source,literal,local_root(part),port(),plan,qm,pr,err));
      const auto v=plan.view();NC_CHECK(pr.completed&&v.row_count==0&&v.root.current==12&&v.root.row==native_grammar_literal_none&&pr.reused_subtrees>0);
      NC_CHECK(pr.changed==!attached);
      native_grammar_literal_build_report br{};GP_CALL(prep.build(source,v,output,options(om),qm,br,err));
      NC_CHECK(br.completed&&br.changed==!attached&&br.production_count==0&&!qm.current());
      if(attached){NC_CHECK(output.nodes.size()==0&&output.edges.size()==0&&!om.current());same_language(f,graph_fixture(f,source));}
      else {
        NC_CHECK(br.added_nodes==0&&br.added_edges==1&&br.old_parses_preserved&&br.old_payload_preserved&&br.acyclic);
        prefix(f,source,output,err);old_payload(source,output);auto expected=f;add(expected,1,12,0);same_language(graph_fixture(f,output),expected);
        // Both the literal direct-a realization and the retained unary-a OR
        // alternative must occur through the newly attached complete family.
        NC_CHECK(unique_shapes(graph_fixture(f,output))==5);
      }
      NC_CHECK(fingerprint(source)==before);plan.reset();prep.reset();
    }
    NC_CHECK(!sm.current()&&!pm.current()&&!qm.current()&&!dm.current()&&!om.current()&&!lm.current());
  }
}
void mapping_negatives() {
  stage="exact regional observation mapping";
  memory_budget sm{32*mib},pm{32*mib},qm{32*mib},dm{32*mib},lm{32*mib};
  {
    const auto f=current();graph source;error err{};build_fixture(f,sm,source,err);const auto before=fingerprint(source);
    native_grammar_literal_preparation prep;native_grammar_literal_preparation_report init{};GP_CALL(prep.initialize(source,pm,qm,limits(),init,err));
    native_grammar_literal_plan plan{dm};
    for(unsigned which=0;which<7;++which){
      auto part=which==5?current():local(1);size_t root=which==5?1:local_root(part);
      if(which==0)part.names[leaf_named(part,"a")]="wrong";
      if(which==1)part.states[leaf_named(part,"a")]="CAG";
      if(which==2)part.reference="TTG";
      if(which==4)root=2; // A complete smaller subtree is still the wrong scope.
      graph literal;build_fixture(part,lm,literal,err);
      if(which==3)literal.strings[literal.reference_id.offset]='x';
      if(which==6){auto& leaf=literal.nodes[leaf_named(part,"a")];leaf.sample_count=0;leaf.compat_sample_present=false;}
      native_grammar_literal_plan_report pr{};pr.blocker_node=0;pr.blocker_origin=0;
      NC_CHECK(!prep.plan(source,literal,root,port(),plan,qm,pr,err)&&!plan.usable()&&!pr.completed&&!qm.current());
      NC_CHECK(pr.blocker_node==native_grammar_literal_none&&pr.blocker_origin==native_grammar_literal_none);
      if(which==6)NC_CHECK(err.code==errc::unsupported&&pr.refusal==native_grammar_literal_refusal::unsupported_observation);
      else NC_CHECK(err.code==errc::invalid_graph&&pr.refusal==native_grammar_literal_refusal::incompatible_region);
    }
    // A full endpoint graph is permitted when only the exact proper subtree
    // is consumed. Its unrelated exterior does not widen the local leaf set.
    graph endpoint;const auto whole_part=whole_local(local(1));build_fixture(whole_part,lm,endpoint,err);
    native_grammar_literal_plan_report pr{};GP_CALL(prep.plan(source,endpoint,2,port(),plan,qm,pr,err));NC_CHECK(plan.usable()&&pr.completed);
    pr.blocker_node=0;NC_CHECK(!prep.plan(source,endpoint,2,port(),plan,pm,pr,err));
    NC_CHECK(!plan.usable()&&err.code==errc::invalid_graph&&pr.blocker_node==native_grammar_literal_none);
    NC_CHECK(fingerprint(source)==before);plan.reset();prep.reset();
  }
  NC_CHECK(!sm.current()&&!pm.current()&&!qm.current()&&!dm.current()&&!lm.current());
}
void canonical_and_caps() {
  stage="specific canonical refusals and paid caps";
  for(unsigned which=0;which<3;++which){
    memory_budget sm{32*mib},pm{32*mib},qm{32*mib},dm{32*mib},lm{32*mib};
    {
      const auto f=which==0?foreign(true,true):current(),part=local(1,which==1?2:0);graph source,literal;error err{};
      build_fixture(f,sm,source,err);build_fixture(part,lm,literal,err);
      auto cap=limits();if(which==2)cap.max_plan_nodes=1;
      native_grammar_literal_preparation prep;native_grammar_literal_preparation_report init{};GP_CALL(prep.initialize(source,pm,qm,cap,init,err));
      native_grammar_literal_plan plan{dm};native_grammar_literal_plan_report pr{};
      NC_CHECK(!prep.plan(source,literal,local_root(part),port(),plan,qm,pr,err)&&!plan.usable()&&!pr.completed&&!qm.current());
      if(which==0){NC_CHECK(err.code==errc::unsupported&&pr.refusal==native_grammar_literal_refusal::insufficient_current_family&&pr.blocker_node<source.nodes.size()&&pr.blocker_origin<literal.nodes.size());}
      if(which==1)NC_CHECK(err.code==errc::unsupported&&pr.refusal==native_grammar_literal_refusal::repeated_literal_identity&&pr.blocker_node==native_grammar_literal_none);
      if(which==2)NC_CHECK(err.code==errc::resource_limit&&pr.refusal==native_grammar_literal_refusal::capacity);
      native_grammar_literal_preparation_report paid{};GP_CALL(prep.inspect(paid,err));NC_CHECK(paid.work==init.work+pr.work&&paid.work<=cap.max_work&&paid.plan_calls==1);
      prep.reset();plan.reset();
    }
    NC_CHECK(!sm.current()&&!pm.current()&&!qm.current()&&!dm.current()&&!lm.current());
  }
  memory_budget sm{32*mib},pm{32*mib},qm{32*mib},dm{32*mib},lm{32*mib};
  {
    graph source,literal;error err{};build_fixture(current(),sm,source,err);const auto part=local(1);build_fixture(part,lm,literal,err);
    native_grammar_literal_preparation prep;native_grammar_literal_preparation_report init{};GP_CALL(prep.initialize(source,pm,qm,limits(),init,err));
    native_grammar_literal_plan plan{dm};native_grammar_literal_plan_report pr{};
    NC_CHECK(!prep.plan(source,literal,1,port(),plan,qm,pr,err,{},1)&&err.code==errc::resource_limit&&!plan.usable()&&pr.work<=1);
    native_grammar_literal_preparation_report paid{};GP_CALL(prep.inspect(paid,err));NC_CHECK(paid.work==init.work+pr.work);
    const auto charged=paid.work;GP_CALL(prep.plan(source,literal,1,port(),plan,qm,pr,err));GP_CALL(prep.inspect(paid,err));NC_CHECK(paid.work==charged+pr.work&&paid.plan_calls==2);
    plan.reset();prep.reset();
  }
  NC_CHECK(!sm.current()&&!pm.current()&&!qm.current()&&!dm.current()&&!lm.current());
}
void resolved_guards() {
  stage="resolved descriptor validation without replanning";
  memory_budget sm{32*mib},pm{32*mib},qm{32*mib},dm{32*mib},lm{32*mib},cm{32*mib};
  {
    const auto f=current(),part=local(1);graph source,literal,clone;error err{};build_fixture(f,sm,source,err);build_fixture(part,lm,literal,err);build_fixture(f,cm,clone,err);
    native_grammar_literal_preparation prep;native_grammar_literal_preparation_report init{};GP_CALL(prep.initialize(source,pm,qm,limits(),init,err));
    native_grammar_literal_plan plan{dm};native_grammar_literal_plan_report pr{};GP_CALL(prep.plan(source,literal,1,port(),plan,qm,pr,err));
    const auto good=plan.view();NC_CHECK(good.row_count<128&&good.child_count<64&&good.witness_count&&good.witness_count<=64);
    native_grammar_literal_row rows[128]{};native_grammar_literal_ref children[64]{};native_grammar_literal_witness witnesses[64]{};
    for(size_t i=0;i<good.row_count;++i)rows[i]=good.rows[i];for(size_t i=0;i<good.child_count;++i)children[i]=good.children[i];for(size_t i=0;i<good.witness_count;++i)witnesses[i]=good.witnesses[i];
    // Historical edge IDs are diagnostics; the actual resolved tuple controls.
    for(size_t i=0;i<good.witness_count;++i)witnesses[i].captured=native_grammar_literal_none;
    {memory_budget om{32*mib};{graph output;auto v=good;v.witnesses=witnesses;native_grammar_literal_build_report br{};GP_CALL(prep.build(source,v,output,options(om),qm,br,err));same_language(graph_fixture(f,output),expected_addition(f,part));}NC_CHECK(!om.current());}
    for(unsigned which=0;which<7;++which){
      auto v=good;v.rows=rows;v.children=children;v.witnesses=witnesses;
      for(size_t i=0;i<good.row_count;++i)rows[i]=good.rows[i];for(size_t i=0;i<good.child_count;++i)children[i]=good.children[i];for(size_t i=0;i<good.witness_count;++i)witnesses[i]=good.witnesses[i];
      if(which==0)v.current=&clone;
      if(which==1)witnesses[0].child=source.nodes.size();
      if(which==2)rows[0].first=1;
      if(which==3){children[0].current=5;children[0].row=0;}
      if(which==4){const auto at=good.row_count;rows[at]={.origin=99,.first=good.child_count,.count=1};children[good.child_count]={.current=5};v.row_count++;v.child_count++;}
      if(which==5){children[0]={.row=0};}
      if(which==6)witnesses[0].child=9; // Valid ID, absent required tuple.
      memory_budget om{32*mib};{graph output;native_grammar_literal_build_report br{};NC_CHECK(!prep.build(source,v,output,options(om),qm,br,err)&&!br.completed&&!qm.current());if(which==6)NC_CHECK(err.code==errc::unsupported&&br.refusal==native_grammar_literal_refusal::incompatible_region);else NC_CHECK(err.code==errc::invalid_graph);}NC_CHECK(!om.current());
    }
    // Exact epoch identity also applies to planning, despite equal graph bytes.
    NC_CHECK(!prep.plan(clone,literal,1,port(),plan,qm,pr,err)&&!plan.usable()&&err.code==errc::invalid_graph);
    prep.reset();plan.reset();
  }
  NC_CHECK(!sm.current()&&!pm.current()&&!qm.current()&&!dm.current()&&!lm.current()&&!cm.current());
  memory_budget s2{32*mib},p2{32*mib},q2{32*mib},o2{32*mib};
  {
    graph source,output;error err{};build_fixture(with_unary_port(),s2,source,err);native_grammar_literal_preparation prep;native_grammar_literal_preparation_report init{};GP_CALL(prep.initialize(source,p2,q2,limits(),init,err));
    const native_grammar_literal_witness witness{.parent=11,.child=2,.clade=0,.captured=10};
    native_grammar_literal_view cyclic{.current=&source,.port={11,0,2},.root={.current=11},.witnesses=&witness,.witness_count=1};
    native_grammar_literal_build_report br{};NC_CHECK(!prep.build(source,cyclic,output,options(o2),q2,br,err));NC_CHECK(err.code==errc::unsupported&&br.refusal==native_grammar_literal_refusal::forbidden_ancestor&&!br.completed&&!q2.current());prep.reset();
  }
  NC_CHECK(!s2.current()&&!p2.current()&&!q2.current()&&!o2.current());
}
void coherent_maps() {
  stage="one coherent whole membership map and actual carrier";
  memory_budget sm{32*mib},wm{32*mib},pm{32*mib},qm{32*mib},mm{32*mib},cm{32*mib},nm{32*mib};
  {
    const auto f=foreign(),w=current();graph source,witness,clone,nonmember;error err{};
    build_fixture(f,sm,source,err);auto labels=w;labels.states[1]="TTT";build_fixture(labels,wm,witness,err);build_fixture(labels,cm,clone,err);build_fixture(whole_local(local(1)),nm,nonmember,err);
    const auto before=fingerprint(source);native_grammar_literal_preparation prep;native_grammar_literal_preparation_report init{};GP_CALL(prep.initialize(source,pm,qm,limits(),init,err));
    native_grammar_literal_witness_map map{mm};native_grammar_literal_witness_report mr{};GP_CALL(prep.capture_witness(source,witness,map,qm,mr,err));
    NC_CHECK(mr.completed&&mr.member&&mr.maps_ready&&mr.observations_verified&&map.usable()&&map.node_count()==witness.nodes.size()&&map.edge_count()==witness.edges.size()&&!qm.current());
    NC_CHECK(map.nodes()[witness.root]==source.root);
    uint64_t selected{};for(size_t e=0;e<witness.edges.size();++e){const auto se=map.edges()[e];NC_CHECK(se<source.edges.size()&&!has(selected,se));selected|=uint64_t{1}<<se;const auto& a=witness.edges[e];const auto& b=source.edges[se];NC_CHECK(b.parent==map.nodes()[a.parent]&&b.child==map.nodes()[a.child]);}
    const auto all=whole(f);bool actual_parse=false;for(size_t i=0;i<all.count;++i)if(all.trees[i].edges==selected)actual_parse=true;NC_CHECK(actual_parse);
    NC_CHECK(same_topology(::grammar_endpoint_original::topology(f,selected),::grammar_endpoint_original::topology(w,whole(w).trees[0].edges)));
    native_grammar_literal_port p{};GP_CALL(map.port(source,witness,2,p,err));
    size_t incoming=witness.edges.size();for(size_t e=0;e<witness.edges.size();++e)if(witness.edges[e].child==2){NC_CHECK(incoming==witness.edges.size());incoming=e;}NC_CHECK(incoming<witness.edges.size());
    const auto& edge=source.edges[map.edges()[incoming]];NC_CHECK(p.parent==edge.parent&&p.clade==edge.clade&&p.anchor==edge.child);
    // The other same-name region is present, but its binary exterior cannot
    // display W's hard three-way exterior. No independent clade lookup suffices.
    NC_CHECK(p.parent!=11&&p.anchor!=12);
    NC_CHECK(!map.port(source,clone,2,p,err)&&err.code==errc::invalid_graph);
    NC_CHECK(!map.port(clone,witness,2,p,err)&&err.code==errc::invalid_graph);
    NC_CHECK(!map.port(source,witness,1,p,err)&&!map.port(source,witness,5,p,err));
    GP_CALL(prep.capture_witness(source,nonmember,map,qm,mr,err));NC_CHECK(mr.completed&&!mr.member&&!mr.maps_ready&&!map.usable());
    GP_CALL(prep.capture_witness(source,witness,map,qm,mr,err));NC_CHECK(map.usable());
    NC_CHECK(!prep.capture_witness(source,witness,map,qm,mr,err,{},1)&&!map.usable()&&!mr.completed&&err.code==errc::resource_limit&&mr.work<=1);
    // Wrong observations are invalid admission, rather than a completed
    // topology-only negative. Use a valid independent immutable wrong TREE.
    {memory_budget badm{32*mib};graph bad;auto badf=w;badf.states[5]="CCG";build_fixture(badf,badm,bad,err);NC_CHECK(!prep.capture_witness(source,bad,map,qm,mr,err)&&!map.usable()&&err.code==errc::invalid_graph);}
    native_grammar_literal_preparation_report paid{};GP_CALL(prep.inspect(paid,err));NC_CHECK(paid.work<=limits().max_work&&paid.work>=init.work&&fingerprint(source)==before);map.reset();prep.reset();
  }
  NC_CHECK(!sm.current()&&!wm.current()&&!pm.current()&&!qm.current()&&!mm.current()&&!cm.current()&&!nm.current());
}
struct local_copy {
  memory_budget& memory;buffer<native_context_node> nodes;native_context_local_topology topology{};
  native_context_owned_response& response;native_context_response_copy_report response_report{};
  uint64_t copied_work{};bool topology_ready{},response_ready{};
  local_copy(memory_budget& m,native_context_owned_response& r):memory{m},nodes{m},response{r}{}
  static bool receive(void* opaque,const native_context_local_batch& batch,error& err) noexcept {
    auto& self=*static_cast<local_copy*>(opaque);NC_CHECK(batch.count==1&&batch.rows&&batch.rows[0].node_count<=32);
    const auto& row=batch.rows[0];if(!self.nodes.resize(row.node_count,err))return false;
    for(size_t i=0;i<row.node_count;++i)self.nodes[i]=row.nodes[i];
    self.memory.note_copy(row.node_count*sizeof(native_context_node));self.copied_work+=row.node_count;
    self.topology=row;self.topology.nodes=self.nodes.data();self.topology_ready=true;return true;
  }
  static bool receive_response(void* opaque,const native_context_response_view& view,error& err) noexcept {
    auto& self=*static_cast<local_copy*>(opaque);NC_CHECK(view.class_count==2&&view.original_columns==3&&view.site_count==3&&view.site_classes);
    if(!self.response.copy(view,1000000,16,self.response_report,err))return false;
    self.response_ready=true;return true;
  }
};
void copied_local_response() {
  stage="joined lease copy, complete original response and retirement";
  native_context_owned_response copied_response{mib};
  memory_budget wm{32*mib},sharedm{32*mib},bm{32*mib},qm{32*mib},searchm{32*mib},scratch{32*mib},copym{mib},lm{32*mib};
  {
    const auto f=current();graph witness;error err{};build_fixture(f,wm,witness,err);const auto before=fingerprint(witness);
    native_context_witness shared;native_context_witness_report sr{};GP_CALL(shared.initialize(witness,sharedm,qm,{.max_nodes=32,.max_classes=16,.max_work=50000000},sr,err));
    native_context_boundary boundary;native_context_boundary_report br{};GP_CALL(boundary.initialize(shared,2,bm,qm,{.max_nodes=32,.max_target_leaves=8,.max_classes=16,.max_work=50000000},br,err));
    local_copy consumer{copym,copied_response};native_context_limits search{};search.engine=native_context_engine::full;search.starts=1;search.rounds=16;search.max_target_leaves=8;search.max_nodes=32;search.max_classes=16;search.max_work=50000000;search.max_trials=100000;search.max_accepts=1000;search.outcomes.max_count=1;
    native_context_local_policy policy{};policy.sink=local_copy::receive;policy.context=&consumer;policy.capture.max_candidates=0;policy.response_capture.sink=local_copy::receive_response;policy.response_capture.context=&consumer;policy.response_capture.limits={.owner_bytes=mib,.scratch_bytes=mib,.max_work=1000000,.max_masks=16,.max_classes=16};
    native_context_local_report report{};GP_CALL(boundary.search_local(searchm,scratch,search,{},policy,report,err));
    NC_CHECK(report.local_ready&&report.sink_succeeded&&report.primary_q==6&&report.search.completed&&report.search.starts[0].complete_neighborhood&&!report.search.published&&!report.search.whole_verified&&!searchm.current()&&!scratch.current());
    NC_CHECK(consumer.topology_ready&&consumer.response_ready&&consumer.copied_work&&consumer.topology.contextual_total==6);
    NC_CHECK(report.response_capture.completed&&report.response_capture.owners_retired&&!report.response_capture.owner_current_bytes&&!report.response_capture.scratch_current_bytes);
    NC_CHECK(consumer.response_report.completed&&consumer.response_report.work&&consumer.response_report.current_bytes<=consumer.response_report.limit_bytes&&copied_response.usable());
    // Materialize after the joined callbacks and search leases have retired.
    graph materialized;native_context_local_materialization_report mr{};GP_CALL(boundary.materialize_local_topology(consumer.topology,materialized,options(lm),qm,50000000,mr,err));NC_CHECK(mr.materialized&&mr.observations_verified&&!qm.current());
    const auto local_graph=graph_fixture(f,materialized);const auto all=whole(local_graph);NC_CHECK(all.count==1&&all.minimum==4&&all.minimum!=consumer.topology.contextual_total);
    size_t root=local_graph.node_count;for(size_t e=0;e<local_graph.edge_count;++e)if(local_graph.edges[e].parent==0){NC_CHECK(root==local_graph.node_count);root=local_graph.edges[e].child;}NC_CHECK(root<local_graph.node_count);
    const auto exact=profile(local_graph,descendants(local_graph,all.trees[0].edges,root),root);NC_CHECK(exact.base==copied_response.weighted_inside());
    const auto* cells=copied_response.cells();const auto* sites=copied_response.site_classes();NC_CHECK(copied_response.original_columns()==3&&copied_response.class_count()==2&&sites[0]==sites[1]&&sites[0]!=sites[2]);
    uint64_t weights{};for(size_t c=0;c<copied_response.class_count();++c){const auto& cell=cells[c];NC_CHECK(cell.original_class==c&&cell.representative_site>=1&&cell.representative_site<=3&&cell.reference==base('G')&&cell.mask==exact.masks[cell.representative_site-1]);weights+=cell.weight;size_t occurrences{};for(size_t site=0;site<3;++site){NC_CHECK(sites[site]<2);if(sites[site]==c){++occurrences;NC_CHECK(exact.masks[site]==cell.mask);}}NC_CHECK(occurrences==cell.weight);}
    NC_CHECK(weights==3&&exact.masks[2]==4&&fingerprint(witness)==before);
    boundary.reset();shared.reset();
  }
  NC_CHECK(!wm.current()&&!sharedm.current()&&!bm.current()&&!qm.current()&&!searchm.current()&&!scratch.current()&&!copym.current()&&!lm.current());
  // The copied numeric payload survives every input, boundary and topology.
  NC_CHECK(copied_response.usable()&&copied_response.original_columns()==3&&copied_response.weighted_inside()==2);copied_response.reset();NC_CHECK(!copied_response.usable());
}
} // namespace
int main(){controls();exact_build(1,0);exact_build(1,1);exact_build(2,0);represented_and_zero_row();mapping_negatives();canonical_and_caps();resolved_guards();coherent_maps();copied_local_response();puts("native literal Original controls passed");}
