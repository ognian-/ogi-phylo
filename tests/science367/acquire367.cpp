// Independent App367 scientific acquisition original, after the source-first gate.
// Adapted from the closed independent C334 acquire366 original only.
// Root alone compiles/executes. Current producer headers/bodies were never read.
#include <ogi_phylo/input.hpp>
#include <ogi_phylo/rs_checkpoint.hpp>
#include <ogi_phylo/larch3_workspace.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
using namespace ogi_phylo;
using namespace ogi_phylo::larch3;
using U=unsigned long long;
constexpr uint64_t none=__UINT64_MAX__,GiB=uint64_t{1}<<30,MiB=uint64_t{1}<<20;
constexpr uint64_t preparation_work=600000000000ULL;
static int bad(const char* phase,const error& e){fprintf(stderr,"phase=%s code=%u offset=%llu message=%s\n",phase,unsigned(e.code),U(e.offset),e.message);return 1;}
static bool reject(error& e,const char* text){return fail(e,errc::invalid_graph,0,text);}
static void begin(const char* phase){printf("{\"phase\":\"%s\"",phase);}
static void n(const char* key,uint64_t value){printf(",\"%s\":%llu",key,U(value));}
static void end(){puts("}");}
static const char* objective_name(rs_local_spr_objective_status value){switch(value){case rs_local_spr_objective_status::unavailable:return "unavailable";case rs_local_spr_objective_status::contextual_exact:return "contextual_exact";case rs_local_spr_objective_status::whole_verified:return "whole_verified";}return "unsupported";}
static void checkpoint_details(const char* role,const rs_checkpoint_metrics& r){begin("checkpoint_dp");printf(",\"role\":\"%s\"",role);n("source_score_reused",r.source_score_reused);n("reused_source_total",r.reused_source_total);n("reused_source_ua",r.reused_source_ua);n("source_receipt_work",r.source_receipt_work);n("source_dp_completed",r.source_score.completed);n("source_dp_work",r.source_score.work);n("source_total",r.source_score.score);n("source_ua",r.source_score.ua_score);n("reload_dp_completed",r.reload_score.completed);n("reload_dp_work",r.reload_score.work);n("reload_total",r.reload_score.score);n("reload_ua",r.reload_score.ua_score);end();}
static void hex(byte_view v){putchar('"');for(size_t i=0;i<v.size;++i)printf("%02x",unsigned(v.data[i]));putchar('"');}
static bool path(char (&out)[4096],const char* dir,const char* leaf,error& e){int k=snprintf(out,sizeof out,"%s/%s",dir,leaf);return (k>=0&&size_t(k)<sizeof out)||reject(e,"path too long");}
static bool number(const char* text,uint64_t& value){char* tail{};errno=0;value=strtoull(text,&tail,10);return text[0]&&text[0]!='-'&&!errno&&tail&&!*tail;}
static void budget(const char* role,const resident_sample_budget& b){begin("budget");printf(",\"role\":\"%s\"",role);n("limit_bytes",b.limit_bytes);n("current_bytes",b.current_bytes);n("peak_bytes",b.peak_bytes);n("scratch_peak_bytes",b.scratch_peak_bytes);n("allocations",b.allocations);n("copy_bytes",b.tracked_copy_bytes);end();}
static void owned_budget(const char* role,const memory_budget& b){begin("owned_budget");printf(",\"role\":\"%s\"",role);n("limit_bytes",b.limit());n("current_bytes",b.current());n("peak_bytes",b.peak());n("scratch_peak_bytes",b.scratch_peak());n("allocations",b.allocation_count());n("copy_bytes",b.tracked_copy_bytes());end();}
static void domain(const rs_fold& f){
  begin("domain");n("leaves",f.observations().leaf_count());n("sites",f.observations().site_count());n("classes",f.observations().class_count());n("nodes",f.node_count());end();
  for(uint64_t rank=0;rank<f.observations().leaf_count();++rank){begin("logical_name");n("rank",rank);printf(",\"hex\":");hex(f.name(rank));end();}
  for(uint64_t id=0;id<f.observations().class_count();++id){const auto* c=f.observations().class_info(id);begin("class");n("id",id);n("site",c->representative_site);n("weight",c->weight);n("reference",c->reference);end();}
  for(uint64_t site=1;site<=f.observations().site_count();++site){begin("site_class");n("site",site);n("class",f.observations().site_class(site));end();}
}
static void raw_order(const graph& g){
  begin("raw_order_root");n("root",g.root);n("nodes",g.nodes.size());n("edges",g.edges.size());end();
  for(uint64_t id=0;id<g.nodes.size();++id){const auto& node=g.nodes[id];begin("raw_node");n("id",id);n("kind",uint64_t(node.kind));printf(",\"children\":[");
    for(uint64_t j=0;j<node.outgoing_count;++j){if(j)putchar(',');const auto& edge=g.edges[g.outgoing[node.outgoing_begin+j]];printf("[%llu,%llu]",U(edge.clade),U(edge.child));}
    printf("],\"names\":[");for(uint64_t j=0;j<node.sample_count;++j){if(j)putchar(',');const auto r=g.samples[node.samples_begin+j];putchar('"');for(uint64_t k=0;k<r.size;++k)printf("%02x",unsigned(g.strings[r.offset+k]));putchar('"');}printf("]");end();
  }
}
static int raw(const char* mat,const char* reference,const char* policy,const char* directory){
  const bool ordered=!strcmp(policy,"input");if(!ordered&&strcmp(policy,"lexical"))return 2;
  memory_budget input_memory{64*MiB},source_memory{2*GiB},owner{4*GiB},writer{8*MiB},reload_graph{4*GiB},reload_fold{4*GiB},query{GiB};
  int result{};{rs_fold fold{};error e{};const auto start=clock_ns();
    {input_source encoded{},ref{};input_limits il{};graph g{};load_options load{};load.memory=&source_memory;load.workers=1;
      if(!encoded.open(mat,il,input_memory,e)||!ref.open(reference,il,input_memory,e)||!load_usher(encoded.view(),ref.view(),load,g,e)||!finalize_graph(g,load,e))return bad("raw_import",e);
      raw_order(g);begin("raw_import");n("elapsed_ns",clock_ns()-start);n("mat_mapped_bytes",encoded.metrics().mapped_bytes);n("ref_mapped_bytes",ref.metrics().mapped_bytes);n("decoded_mat_bytes",encoded.metrics().decoded_bytes);end();
      rs_fold_metrics built{};const auto t=clock_ns();load_options target{};target.memory=&owner;
      if(!fold.initialize(g,target,ordered?rs_normalization::input_order_left_comb:rs_normalization::lexical_left_comb,{preparation_work},built,e))return bad("raw_direct_resolution",e);
      begin("raw_direct_resolution");n("normalization",uint64_t(built.normalization));n("work",built.work);n("elapsed_ns",clock_ns()-t);n("input_order_nodes",built.input_order_nodes);n("input_order_children",built.input_order_children);n("input_order_names",built.input_order_names);end();
    }
    begin("raw_source_retired");n("input_current_bytes",input_memory.current());n("source_current_bytes",source_memory.current());end();
    if(input_memory.current()||source_memory.current())return bad("raw_source_retirement",(reject(e,"raw/input owners still retain allocations"),e));
    domain(fold);char file[4096]{};rs_checkpoint_limits cp{};cp.work={preparation_work};cp.max_output_bytes=GiB;rs_checkpoint_metrics saved{};const auto t=clock_ns();
    if(!path(file,directory,"control.pb",e)||!fold.checkpoint_native(file,{&writer,&reload_graph,&reload_fold,&query},cp,saved,e))return bad("raw_owned_checkpoint",e);
    begin("raw_owned_checkpoint");n("normalization",uint64_t(saved.normalization));n("verified",saved.verified);n("published",saved.published);n("total",saved.source_score.score);n("ua",saved.source_score.ua_score);n("reload_total",saved.reload_score.score);n("reload_ua",saved.reload_score.ua_score);n("work",saved.work);n("elapsed_ns",clock_ns()-t);end();checkpoint_details("raw_public_default",saved);
    if(!saved.verified||!saved.published||saved.source_score.score!=saved.reload_score.score||saved.source_score.ua_score!=saved.reload_score.ua_score)result=1;
  }
  owned_budget("input",input_memory);owned_budget("raw_graph",source_memory);owned_budget("fold",owner);owned_budget("writer",writer);owned_budget("reload_graph",reload_graph);owned_budget("reload_fold",reload_fold);owned_budget("query",query);
  const auto remaining=input_memory.current()+source_memory.current()+owner.current()+writer.current()+reload_graph.current()+reload_fold.current()+query.current();begin("destroyed");n("result",result);n("current_bytes",remaining);end();return result||remaining?1:0;
}
static workspace_options options(uint64_t work,bool paired_restore=false){workspace_options o{};o.workers=4;o.aggregate_bytes=48*GiB;o.controller_bytes=GiB;o.score_bytes=GiB;o.output_bytes=512*MiB;o.seed_bytes=o.merge_bytes=512*MiB;o.working_bytes=paired_restore?4*GiB:512*MiB;o.max_search_nodes=100000;o.max_search_leaves=40000;o.tile_sites=64;o.max_active_sites=1000000;o.max_node_site_work=work;return o;}
static rs_context_limits kernel(uint64_t work){rs_context_limits k{};k.work={work};k.max_classes=1000000;k.tile_classes=64;return k;}
static rs_chart_persistence_limits chart_archive_limits(){rs_chart_persistence_limits limits{};limits.work={preparation_work};limits.max_bytes=GiB;limits.max_record_bytes=limits.max_bytes;return limits;}
static bool fold_load(workspace& w,const char* file,rs_fold_handle& out,error& e){object_handle g{};resident_rs_fold_report r{};const auto t=clock_ns();if(!w.load("owned_native",file,g,e)||!w.create_rs_fold("carrier",g,{preparation_work},out,r,e)||!w.drop_graph(g,e))return false;begin("native_reload_source_retired");n("work",r.preparation.work);n("elapsed_ns",clock_ns()-t);end();budget("native_reload_fold",r.output);return true;}
struct saved_port{uint64_t begin{},count{};rs_conditional_port_role role{};};
struct plan{buffer<saved_port> ports;buffer<uint64_t> members;explicit plan(memory_budget& m):ports{m},members{m}{};};
static bool append_port(plan& p,const rs_fold& f,uint64_t cut,rs_conditional_port_role role,error& e){saved_port row{p.members.size(),f.node(cut)->clade.count,role};auto cursor=f.begin_clade(cut);uint64_t rank{},count{};while(f.next_clade(cursor,rank)){if(!p.members.push(rank,e))return false;++count;}return (count==row.count&&p.ports.push(row,e))||reject(e,"invalid PLAN clade enumeration");}
static bool write_plan(const char* file,const plan& p,error& e){FILE* s=fopen(file,"wx");if(!s)return reject(e,"exclusive PLAN creation failed");bool ok=fprintf(s,"APP366_PLAN 1 %llu\n",U(p.ports.size()))>0;for(const auto& r:p.ports){ok=ok&&fprintf(s,"%c %llu",r.role==rs_conditional_port_role::mandatory?'M':'O',U(r.count))>0;for(uint64_t i=0;i<r.count;++i)ok=ok&&fprintf(s," %llu",U(p.members[size_t(r.begin+i)]))>0;ok=ok&&fputc('\n',s)!=EOF;}ok=ok&&!ferror(s);if(fclose(s))ok=false;return ok||reject(e,"PLAN write failed");}
static bool read_plan(const char* file,plan& p,error& e){FILE* s=fopen(file,"rb");if(!s)return reject(e,"PLAN read failed");U version{},count{};bool ok=fscanf(s,"APP366_PLAN %llu %llu",&version,&count)==2&&version==1&&count<=100000;for(uint64_t i=0;ok&&i<count;++i){char role{};U size{};ok=fscanf(s," %c %llu",&role,&size)==2&&(role=='M'||role=='O')&&size>0&&size<=33039;saved_port r{p.members.size(),size,role=='M'?rs_conditional_port_role::mandatory:rs_conditional_port_role::optional};uint64_t previous{};for(uint64_t j=0;ok&&j<size;++j){U rank{};ok=fscanf(s," %llu",&rank)==1&&rank<33039&&(!j||rank>previous);previous=rank;if(ok)ok=p.members.push(rank,e);}if(ok)ok=p.ports.push(r,e);}if(ok){int c;do{c=fgetc(s);}while(c==' '||c=='\n'||c=='\r'||c=='\t');ok=c==EOF;}fclose(s);return ok||reject(e,"invalid exact-member PLAN");}
static bool matches(const rs_fold& f,uint64_t cut,const plan& p,const saved_port& row){const auto* node=f.node(cut);if(!node||node->clade.count!=row.count)return false;auto cursor=f.begin_clade(cut);uint64_t rank{},i{};while(f.next_clade(cursor,rank)){if(i>=row.count||rank!=p.members[size_t(row.begin+i)])return false;++i;}return i==row.count;}
static bool resolve(const rs_fold& f,const plan& p,buffer<rs_conditional_port_spec>& out,error& e){for(const auto& row:p.ports){uint64_t found=none;for(uint64_t cut=0;cut<f.node_count();++cut)if(matches(f,cut,p,row)){if(found!=none)return reject(e,"ambiguous exact PLAN");found=cut;}if(found==none)return reject(e,"missing exact PLAN");if(!out.push({found,row.role},e))return false;}return true;}
static bool initial_plan(const rs_fold& f,plan& p,uint64_t primary,memory_budget& m,error& e){buffer<uint64_t> parent{m},best{m};if(!parent.resize(size_t(f.node_count()),e)||!best.resize(size_t(f.node_count()),e))return false;for(auto& x:parent)x=none;for(auto& x:best)x=none;
  for(uint64_t cut=0;cut<f.node_count();++cut){const auto* q=f.node(cut);if(q->logical_leaf!=none)continue;const auto* partition=f.partition(q->partitions_begin);if(q->partition_count!=1||partition->slot_count!=2)return reject(e,"initial carrier not binary");for(uint64_t j=0;j<2;++j){const auto* slot=f.slot(partition->slots_begin+j);if(slot->alternative_count!=1)return reject(e,"initial carrier not fixed");parent[size_t(f.alternative(slot->alternatives_begin))]=cut;}}
  for(uint64_t cut=0;cut<f.node_count();++cut){const auto* q=f.node(cut);if(q->logical_leaf!=none||q->clade.count<13||q->clade.count>100)continue;uint64_t owner=cut;while(parent[size_t(owner)]!=none&&f.node(parent[size_t(owner)])->clade.count<=1300)owner=parent[size_t(owner)];if(owner==cut||f.node(owner)->clade.count<30)continue;if(best[size_t(owner)]==none||q->clade.count>f.node(best[size_t(owner)])->clade.count)best[size_t(owner)]=cut;}
  bool primary_marked=false;for(uint64_t cut=0;cut<f.node_count();++cut){const auto* q=f.node(cut);const auto up=parent[size_t(cut)];if(q->logical_leaf!=none||q->clade.count<30||q->clade.count>1300||(up!=none&&f.node(up)->clade.count<=1300))continue;if(!append_port(p,f,cut,rs_conditional_port_role::mandatory,e))return false;if(cut==primary)primary_marked=true;const auto optional=best[size_t(cut)];if(optional!=none&&optional!=primary&&!append_port(p,f,optional,rs_conditional_port_role::optional,e))return false;}
  if(!primary_marked&&!append_port(p,f,primary,rs_conditional_port_role::mandatory,e))return false;return true;
}
static bool census(const rs_fold& f,error& e){uint64_t count{},comb{},upper{};for(uint64_t cut=0;cut<f.node_count();++cut){const auto* q=f.node(cut);if(cut==f.root()||q->logical_leaf!=none||q->partition_count!=1||q->clade.count<13||q->clade.count>100)continue;const auto* p=f.partition(q->partitions_begin);if(p->slot_count!=2)continue;uint64_t child[2]{};for(uint64_t j=0;j<2;++j){const auto* s=f.slot(p->slots_begin+j);if(s->alternative_count!=1)return reject(e,"census not fixed");child[j]=f.node(f.alternative(s->alternatives_begin))->clade.count;}++count;if(child[0]==1||child[1]==1)++comb;uint64_t nodes=2*q->clade.count-1,pairs{};if(!checked_mul(nodes,nodes,pairs))return reject(e,"census bound overflow");if(pairs>upper)upper=pairs;begin("eligible_anchor");n("cut",cut);n("leaves",q->clade.count);n("child0",child[0]);n("child1",child[1]);n("pair_upper_bound",pairs);end();}
  begin("eligible_census");n("min",13);n("max",100);n("eligible",count);n("unbalanced_1_N",comb);n("max_pair_upper_bound",upper);end();return count>0||reject(e,"no full-domain whole loci");}
static bool prepare_pair(workspace& w,rs_fold_handle carrier,rs_part_bank_handle& bank,rs_conditional_chart_builder_handle& builder,memory_budget& m,error& e){const rs_fold* f=w.rs_fold_view(carrier,e);if(!f||!census(*f,e))return false;rs_locus_selection_index index{m};rs_locus_selection_index_metrics im{};if(!index.initialize_whole(*f,13,100,100,199,kernel(preparation_work),im,e))return false;rs_locus_selection_metrics selected{};uint64_t rng=0;if(!index.select_unseen(rng,nullptr,0,kernel(preparation_work),selected,e)||!selected.selected)return false;const auto primary=selected.selected_cut;uint64_t rank{};auto cursor=f->begin_clade(primary);if(!f->next_clade(cursor,rank))return reject(e,"empty primary");plan p{m};if(!initial_plan(*f,p,primary,m,e))return false;buffer<rs_conditional_port_spec> ports{m};if(!resolve(*f,p,ports,e))return false;
  rs_part_family_limits family{};family.kernel=kernel(preparation_work);resident_rs_part_bank_report br{};auto t=clock_ns();if(!w.begin_rs_part_bank("bank",carrier,{f->name(rank),f->node(primary)->clade.count},family,rs_part_bank_mode::partitioned,bank,br,e))return false;begin("bank_prepare");n("work",br.work);n("elapsed_ns",clock_ns()-t);n("primary_cut",primary);n("primary_leaves",f->node(primary)->clade.count);end();
  resident_rs_conditional_builder_report b{};t=clock_ns();if(!w.begin_rs_conditional_chart_builder("builder",bank,ports.data(),ports.size(),{13,1300},family,builder,b,e))return false;begin("builder_prepare");n("work",b.update.update.work);n("ports",ports.size());n("elapsed_ns",clock_ns()-t);end();return true;
}
static bool restore_pair(workspace& w,const char* bank_file,const char* builder_file,const char* plan_file,rs_part_bank_handle& bank,rs_conditional_chart_builder_handle& builder,memory_budget& m,error& e){
  rs_checkpoint_limits cp{};cp.work={preparation_work};cp.max_output_bytes=8*GiB;
  resident_rs_part_bank_restore_report br{};auto t=clock_ns();
  if(!w.restore_rs_part_bank("bank",bank_file,cp,bank,br,e)){
    // Existing value-only failed-attempt report; no retry/publication/budget change.
    begin("bank_restore_failed");n("attempted",br.attempted);n("completed",br.completed);n("published",br.published);
    n("work",br.work);n("max_work",br.max_work);n("wire_bytes",br.wire_bytes);n("mapped_bytes",br.mapped_bytes);
    n("reserved_bytes",br.reserved_bytes);n("elapsed_ns",clock_ns()-t);n("error_code",uint64_t(e.code));n("error_offset",e.offset);end();
    budget("restore_controller",br.controller);budget("restore_backing",br.backing);
    budget("restore_reload_graph",br.reload_graph);budget("restore_query",br.query);
    return false;
  }
  begin("bank_restore");n("work",br.work);n("max_work",br.max_work);n("wire_bytes",br.wire_bytes);n("mapped_bytes",br.mapped_bytes);n("reserved_bytes",br.reserved_bytes);n("elapsed_ns",clock_ns()-t);n("donors",br.after.donor_count);end();
  budget("restore_controller",br.controller);budget("restore_backing",br.backing);
  budget("restore_reload_graph",br.reload_graph);budget("restore_query",br.query);
  rs_fold_handle alias{};resident_rs_bank_carrier_report shared{};
  if(!w.share_rs_part_bank_carrier("carrier",bank,alias,shared,e))return false;
  const auto* f=w.rs_fold_view(alias,e);plan p{m};buffer<rs_conditional_port_spec> ports{m};
  if(!f||!read_plan(plan_file,p,e)||!resolve(*f,p,ports,e))return false;
  const auto cpb=chart_archive_limits();resident_rs_conditional_persistence_report b{};t=clock_ns();
  if(!w.restore_rs_conditional_chart_builder("builder",bank,ports.data(),ports.size(),{13,1300},builder_file,cpb,builder,b,e))return false;
  begin("builder_restore");n("work",b.persistence.work);n("integrity_checked",b.persistence.integrity_checked);
  n("snapshot_matched",b.persistence.snapshot_matched);n("restored",b.persistence.restored);n("max_bytes",cpb.max_bytes);n("max_record_bytes",cpb.max_record_bytes);n("elapsed_ns",clock_ns()-t);end();
  return b.persistence.integrity_checked&&b.persistence.snapshot_matched&&b.persistence.restored&&w.drop_rs_fold(alias,e);
}
static bool save_pair(workspace& w,rs_part_bank_handle bank,rs_conditional_chart_builder_handle builder,const char* directory,memory_budget& m,error& e){rs_fold_handle alias{};resident_rs_bank_carrier_report shared{};if(!w.share_rs_part_bank_carrier("save_carrier",bank,alias,shared,e))return false;const auto* f=w.rs_fold_view(alias,e);if(!f)return false;rs_conditional_chart_metrics status{};if(!w.inspect_rs_conditional_chart_builder(builder,status,e))return false;plan p{m};for(uint64_t i=0;i<status.owner.ports;++i){rs_conditional_port_metrics port{};if(!w.inspect_rs_conditional_chart_builder_port(builder,i,port,e)||!append_port(p,*f,port.carrier_cut,port.role,e))return false;}char file[4096]{};if(!path(file,directory,"final.plan",e)||!write_plan(file,p,e))return false;rs_checkpoint_limits cp{};cp.work={preparation_work};cp.max_output_bytes=8*GiB;resident_rs_part_bank_checkpoint_report br{};auto t=clock_ns();if(!path(file,directory,"final.bank",e)||!w.checkpoint_rs_part_bank(bank,file,cp,br,e))return false;begin("bank_checkpoint");n("work",br.work);n("wire_bytes",br.wire_bytes);n("source_scores_reused",br.source_scores_reused);n("source_scores_fresh",br.source_scores_fresh);n("reload_scores_fresh",br.reload_scores_fresh);n("source_receipt_work",br.source_receipt_work);n("elapsed_ns",clock_ns()-t);end();const auto cb=chart_archive_limits();resident_rs_conditional_persistence_report b{};t=clock_ns();if(!path(file,directory,"final.builder",e)||!w.checkpoint_rs_conditional_chart_builder(builder,file,cb,b,e))return false;begin("builder_checkpoint");n("work",b.persistence.work);n("bytes",b.persistence.bytes);n("max_bytes",cb.max_bytes);n("max_record_bytes",cb.max_record_bytes);n("elapsed_ns",clock_ns()-t);end();return w.drop_rs_fold(alias,e);}
static void starts(uint64_t locus,const rs_local_spr_search_metrics& s){for(uint64_t i=0;i<s.starts_attempted&&i<16;++i){const auto& r=s.start[i];begin("private_start");n("locus",locus);
#define N(x) n(#x,uint64_t(r.x))
  N(ordinal);N(duplicate_of);N(initial_rng_state);N(attempted_rng_state);N(next_rng_state);N(rng_draws);N(perturbations);N(sweeps);N(moves_scored);N(strict_steps);N(contextual_total);N(score);N(ua_score);N(donor);N(selected_donor);N(objective_status);N(stop);N(attempted);N(start_duplicate);N(endpoint_duplicate);N(verified);N(completed);N(plateau);N(no_eligible);
#undef N
  printf(",\"objective_status_name\":\"%s\"",objective_name(r.objective_status));end();}}
// Closed public observer borrows the pinned PRE-SEARCH carrier only during
// this synchronous event. No workspace reentry or mutation is required.
struct observation {bool failed{};};
static void observe(void* opaque,uint64_t locus,const rs_fold& pre_search_carrier,const resident_rs_locus_round_report& r) noexcept {
  auto& o=*static_cast<observation*>(opaque);const auto* source=&pre_search_carrier;
  begin("private_members");n("locus",locus);n("cut",r.search.anchor_cut);printf(",\"members\":[");auto cursor=source->begin_clade(r.search.anchor_cut);uint64_t rank{},count{};while(source->next_clade(cursor,rank)){if(count++)putchar(',');printf("%llu",U(rank));}printf("]");n("count",count);end();
  starts(locus,r.search.optimization);const auto& s=r.search.optimization;begin("private_local");n("locus",locus);
#define N(x) n(#x,uint64_t(s.x))
  N(work);N(seed_work);N(start_work);N(sweep_work);N(key_work);N(publication_work);N(starts_attempted);N(starts_finished);N(start_duplicates);N(endpoint_duplicates);N(sweeps_attempted);N(sweeps_completed);N(strict_steps);N(plateaus);N(moves_scored);N(keys);N(key_bytes);N(key_peak_bytes);N(visited_duplicates);N(donors);N(best_donor);N(score);N(ua_score);N(stop);N(completed);N(local_endpoints);N(selected_endpoints);N(endpoint_materializations);N(endpoint_verifications);N(finish_reserved_work);N(finish_work);N(round_verification_reserve);N(owned_local_endpoints);N(topology_rebuilds);N(topology_work);N(copy_bytes);N(tiles);N(frozen_cells);N(patched_cells);N(reused_rows);
#undef N
  n("raw_moves",s.protection.initial_raw_moves);n("eligible_moves",s.protection.initial_eligible_moves);n("current_raw_moves",s.protection.current_raw_moves);n("current_eligible_moves",s.protection.current_eligible_moves);n("protected_pair_tests",s.protection.pair_tests);n("protection_counts_complete",s.protection.counts_complete);n("protection_rebuilds",s.protection.rebuilds);n("protection_work",s.protection.work);n("protection_copy_bytes",s.protection.copy_bytes);n("protection_capacity_bytes",s.protection.capacity_bytes);n("excluded_pairs",s.protection.excluded_pairs);n("active_classes",s.patterns.active_classes);n("invariant_classes",s.patterns.invariant_classes);n("constant_total",s.patterns.constant_total);n("pattern_classification_work",s.patterns.classification_work);n("pattern_mask_reads",s.patterns.mask_reads);n("pattern_copy_bytes",s.patterns.copy_bytes);n("pattern_capacity_bytes",s.patterns.capacity_bytes);n("numeric_tile_classes",s.patterns.numeric_tile_classes);n("workers_requested",s.execution.workers_requested);n("workers_used",s.execution.workers_used);n("parallel_tiles",s.execution.parallel_tiles);n("submitted",s.execution.submitted);n("peak_active_jobs",s.execution.peak_active_jobs);n("joined",s.execution.joined);n("drained",s.execution.drained);n("scratch_peak_bytes",s.execution.scratch_peak_bytes);end();if(ferror(stdout))o.failed=true;
}
static void retire_optional(void*,uint64_t locus,uint64_t port,const rs_fold& source,uint64_t cut) noexcept{begin("private_optional_retirement");n("locus",locus);n("old_port",port);n("old_cut",cut);printf(",\"members\":[");auto cursor=source.begin_clade(cut);uint64_t rank{},count{};while(source.next_clade(cursor,rank)){if(count++)putchar(',');printf("%llu",U(rank));}printf("]");n("count",count);end();}
static void report(const resident_rs_locus_trajectory_report& r){begin("trajectory");
#define N(x) n(#x,uint64_t(r.x))
  N(outcome);N(stop);N(work);N(seed_work);N(index_work);N(selector_work);N(locus_work);N(final_work);N(publication_work);N(final_reserve);N(loci_attempted);N(loci_committed);N(loci_completed);N(loci_published);N(moves_scored);N(donors_staged);N(donors_published);N(adoptions_staged);N(adoptions_published);N(seed_reuses);N(context_reuses);N(index_rebuilds);N(score);N(ua_score);N(initial_rng_state);N(attempted_rng_state);N(private_rng_state);N(next_rng_state);N(published);N(domains_committed);N(requested_prefix_completed);N(no_eligible);N(cancelled);N(reserved_bytes);N(total_ns);
#undef N
  n("seed_verified",r.seed_verification.completed);n("final_verified",r.final_verification.completed);n("before_sources",r.before.donor_count+1);n("after_sources",r.after.donor_count+1);n("max_work",r.limits.search.local.kernel.work.max_work);n("max_trials",r.limits.search.local.max_trials);n("max_moves",r.limits.search.local.max_moves);n("max_keys",r.limits.search.max_keys);n("temporary_capacity",r.limits.search.max_donors);n("retain_per_locus",r.limits.whole.retain_per_locus);n("min",r.limits.whole.min_leaves);n("max",r.limits.whole.max_leaves);n("tile_classes",r.limits.search.local.kernel.tile_classes);n("starts",r.limits.search.starts);n("sweeps",r.limits.search.max_sweeps);n("perturbations",r.limits.search.perturbations);n("domain",uint64_t(r.limits.domain));n("endpoint_storage",uint64_t(r.limits.endpoint_storage));n("owned_local_requested",r.limits.endpoint_storage==rs_locus_endpoint_storage::owned_local);end();
  budget("index",r.index);budget("context",r.context_owner);budget("owner",r.owner);budget("scratch",r.scratch);budget("control",r.control);budget("query",r.query);budget("output",r.output);budget("bank",r.bank_controller);budget("domain",r.domain);
  for(uint64_t i=0;i<r.loci_attempted&&i<16;++i){const auto& p=r.locus[i];begin("locus");
#define N(x) n(#x,uint64_t(p.x))
    N(ordinal);N(slot);N(anchor_min_leaf);N(bank_before);N(bank_after);N(builder_before);N(builder_after);N(work);N(index_work);N(round_work);N(context_work);N(preparation_work);N(search_work);N(bank_work);N(builder_work);N(mapping_work);N(rebase_work);N(refresh_work);N(verification_work);N(initial_rng_state);N(attempted_rng_state);N(next_rng_state);N(moves_scored);N(starts_finished);N(starts_attempted);N(start_duplicates);N(endpoint_duplicates);N(strict_steps);N(local_endpoints);N(retained_endpoints);N(discarded_endpoints);N(donors_staged);N(logical_sources_added);N(score);N(ua_score);N(marked_ports_before);N(marked_ports_after);N(optional_ports_retired);N(attempted);N(committed);N(completed);N(adopted);N(no_eligible);N(local_stop);
#undef N
    n("cut",p.selection.selected_cut);n("selected_ordinal",p.selection.selected_ordinal);n("leaves",p.selection.part_leaves);n("eligible",p.selection.eligible_loci);n("remaining",p.selection.remaining_loci);n("excluded_used",p.selection.excluded_used_loci);n("whole_locus",p.selection.whole_locus);end();}
}
static int pilot(bool resume,const char* input,const char* builder_file,const char* plan_file,const char* directory,uint64_t seed,uint64_t loci,uint64_t work,uint64_t trials){
  memory_budget main{2*GiB},instrumentation{256*MiB};int result{};{const auto configured=options(work,resume);workspace w{main,configured};
    begin("actual_workspace_options");n("working_bytes",configured.working_bytes);n("output_bytes",configured.output_bytes);
    n("controller_bytes",configured.controller_bytes);n("score_bytes",configured.score_bytes);n("seed_bytes",configured.seed_bytes);
    n("merge_bytes",configured.merge_bytes);n("aggregate_bytes",configured.aggregate_bytes);n("max_node_site_work",configured.max_node_site_work);n("tile_sites",configured.tile_sites);end();
    error e{};auto run=[&]()->int{rs_part_bank_handle bank{};rs_conditional_chart_builder_handle builder{};
    if(resume){if(!restore_pair(w,input,builder_file,plan_file,bank,builder,instrumentation,e))return bad("restore_pair",e);}else{rs_fold_handle carrier{};if(!fold_load(w,input,carrier,e)||!prepare_pair(w,carrier,bank,builder,instrumentation,e)||!w.drop_rs_fold(carrier,e))return bad("prepare_pair",e);}
    rs_locus_trajectory_limits limits{};limits.domain=rs_locus_search_domain::whole_locus;limits.endpoint_storage=rs_locus_endpoint_storage::owned_local;limits.whole={13,100,2};limits.max_loci=loci;limits.search.local.kernel=kernel(work);limits.search.local.max_nodes=199;limits.search.local.max_moves=199*199;limits.search.local.max_trials=trials;limits.search.local.workers=4;limits.search.local.factor_invariant_patterns=true;limits.search.starts=10;limits.search.max_sweeps=3;limits.search.perturbations=1;limits.search.max_keys=128;limits.search.max_donors=16;
    observation observed{};rs_locus_trajectory_observer observer{&observed,observe,retire_optional};rs_fold_handle output{};resident_rs_locus_trajectory_report r{};const auto t=clock_ns();const auto outcome=w.create_rs_locus_trajectory_observed("trajectory",builder,seed,limits,output,r,e,&observer);const error call_error=e;report(r);begin("call");n("outcome",uint64_t(outcome));n("matches_report",outcome==r.outcome);n("error_code",uint64_t(call_error.code));n("error_offset",call_error.offset);n("elapsed_ns",clock_ns()-t);end();
    if(outcome==rs_local_spr_outcome::unavailable||!r.published||!r.domains_committed||!r.seed_verification.completed||!r.final_verification.completed||r.cancelled)return bad("unpublished_trajectory",call_error);
    if(!save_pair(w,bank,builder,directory,instrumentation,e))return bad("save_pair",e);
    if(!w.drop_rs_conditional_chart_builder(builder,e)||!w.retire_rs_part_bank(bank,e))return bad("retire_domains",e);
    char file[4096]{};rs_checkpoint_limits cp{};cp.work={preparation_work};cp.max_output_bytes=GiB;resident_rs_checkpoint_report saved{};const auto saved_start=clock_ns();if(!path(file,directory,"final.pb",e)||!w.rs_checkpoint(output,file,cp,saved,e))return bad("owned_checkpoint_after_domain_retirement",e);begin("owned_checkpoint_after_domain_retirement");n("verified",saved.checkpoint.verified);n("total",saved.checkpoint.source_score.score);n("ua",saved.checkpoint.source_score.ua_score);n("reload_total",saved.checkpoint.reload_score.score);n("reload_ua",saved.checkpoint.reload_score.ua_score);n("classes",saved.checkpoint.classes);n("work",saved.checkpoint.work);n("elapsed_ns",clock_ns()-saved_start);end();checkpoint_details("owned_output_public_default",saved.checkpoint);if(!saved.checkpoint.verified||saved.checkpoint.source_score.score!=r.score||saved.checkpoint.source_score.ua_score!=r.ua_score)return bad("checkpoint_score_mismatch",(reject(e,"checkpoint score mismatch"),e));if(!w.drop_rs_fold(output,e))return bad("retire_output",e);begin("published_boundary");n("next_rng",r.next_rng_state);n("work",r.work);n("loci_published",r.loci_published);n("score",r.score);n("ua",r.ua_score);n("observer_failed",observed.failed);end();return observed.failed?1:0;};result=run();}
  owned_budget("main",main);owned_budget("instrumentation",instrumentation);begin("destroyed");n("result",result);n("current_bytes",main.current()+instrumentation.current());end();return result||main.current()||instrumentation.current()?1:0;
}
static int reload(const char* input){memory_budget main{2*GiB};int result{};{workspace w{main,options(preparation_work)};error e{};rs_fold_handle f{};if(!fold_load(w,input,f,e))return bad("fresh_reload",e);const auto* fold=w.rs_fold_view(f,e);rs_score_metrics s{};if(!fold||!fold->score({preparation_work},s,e))return bad("fresh_reload_score",e);begin("fresh_reload");n("leaves",fold->observations().leaf_count());n("sites",fold->observations().site_count());n("classes",fold->observations().class_count());n("total",s.score);n("ua",s.ua_score);n("completed",s.completed);end();if(!w.drop_rs_fold(f,e))result=bad("drop_reload",e);}begin("destroyed");n("result",result);n("current_bytes",main.current());end();return result||main.current()?1:0;}
static int calibrate(const char* input){
  memory_budget main{2*GiB},index_memory{64*MiB},context_memory{512*MiB},local_memory{512*MiB},scratch{512*MiB};int result{};
  {workspace w{main,options(preparation_work)};error e{};auto run=[&]()->int{
    rs_fold_handle handle{};if(!fold_load(w,input,handle,e))return bad("calibration_reload",e);
    const auto* f=w.rs_fold_view(handle,e);if(!f||!census(*f,e))return bad("calibration_census",e);
    rs_locus_selection_index index{index_memory};rs_locus_selection_index_metrics im{};
    if(!index.initialize_whole(*f,13,100,100,199,kernel(preparation_work),im,e))return bad("calibration_index",e);
    uint64_t primary_rng=0;rs_locus_selection_metrics primary{};
    if(!index.select_unseen(primary_rng,nullptr,0,kernel(preparation_work),primary,e)||!primary.selected)return bad("calibration_primary",e);
    plan p{index_memory};buffer<rs_conditional_port_spec> ports{index_memory};buffer<uint64_t> protected_cuts{index_memory};
    if(!initial_plan(*f,p,primary.selected_cut,index_memory,e)||!resolve(*f,p,ports,e))return bad("calibration_plan",e);
    for(const auto& port:ports)if(port.role==rs_conditional_port_role::mandatory&&!protected_cuts.push(port.carrier_cut,e))return bad("calibration_protection",e);
    uint64_t used_members[800]{},used_count{},rng=20261109;rs_locus_member_view used[8]{};
    uint64_t maximum_moves{},total_work=im.work+primary.work,completed_loci{};
    for(uint64_t ordinal=0;ordinal<8;++ordinal){
      rs_locus_selection_metrics selected{};
      if(!index.select_unseen(rng,used,size_t(ordinal),kernel(preparation_work),selected,e))return bad("calibration_selection",e);
      total_work+=selected.work;if(!selected.selected)break;
      auto cursor=f->begin_clade(selected.selected_cut);uint64_t rank{},count{};const auto begin_at=used_count;
      while(f->next_clade(cursor,rank)){
        if(used_count>=800)return bad("calibration_history",(reject(e,"calibration history overflow"),e));
        used_members[used_count++]=rank;++count;
      }
      used[ordinal]={used_members+begin_at,size_t(count)};
      rs_context c{};rs_context_metrics cm{};rs_local_spr local{};rs_local_spr_preparation_metrics lm{};const auto t=clock_ns();
      if(!c.initialize(*f,selected.selected_cut,context_memory,scratch,kernel(preparation_work),cm,e))return bad("calibration_context",e);
      rs_local_spr_limits limits{};limits.kernel=kernel(preparation_work);limits.max_nodes=199;limits.max_moves=199*199;limits.max_trials=199*199;limits.workers=4;
      if(!local.initialize_protected(c,protected_cuts.data(),protected_cuts.size(),local_memory,scratch,limits,lm,e))return bad("calibration_local",e);
      if(lm.moves>maximum_moves)maximum_moves=lm.moves;total_work+=cm.work+lm.work;++completed_loci;
      begin("calibration_locus");n("ordinal",ordinal);n("cut",selected.selected_cut);n("leaves",selected.part_leaves);n("nodes",lm.nodes);
      n("raw_moves",lm.protection.initial_raw_moves);n("eligible_moves",lm.moves);n("excluded_pairs",lm.protection.excluded_pairs);n("classes",lm.classes);
      n("active_classes",lm.patterns.active_classes);n("invariant_classes",lm.patterns.invariant_classes);n("constant_total",lm.patterns.constant_total);
      n("context_work",cm.work);n("local_work",lm.work);n("elapsed_ns",clock_ns()-t);printf(",\"members\":[");
      for(uint64_t i=0;i<count;++i){if(i)putchar(',');printf("%llu",U(used_members[begin_at+i]));}printf("]");end();
    }
    begin("calibration");n("maximum_actual_initial_eligible_moves",maximum_moves);n("safe_pair_upper_bound",199*199);n("max_loci",8);n("loci_completed",completed_loci);
    n("starts",10);n("sweeps",3);n("conservative_trial_allowance",8*10*4*199*199);n("work",total_work);end();return 0;
  };result=run();}
  owned_budget("calibration_context",context_memory);owned_budget("calibration_local",local_memory);owned_budget("calibration_scratch",scratch);
  const auto remaining=main.current()+index_memory.current()+context_memory.current()+local_memory.current()+scratch.current();
  begin("destroyed");n("result",result);n("current_bytes",remaining);end();return result||remaining?1:0;
}
int main(int argc,char** argv){setvbuf(stdout,nullptr,_IONBF,0);{rs_locus_trajectory_limits defaults{};begin("adapter_contract");n("app",367);n("default_eager",defaults.endpoint_storage==rs_locus_endpoint_storage::eager_whole);n("search_metrics_bytes",sizeof(rs_local_spr_search_metrics));n("start_metrics_bytes",sizeof(rs_local_spr_start_metrics));n("checkpoint_metrics_bytes",sizeof(rs_checkpoint_metrics));n("bank_checkpoint_report_bytes",sizeof(resident_rs_part_bank_checkpoint_report));end();}if(argc==6&&!strcmp(argv[1],"raw"))return raw(argv[2],argv[3],argv[4],argv[5]);if(argc==3&&!strcmp(argv[1],"reload"))return reload(argv[2]);if(argc==3&&!strcmp(argv[1],"calibrate"))return calibrate(argv[2]);bool resume=argc>1&&!strcmp(argv[1],"resume");const bool fresh=argc>1&&!strcmp(argv[1],"start");if((fresh&&argc==8)||(resume&&argc==10)){const unsigned shift=resume?2:0;uint64_t seed{},loci{},work{},trials{};if(!number(argv[4+shift],seed)||!number(argv[5+shift],loci)||!number(argv[6+shift],work)||!number(argv[7+shift],trials)||!loci||loci>16||!work||!trials)return 2;return pilot(resume,argv[2],resume?argv[3]:nullptr,resume?argv[4]:nullptr,argv[3+shift],seed,loci,work,trials);}fputs("usage: acquire367 raw MAT REF lexical|input OUTDIR; reload|calibrate PB; start PB OUTDIR SEED LOCI WORK TRIALS; resume BANK BUILDER PLAN OUTDIR SEED LOCI WORK TRIALS\n",stderr);return 2;}
