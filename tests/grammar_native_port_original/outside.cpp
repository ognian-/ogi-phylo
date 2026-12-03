#include "fixtures.hpp"
namespace {
using namespace grammar_port_test;
void row_checks(harness& h,native_grammar_outside& outside,const port_oracle& truth,const native_grammar_outside_report& report){
 auto& err=h.err;dag_fitch_chart_pattern_descriptor desc[max_sites]{};const auto count=patterns(h.inside,desc,err);uint64_t weights{};for(size_t p=0;p<count;++p)weights+=desc[p].weight;NC_CHECK(weights==h.f.sites());
 NC_CHECK(report.target_rows==truth.context_count);bool matched[16]{};
 for(uint64_t r=0;r<report.target_rows;++r){native_grammar_outside_row row{};GP_CALL(outside.inspect_row(r,row,err));NC_CHECK(row.ordinal==r);
  uint64_t list[max_edges]{};size_t copied{};GP_CALL(outside.copy_context_edges(r,0,list,max_edges,copied,err));NC_CHECK(copied==row.context_edges);const auto selected=edge_mask(list,copied,h.f.edge_count);
  bool actual=false;for(size_t t=0;t<truth.whole.count;++t){const auto& tree=truth.whole.trees[t];for(size_t e=0;e<h.f.edge_count;++e)if(has(tree.edges,e)&&h.f.edges[e].parent==1&&h.f.edges[e].clade==0){const auto local=descendants(h.f,tree.edges,h.f.edges[e].child);actual|=(tree.edges&~(local|(uint64_t{1}<<e)))==selected;}}
  NC_CHECK(actual);const auto independent=enumerate_profile(h.f,selected,1);NC_CHECK(independent.base==row.baseline);
  dag_fitch_chart_profile_cell cells[max_sites]{};GP_CALL(outside.copy_profile(r,0,cells,max_sites,copied,err));NC_CHECK(copied==count);
  for(size_t p=0;p<count;++p){NC_CHECK(cells[p].pattern==desc[p].pattern&&cells[p].weight==desc[p].weight&&cells[p].reference==desc[p].reference&&cells[p].representative_site==desc[p].representative_site);NC_CHECK(cells[p].mask==independent.masks[desc[p].representative_site-1]);}
  bool found=false;for(size_t k=0;k<truth.context_count;++k)if(same_profile(independent,truth.contexts[k].profile,h.f.sites())){NC_CHECK(!matched[k]);matched[k]=true;found=true;}NC_CHECK(found);
 }
 for(size_t c=0;c<truth.candidate_count;++c){uint8_t masks[max_sites]{};compressed_masks(truth.candidates[c].profile,desc,count,masks);native_grammar_outside_query q{};
  GP_CALL(outside.query(h.source,h.source,h.inside,truth.candidates[c].profile.base,masks,count,q,err));NC_CHECK(q.complete&&q.exact&&q.lower_available&&q.upper_available&&q.lower_bound==truth.candidates[c].minimum&&q.upper_bound==truth.candidates[c].minimum&&q.row<report.target_rows);}
 dag_fitch_chart_profile_cell sentinel{};sentinel.pattern=999;size_t copied=777;NC_CHECK(!outside.copy_profile(0,count+1,&sentinel,1,copied,err)&&sentinel.pattern==999&&copied==777);
 NC_CHECK(!outside.copy_profile(0,0,nullptr,1,copied,err)&&copied==777);GP_CALL(outside.copy_profile(0,count,nullptr,0,copied,err));NC_CHECK(!copied);
 native_grammar_outside_row row{};GP_CALL(outside.inspect_row(0,row,err));uint64_t edge=999;copied=777;NC_CHECK(!outside.copy_context_edges(0,row.context_edges+1,&edge,1,copied,err)&&edge==999&&copied==777);GP_CALL(outside.copy_context_edges(0,row.context_edges,nullptr,0,copied,err));NC_CHECK(!copied);
}
void score_only_checks(harness& h,native_grammar_outside& with_context,const port_oracle& truth,
                       const native_grammar_outside_report& original){
 auto& err=h.err;
 memory_budget owner{32*mib};native_grammar_outside outside;native_grammar_outside_report report{};
 auto limits=outside_limits();limits.retain_context_edges=false;limits.max_context_edges=1;
 GP_CALL(outside.initialize(h.source,h.source,h.inside,{1,0},owner,h.scratch,limits,report,err));
 NC_CHECK(original.context_edges_retained&&original.context_edges>limits.max_context_edges);
 NC_CHECK(report.completed&&!report.context_edges_retained&&!report.context_edges);
 NC_CHECK(report.rows==original.rows&&report.target_rows==original.target_rows&&report.products==original.products);
 NC_CHECK(report.deduplicated==original.deduplicated&&report.mask_cells==original.mask_cells&&report.work<original.work);
 dag_fitch_chart_pattern_descriptor desc[max_sites]{};const auto count=patterns(h.inside,desc,err);
 for(size_t c=0;c<truth.candidate_count;++c){
  uint8_t masks[max_sites]{};compressed_masks(truth.candidates[c].profile,desc,count,masks);
  const auto baseline=truth.candidates[c].profile.base;native_grammar_outside_query a{},b{};
  GP_CALL(with_context.query(h.source,h.source,h.inside,baseline,masks,count,a,err));
  GP_CALL(outside.query(h.source,h.source,h.inside,baseline,masks,count,b,err));
  NC_CHECK(a.exact&&b.exact&&b.lower_bound==a.lower_bound&&b.upper_bound==a.upper_bound&&b.row==a.row);
 }
 native_grammar_outside_row row{};GP_CALL(outside.inspect_row(0,row,err));NC_CHECK(!row.context_edges);
 uint64_t edge=999;size_t copied=777;
 NC_CHECK(!outside.copy_context_edges(0,0,&edge,1,copied,err)&&err.code==errc::unsupported&&edge==999&&copied==777);
 outside.reset();NC_CHECK(!owner.current()&&!h.scratch.current());
}
void exact_cases(){
 for(unsigned kind=0;kind<3;++kind){stage="outside-independent-whole-cases";harness h{kind==1?coherent_outside():weighted_outside(kind==2)};auto& err=h.err;const auto original=fingerprint(h.source);const auto truth=enumerate_port(h.f,{1,0});NC_CHECK(truth.context_count==2&&truth.candidate_count==2);
  NC_CHECK(truth.whole.minimum==(kind==2?6u:7u));if(kind==1)NC_CHECK(truth.whole.independent_site_minimum==6);else{NC_CHECK(truth.candidates[0].profile.base==3&&truth.candidates[1].profile.base==3);bool seven=false,nine=false;for(size_t c=0;c<2;++c){seven|=truth.candidates[c].minimum==7;nine|=truth.candidates[c].minimum==9;}NC_CHECK(seven&&nine);if(kind==2)for(size_t c=0;c<2;++c)NC_CHECK((truth.candidates[c].minimum<6?truth.candidates[c].minimum:6)==6);}
  memory_budget owner{32*mib};native_grammar_outside outside;native_grammar_outside_report report{};GP_CALL(outside.initialize(h.source,h.source,h.inside,{1,0},owner,h.scratch,outside_limits(),report,err));NC_CHECK(report.completed&&report.initialized&&report.original_columns==h.f.sites());row_checks(h,outside,truth,report);score_only_checks(h,outside,truth,report);NC_CHECK(fingerprint(h.source)==original&&!h.scratch.current());outside.reset();NC_CHECK(!owner.current());
 }
}
void caps_and_cancel(){
 stage="outside-partial-caps-and-query-cap";harness h{weighted_outside()};auto& err=h.err;const auto truth=enumerate_port(h.f,{1,0});dag_fitch_chart_pattern_descriptor desc[max_sites]{};const auto count=patterns(h.inside,desc,err);uint8_t masks[max_sites]{};compressed_masks(truth.candidates[0].profile,desc,count,masks);size_t incomplete{},attained{},unknown{};
 for(uint64_t cap=1;cap<=32;++cap){memory_budget owner{32*mib};native_grammar_outside outside;auto limits=outside_limits();limits.max_rows=cap;native_grammar_outside_report report{};GP_CALL(outside.initialize(h.source,h.source,h.inside,{1,0},owner,h.scratch,limits,report,err));NC_CHECK(report.rows<=cap&&report.work<=limits.max_work);
  if(!report.completed){++incomplete;NC_CHECK(report.stop==native_grammar_outside_stop::row_limit);if(report.target_rows){native_grammar_outside_query q{};GP_CALL(outside.query(h.source,h.source,h.inside,truth.candidates[0].profile.base,masks,count,q,err));NC_CHECK(!q.complete&&!q.exact&&q.lower_available&&q.lower_bound==0);if(q.upper_available){++attained;NC_CHECK(q.upper_bound>=truth.candidates[0].minimum);}}else{++unknown;native_grammar_outside_query q{};const bool ok=outside.query(h.source,h.source,h.inside,truth.candidates[0].profile.base,masks,count,q,err);(void)ok;NC_CHECK(!q.complete&&!q.exact&&!q.upper_available);if(q.lower_available)NC_CHECK(q.lower_bound==0);}}
  outside.reset();NC_CHECK(!owner.current()&&!h.scratch.current());
 }NC_CHECK(incomplete&&attained&&unknown);
 {memory_budget owner{32*mib};native_grammar_outside outside;native_grammar_outside_report report{};GP_CALL(outside.initialize(h.source,h.source,h.inside,{1,0},owner,h.scratch,outside_limits(),report,err));NC_CHECK(report.completed);native_grammar_outside_query q{};
  GP_CALL(outside.query(h.source,h.source,h.inside,truth.candidates[0].profile.base,masks,count,q,err,{},1));NC_CHECK(!q.complete&&!q.exact&&q.stop==native_grammar_outside_stop::work_limit);if(q.upper_available)NC_CHECK(q.upper_bound>=truth.candidates[0].minimum);if(q.lower_available)NC_CHECK(q.lower_bound<=truth.candidates[0].minimum);
 }
 {memory_budget owner{32*mib};native_grammar_outside outside;native_grammar_outside_report report{};ogi::stop_source stop;NC_CHECK(stop.request_stop());NC_CHECK(!outside.initialize(h.source,h.source,h.inside,{1,0},owner,h.scratch,outside_limits(),report,err,stop.get_token())&&report.cancelled&&!report.completed);outside.reset();NC_CHECK(!owner.current()&&!h.scratch.current());}
 {memory_budget owner{1};native_grammar_outside outside;native_grammar_outside_report report{};NC_CHECK(!outside.initialize(h.source,h.source,h.inside,{1,0},owner,h.scratch,outside_limits(),report,err));outside.reset();NC_CHECK(!owner.current()&&!h.scratch.current());}
}
void stale_and_invalid(){
 stage="outside-clone-reset-incarnation-and-invalid-queries";harness h{weighted_outside()};auto& err=h.err;const auto before=fingerprint(h.source);const auto truth=enumerate_port(h.f,{1,0});dag_fitch_chart_pattern_descriptor desc[max_sites]{};const auto count=patterns(h.inside,desc,err);uint8_t masks[max_sites]{};compressed_masks(truth.candidates[0].profile,desc,count,masks);
 memory_budget owner{32*mib},clone_memory{32*mib};graph clone;build_fixture(h.f,clone_memory,clone,err);native_grammar_outside outside;native_grammar_outside_report report{};GP_CALL(outside.initialize(h.source,h.source,h.inside,{1,0},owner,h.scratch,outside_limits(),report,err));native_grammar_outside_query q{};
 NC_CHECK(!outside.query(clone,clone,h.inside,truth.candidates[0].profile.base,masks,count,q,err)&&q.stop==native_grammar_outside_stop::stale&&!q.exact);
 q={};NC_CHECK(!outside.query(h.source,clone,h.inside,truth.candidates[0].profile.base,masks,count,q,err)&&q.stop==native_grammar_outside_stop::stale);
 q={};NC_CHECK(!outside.query(h.source,h.source,h.inside,0,masks,count+1,q,err));uint8_t invalid[max_sites]{};q={};NC_CHECK(!outside.query(h.source,h.source,h.inside,0,invalid,count,q,err));q={};NC_CHECK(!outside.query(h.source,h.source,h.inside,UINT64_MAX,masks,count,q,err));
 ogi::stop_source stop;NC_CHECK(stop.request_stop());q={};NC_CHECK(!outside.query(h.source,h.source,h.inside,truth.candidates[0].profile.base,masks,count,q,err,stop.get_token())&&q.cancelled&&!q.exact);
 const auto incarnation=h.inside.incarnation();h.inside.reset();NC_CHECK(h.inside.incarnation()!=incarnation);dag_fitch_chart_metrics m{};GP_CALL(h.inside.initialize(h.source,h.source,h.inside_memory,h.scratch,chart_limits(),m,err));GP_CALL(h.inside.solve(h.scratch,m,err));NC_CHECK(m.completed&&m.optimal);q={};NC_CHECK(!outside.query(h.source,h.source,h.inside,truth.candidates[0].profile.base,masks,count,q,err)&&q.stop==native_grammar_outside_stop::stale&&!q.exact);
 const native_grammar_port bad_ports[]{{0,0},{1,99},{10,0}};for(const auto port:bad_ports){memory_budget other{32*mib};native_grammar_outside bad;native_grammar_outside_report r{};NC_CHECK(!bad.initialize(h.source,h.source,h.inside,port,other,h.scratch,outside_limits(),r,err));bad.reset();NC_CHECK(!other.current());}
 NC_CHECK(fingerprint(h.source)==before&&!h.scratch.current());
}
void follow_state(const dag_fitch_chart& chart,const fixture& f,uint64_t state,uint64_t& selected,error& err){
 dag_fitch_chart_choice_row choices[max_edges]{};size_t count{};GP_CALL(chart.copy_state_choices(state,0,choices,max_edges,count,err));
 for(size_t i=0;i<count;++i){const auto& c=choices[i];NC_CHECK(c.source_edge<f.edge_count&&f.edges[c.source_edge].child==c.child_source_node&&!has(selected,c.source_edge));selected|=uint64_t{1}<<c.source_edge;follow_state(chart,f,c.child_state,selected,err);}
}
void selected_owned_tree(){
 stage="outside-exact-state-choices-and-owned-tree";const auto f=weighted_outside();memory_budget output_memory{32*mib},query{32*mib};graph output;buffer<uint64_t> node_map{output_memory},edge_map{output_memory};error err{};
 {harness h{f};const auto before=fingerprint(h.source);const auto truth=enumerate_port(f,{1,0});memory_budget owner{32*mib};native_grammar_outside outside;native_grammar_outside_report report{};GP_CALL(outside.initialize(h.source,h.source,h.inside,{1,0},owner,h.scratch,outside_limits(),report,err));
  dag_fitch_chart_frontier_row row{};GP_CALL(h.inside.inspect_frontier(2,0,row,err));dag_fitch_chart_choice_row choices[max_edges]{};size_t copied{};GP_CALL(h.inside.copy_state_choices(row.state_id,0,choices,max_edges,copied,err));NC_CHECK(copied==2);const auto count=copied;
  choices[0].ordinal=999;copied=777;NC_CHECK(!h.inside.copy_state_choices(row.state_id,count+1,choices,1,copied,err)&&copied==777&&choices[0].ordinal==999);NC_CHECK(!h.inside.copy_state_choices(UINT64_MAX,0,choices,1,copied,err)&&copied==777);NC_CHECK(!h.inside.copy_state_choices(row.state_id,0,nullptr,1,copied,err)&&copied==777);GP_CALL(h.inside.copy_state_choices(row.state_id,count,nullptr,0,copied,err));NC_CHECK(!copied);
  uint64_t region{};follow_state(h.inside,f,row.state_id,region,err);dag_fitch_chart_pattern_descriptor desc[max_sites]{};const auto pc=patterns(h.inside,desc,err);uint8_t masks[max_sites]{};const auto p=enumerate_profile(f,region,2);compressed_masks(p,desc,pc,masks);native_grammar_outside_query priced{};GP_CALL(outside.query(h.source,h.source,h.inside,p.base,masks,pc,priced,err));NC_CHECK(priced.exact&&priced.upper_bound==7);
  uint64_t selected[max_edges]{};size_t edge_count{};GP_CALL(outside.copy_context_edges(priced.row,0,selected,max_edges,edge_count,err));uint64_t union_mask=edge_mask(selected,edge_count,f.edge_count)|region;size_t cut=f.edge_count;for(size_t e=0;e<f.edge_count;++e)if(f.edges[e].parent==1&&f.edges[e].child==2&&f.edges[e].clade==0)cut=e;NC_CHECK(cut<f.edge_count);union_mask|=uint64_t{1}<<cut;
  bool actual=false;for(size_t t=0;t<truth.whole.count;++t)actual|=truth.whole.trees[t].edges==union_mask&&truth.whole.trees[t].score==7;NC_CHECK(actual);edge_count=0;for(size_t e=0;e<f.edge_count;++e)if(has(union_mask,e))selected[edge_count++]=e;
  native_grammar_tree_report emitted{};GP_CALL(emit_native_grammar_tree(h.source,selected,edge_count,output,options(output_memory),query,tree_limits(),emitted,err,&node_map,&edge_map));NC_CHECK(emitted.completed&&emitted.observations_preserved&&emitted.maps_ready&&node_map.size()==output.nodes.size()&&edge_map.size()==output.edges.size()&&!query.current());
  for(size_t e=0;e<output.edges.size();++e){NC_CHECK(edge_map[e]<h.source.edges.size());const auto source=h.source.edges[edge_map[e]],dest=output.edges[e];NC_CHECK(node_map[dest.parent]==source.parent&&node_map[dest.child]==source.child&&dest.clade==source.clade);}NC_CHECK(fingerprint(h.source)==before);
 }
 GP_CALL(validate_semantics(output,options(output_memory),err));exact_leaf_observations(f,output,err);const auto scored=exhaustive(graph_fixture(f,output));NC_CHECK(scored.count==1&&scored.minimum==7); // Topology optimum; stored states are literal Source states.
}
void construction_caps_and_frames(){
 stage="outside-positive-construction-caps-and-frame-binding";harness h{weighted_outside()};auto& err=h.err;
 for(unsigned kind=0;kind<3;++kind){memory_budget owner{32*mib};native_grammar_outside outside;auto limits=outside_limits();if(kind==0)limits.max_products=1;if(kind==1)limits.max_context_edges=1;if(kind==2)limits.max_work=1;native_grammar_outside_report r{};GP_CALL(outside.initialize(h.source,h.source,h.inside,{1,0},owner,h.scratch,limits,r,err));NC_CHECK(!r.completed&&r.work<=limits.max_work&&r.products<=limits.max_products&&r.context_edges<=limits.max_context_edges);outside.reset();NC_CHECK(!owner.current()&&!h.scratch.current());}
 memory_budget clone_memory{32*mib},other_inside{32*mib};graph clone;build_fixture(h.f,clone_memory,clone,err);dag_fitch_chart other;dag_fitch_chart_metrics m{};GP_CALL(other.initialize(clone,clone,other_inside,h.scratch,chart_limits(),m,err));GP_CALL(other.solve(h.scratch,m,err));NC_CHECK(m.completed);
 for(unsigned kind=0;kind<4;++kind){if(kind==1)other.reset();if(kind==2){auto limits=chart_limits();limits.max_work=1;GP_CALL(other.initialize(h.source,h.source,other_inside,h.scratch,limits,m,err));NC_CHECK(!m.completed);}if(kind==3){other.reset();const uint8_t masks[]{1,1,1,1};GP_CALL(other.initialize(h.source,h.source,other_inside,h.scratch,chart_limits(),dag_fitch_chart_boundary{masks,4,0},m,err));GP_CALL(other.solve(h.scratch,m,err));NC_CHECK(m.completed);}
  memory_budget owner{32*mib};native_grammar_outside outside;native_grammar_outside_report r{};NC_CHECK(!outside.initialize(h.source,h.source,other,{1,0},owner,h.scratch,outside_limits(),r,err));outside.reset();NC_CHECK(!owner.current()&&!h.scratch.current());}
}
}
int main(){exact_cases();caps_and_cancel();stale_and_invalid();construction_caps_and_frames();selected_owned_tree();puts("grammar native outside independent fixtures passed");}
