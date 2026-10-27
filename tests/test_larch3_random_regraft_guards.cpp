#include "scored_spr_fixture.hpp"
#include "final_context_fixture.hpp"
#include "../src/larch3_automatic_response.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace fc=final_context_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
int failures{};void check(bool value,int line){if(!value){fprintf(stderr,"random regraft guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
template<class T>struct saved{unsigned char bytes[sizeof(T)]{};explicit saved(const T& v){memcpy(bytes,&v,sizeof v);}bool matches(const T& v)const{return !memcmp(bytes,&v,sizeof v);}};
load_options options(memory_budget* memory){return {.memory=memory,.storage=storage_backend::chain,.max_nodes=6,.max_edges=5};}
fc::model nested(){fc::model m{};m.nodes=6;m.state[0][0]=m.state[3][0]=m.state[4][0]=1;m.name[3]='a';m.name[4]='b';m.name[5]='c';
  fc::add(m,0,1,0,-0.0f);fc::add(m,1,2,0,7);fc::add(m,1,5,1,11);fc::add(m,2,3,0,2);fc::add(m,2,4,1,3);return m;}
fc::model quiet(){fc::model m{};m.nodes=4;m.state[1][0]=m.state[2][0]=m.state[3][0]=1;m.name[2]='a';m.name[3]='b';
  fc::add(m,0,1,0,-0.0f);fc::add(m,1,2,0,2);fc::add(m,1,3,1,3);return m;}
struct frozen_work{spr_node nodes[16]{};spr_edge edges[32]{};uint64_t n{},e{},root{},real{},live_n{},live_e{};
  explicit frozen_work(const working_tree& w):n(w.node_slots()),e(w.edge_slots()),root(w.root()),real(w.tree_root()),live_n(w.live_node_count()),live_e(w.live_edge_count()){
    CHECK(n<=16&&e<=32);for(uint64_t i=0;i<n&&i<16;++i)memcpy(nodes+i,&w.node_at(i),sizeof(spr_node));for(uint64_t i=0;i<e&&i<32;++i)memcpy(edges+i,&w.edge_at(i),sizeof(spr_edge));}
  bool same(const working_tree& w)const{if(w.root()!=root||w.tree_root()!=real||w.live_node_count()!=live_n||w.live_edge_count()!=live_e||w.node_slots()<n||w.edge_slots()<e)return false;
    for(uint64_t i=0;i<n;++i)if(memcmp(nodes+i,&w.node_at(i),sizeof(spr_node)))return false;for(uint64_t i=0;i<e;++i)if(memcmp(edges+i,&w.edge_at(i),sizeof(spr_edge)))return false;
    for(uint64_t i=n;i<w.node_slots();++i)if(w.node_at(i).active)return false;for(uint64_t i=e;i<w.edge_slots();++i)if(w.edge_at(i).active)return false;return true;}};
void transaction(){memory_budget source_memory{16*mib},work_memory{16*mib};graph source{};error e{};REQUIRE(fc::emit(nested(),source,options(&source_memory),e));fitch_test::frozen original{source};
  auto working_options=options(&work_memory);working_options.root_boundary={&source.genome_storage,source.nodes[source.root].genome};
  {working_tree w{};REQUIRE(w.initialize(source,working_options,e));frozen_work before{w};spr_result out{.src=777,.dst=888};const saved old{out};spr_trial_token token{};
    CHECK(!w.apply(3,4,out,e)&&e.code==errc::invalid_graph&&e.offset==4&&old.matches(out)&&before.same(w));
    CHECK(!w.begin_trial(3,4,out,token,e)&&!w.trial_pending()&&old.matches(out)&&before.same(w));
    const uint64_t bad[][2]{{3,2},{0,3},{3,0},{3,3},{2,3},{1,5}};for(const auto& p:bad)CHECK(!w.apply_regraft(p[0],p[1],out,e)&&e.code==errc::invalid_graph&&old.matches(out)&&before.same(w));
    // Default initialization reserves exactly six inverse-ID entries. The next graft must grow that index before publication.
    const auto headroom=work_memory.limit()-work_memory.current();REQUIRE(work_memory.charge(headroom,e));
    CHECK(!w.apply_regraft(3,4,out,e)&&e.code==errc::resource_limit&&old.matches(out)&&before.same(w)&&w.node_slots()==6&&w.edge_slots()==5&&w.metrics.budget_failures==1);
    work_memory.uncharge(headroom);REQUIRE(w.apply_regraft(3,4,out,e)&&w.validate(e));
    CHECK(out.suppressed&&out.old_parent==2&&out.old_destination_parent==2&&out.bridge_child==4&&out.new_parent==6&&out.removed_count==3&&out.new_count==3&&
      w.live_node_count()==6&&w.live_edge_count()==5&&w.node_slots()==7&&w.edge_slots()==8&&!w.node_at(2).active&&w.tree_root()==1&&
      w.node_at(6).genome.id==source.nodes[1].genome.id&&w.node_at(6).genome.count==source.nodes[1].genome.count&&fc::bits(w.edge_at(0).weight)==fc::bits(-0.0f)&&w.edge_at(2).weight==11);
    for(unsigned i=0;i<3;++i){CHECK(!w.edge_at(out.removed_edges[i]).active&&w.edge_at(out.new_edges[i]).active&&w.edge_at(out.new_edges[i]).weight==1);for(unsigned j=0;j<i;++j)CHECK(out.removed_edges[i]!=out.removed_edges[j]);}
    CHECK(w.edge_at(out.new_edges[0]).parent==1&&w.edge_at(out.new_edges[0]).child==6&&w.edge_at(out.new_edges[1]).parent==6&&w.edge_at(out.new_edges[1]).child==4&&w.edge_at(out.new_edges[2]).child==3);
    REQUIRE(w.apply_regraft(4,3,out,e)&&w.validate(e));CHECK(out.new_parent==7&&out.old_parent==6&&!w.node_at(2).active&&!w.node_at(6).active&&w.node_at(7).active&&w.edge_slots()==11);
    frozen_work gapped{w};REQUIRE(w.begin_trial(3,5,out,token,e));const auto metrics=w.metrics;const saved pending_out{out};
    CHECK(!w.apply_regraft(4,3,out,e)&&pending_out.matches(out)&&!memcmp(&metrics,&w.metrics,sizeof metrics));REQUIRE(w.rollback_trial(token,e));CHECK(gapped.same(w));
  }CHECK(!work_memory.current()&&original.unchanged(source));
  {working_tree w{};REQUIRE(w.initialize(source,working_options,e));spr_result out{};REQUIRE(w.apply_regraft(2,5,out,e)&&w.validate(e));
    CHECK(out.old_parent==1&&out.old_destination_parent==1&&out.bridge_child==5&&out.new_parent==6&&w.tree_root()==6&&!w.node_at(1).active&&out.new_count==3&&out.removed_count==3&&
      w.node_at(6).genome.id==source.nodes[0].genome.id&&w.node_at(6).genome.count==source.nodes[0].genome.count&&w.edge_at(out.new_edges[0]).parent==0&&w.edge_at(out.new_edges[0]).weight==1&&
      w.edge_at(3).weight==2&&w.edge_at(4).weight==3&&w.boundary().genome.id==source.nodes[0].genome.id);
  }CHECK(!work_memory.current()&&original.unchanged(source));}
void scored(){scored_spr_test::output_record kept{};error e{};
  {memory_budget memory{16*mib};graph source{};REQUIRE(fc::emit(nested(),source,options(&memory),e));fitch_test::frozen frozen{source};constexpr scored_spr_pair pair{3,4};
    {scored_spr_test::output_record empty{};auto j=scored_spr_test::job(empty,source,13,&pair,1);j.options.snapshot.root_boundary={&source.genome_storage,source.nodes[0].genome};
      CHECK(score_spr_candidate(j,e)&&j.status==scored_spr_status::exhausted&&j.metrics.attempted==1&&j.metrics.rejected==1&&!j.metrics.accepted&&!empty.output.finalized&&!empty.snapshot.finalized);}
    auto j=scored_spr_test::job(kept,source,13,&pair,1);j.options.allow_binary_sibling_regraft=true;j.options.snapshot.root_boundary={&source.genome_storage,source.nodes[0].genome};j.options.output.root_boundary=j.options.snapshot.root_boundary;
    REQUIRE(score_spr_candidate(j,e));CHECK(j.status==scored_spr_status::scored&&j.metrics.attempted==1&&!j.metrics.rejected&&j.metrics.accepted==1&&j.metrics.move.new_count==3&&j.metrics.move.removed_count==3&&
      j.metrics.reassignment.source_score==3&&j.metrics.reassignment.score==1&&!j.metrics.reassignment.ua_score&&j.metrics.validation.score==1&&!j.metrics.validation.ua_score&&
      fitch_test::base(kept.snapshot,0,1)==1&&fitch_test::base(kept.output,0,1)==1&&frozen.unchanged(source));
    for(unsigned i=0;i<2;++i){memory_budget tiny{1};scored_spr_test::output_record failed{};auto bad=scored_spr_test::job(failed,source,13,&pair,1);bad.options.allow_binary_sibling_regraft=true;
      bad.options.snapshot.root_boundary={&source.genome_storage,source.nodes[0].genome};bad.options.output.root_boundary=bad.options.snapshot.root_boundary;if(i)bad.options.output.memory=&tiny;else bad.options.snapshot.max_nodes=5;
      CHECK(!score_spr_candidate(bad,e)&&e.code==errc::resource_limit&&bad.status==scored_spr_status::failed&&frozen.unchanged(source));if(i)CHECK(bad.metrics.accepted==1&&failed.snapshot.finalized&&!failed.output.finalized);}
  }
  auto o=options(&kept.output_memory);o.root_boundary={&kept.output.genome_storage,kept.output.nodes[0].genome};CHECK(validate_semantics(kept.output,o,e));
  // Fixed C UA makes both interiors C; the only change is root C to leaf c A. The reference-only helper is inapplicable here.
  CHECK(fitch_test::payload(kept.snapshot,kept.output)&&kept.output.nodes.size()==6&&kept.output.edges.size()==5&&kept.output.mutations.size()==1&&kept.output.alleles.size()==1);
  for(uint64_t n=0;n<kept.output.nodes.size();++n)for(int32_t p=1;p<=3;++p)CHECK(fitch_test::base(kept.output,n,p)==int32_t(p==1&&kept.output.nodes[n].source_id!=5));
  const auto& mutation=kept.output.mutations[0];CHECK(mutation.position==1&&mutation.parent==1&&mutation.has_reference&&!mutation.reference&&mutation.allele_count==1&&!kept.output.alleles[mutation.alleles_begin]);}
larch3::workspace_options workspace_options(){larch3::workspace_options o{};o.storage=storage_backend::chain;o.workers=1;o.aggregate_bytes=512*mib;o.max_nodes=64;o.max_edges=256;o.merge_bytes=32*mib;
  o.controller_bytes=o.output_bytes=16*mib;o.working_bytes=o.seed_bytes=8*mib;o.score_bytes=0;o.max_search_nodes=32;o.max_search_leaves=8;o.tile_sites=2;return o;}
void saved_effects(const char* path){memory_budget main{64*mib},parse{16*mib};error e{};
  {larch3::workspace w{main,workspace_options()};larch3::object_handle input{},held{};larch3::merger_handle h{};larch3::resident_merger_begin_report begin{};larch3::resident_merger_prepared_publish_report publication{};
    REQUIRE(w.load("source",path,input,e)&&w.begin_merger("builder",input,h,begin,e)&&w.drop_graph(input,e)&&w.publish_merger_prepared("held",h,held,publication,e));const auto* prior=w.graph_view(held,e);REQUIRE(prior);fitch_test::frozen frozen{*prior};
    larch3::random_run_options p{};p.total_iterations=3;p.rounds.move_seed=1979;p.rounds.source_bytes=p.rounds.tree_bytes=16*mib;p.rounds.max_alternatives=1;p.rounds.total_attempts=100;larch3::resident_merger_random_chunk_report r{};
    REQUIRE(w.begin_merger_random(h,12,p,r,e));const auto& a=r.work.last.alternatives[0];CHECK(r.after.next_iteration==1&&r.after.generated==1&&r.after.rejected_pairs==4&&r.after.public_add_attempts==2&&r.after.rng_draws==10&&
      a.generated&&a.added&&a.attempt==5&&a.src==3&&a.dst==2&&a.metrics.move.removed_count==3&&a.metrics.move.new_count==3&&a.metrics.reassignment.source_score==2&&a.metrics.reassignment.score==1&&a.metrics.reassignment.ua_score==1);
    FILE* file=tmpfile();REQUIRE(file);CHECK(larch3::write_merger_random_chunk_response(file,"copy",true,r));fclose(file);
    for(unsigned i=0;i<3;++i){auto bad=r;if(!i)bad.work.last.alternatives[0].added=false;if(i==1)++bad.after.rng_draws;if(i==2)--bad.work.generated;
      file=tmpfile();REQUIRE(file);CHECK(!larch3::write_merger_random_chunk_response(file,"copy",true,bad)&&ftell(file)==0);fclose(file);}
    larch3::resident_merger_random_status_report before{},after{};REQUIRE(w.inspect_merger_random(h,before,e));const saved state{before.state};auto bad=p;bad.rounds.max_alternatives=2;const auto current=main.current(),allocations=main.allocation_count(),reserved=w.reserved_bytes();
    CHECK(!w.collect_merger_random_chunk(h,12,bad,before.state,r,e)&&!r.admitted&&e.code==errc::invalid_graph&&state.matches(before.state)&&main.current()==current&&main.allocation_count()==allocations&&w.reserved_bytes()==reserved);
    larch3::command_frontend f{parse};larch3::dispatch_result d{};constexpr char source[]="merger_optimize_step(builder,1);drop(held);";REQUIRE(f.begin({reinterpret_cast<const uint8_t*>(source),sizeof source-1},e)&&f.refine(4,e)==larch3::parse_status::ready);
    int descriptors[2]{};REQUIRE(!pipe(descriptors)&&!close(descriptors[0]));const auto previous=signal(SIGPIPE,SIG_IGN);REQUIRE(previous!=SIG_ERR);FILE* sink=fdopen(descriptors[1],"w");REQUIRE(sink&&!setvbuf(sink,nullptr,_IONBF,0));
    CHECK(!f.dispatch(w,sink,d,e)&&e.code==errc::io&&d.committed_commands==1);fclose(sink);signal(SIGPIPE,previous);REQUIRE(w.inspect_merger_random(h,after,e));
    CHECK(after.state.progress.next_iteration==2&&after.state.progress.generated==2&&after.state.progress.baseline_added==2&&after.state.progress.public_add_attempts==4&&after.state.progress.rng_draws==24&&
      after.state.progress.final_rng_state==17084516132910932002ULL&&!after.state.progress.terminal&&w.graph_view(held,e)==prior&&frozen.unchanged(*prior));const saved final{after.state};const auto done_allocations=main.allocation_count();
    CHECK(!f.dispatch(w,nullptr,d,e)&&d.committed_commands==1&&main.allocation_count()==done_allocations);REQUIRE(w.inspect_merger_random(h,after,e));CHECK(final.matches(after.state));
    larch3::object_handle output{};REQUIRE(w.publish_merger_prepared("current",h,output,publication,e));const auto* graph=w.graph_view(output,e);REQUIRE(graph);auto expected=quiet();expected.arcs[1].weight=expected.arcs[2].weight=1;memory_budget scratch{8*mib};CHECK(fc::science(*graph,expected,scratch,e));
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));CHECK(!retired.released.current_bytes&&frozen.unchanged(*prior)&&fc::science(*graph,expected,scratch,e));
    file=tmpfile();REQUIRE(file);CHECK(larch3::write_merger_random_status_response(file,"retired",after));fclose(file);
  }CHECK(!main.current()&&!parse.current());}
} // namespace
int main(){transaction();scored();char directory[]="/tmp/ogi-random-regraft-guards-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/source.pb",directory);
  {memory_budget memory{16*mib},writer{8*mib};graph g{};error e{};if(!fc::emit(quiet(),g,{.memory=&memory},e)||!save_native(g,path,writer,e))return 1;}saved_effects(path);CHECK(!unlink(path)&&!rmdir(directory));
  if(!failures)puts("random sibling regraft guards pass");return failures?1:0;}
