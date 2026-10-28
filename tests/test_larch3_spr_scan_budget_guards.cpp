#include "spr_min_collect_fixture.hpp"
#include "fitch_fixture.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/radius_spr_collect.hpp>
#include <ogi_phylo/sampling.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace ct=collect_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool value,int line){if(!value){fprintf(stderr,"soft scan budget guard %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
template<class T>struct saved{uint8_t bytes[sizeof(T)]{};explicit saved(const T& v){memcpy(bytes,&v,sizeof v);}bool matches(const T& v)const{return !memcmp(bytes,&v,sizeof v);}};
load_options options(memory_budget* memory=nullptr){return {.memory=memory,.workers=1,.max_nodes=128,.max_edges=512};}
struct bank{memory_budget work{8*mib},score{8*mib};working_tree tree{};radius_spr_parallel_lane lane{.working=&tree,.working_memory=&work,.memory=&score};radius_spr_candidate candidates[5]{};radius_spr_rank rank{};
  radius_spr_ranked_packet_job job(const graph& source){radius_spr_ranked_packet_job p{};auto& j=p.scan;j.source=&source;j.options=options();j.algorithm={2,8,1000000};j.operation={3,28,working_fitch_scoring::affected_ancestors};j.max_moves=1;j.lanes=&lane;j.lane_count=1;j.candidates=candidates;j.candidate_capacity=5;j.ranks=&rank;j.rank_capacity=1;j.trial_history=spr_trial_history::reuse_scratch;return p;}
};
void native(unsigned mode){memory_budget sm{16*mib},control{16*mib},tiny{1};graph source{};error e{};REQUIRE(ct::selected_tree(source,options(&sm),e));fitch_test::frozen frozen{source};ogi::stop_source stop{};if(mode==1)REQUIRE(stop.request_stop());
  {sampling_executor executor{};REQUIRE(executor.initialize(1,{.memory=&control,.workers=1,.aggregate_owned_bytes=128*mib,.cancellation=stop.get_token()},e));const auto held=control.current();bank b{};if(mode==2)b.lane.memory=&tiny;auto p=b.job(source);sampling_spr_batch_metrics batch{};const saved old_job{p};const saved old_batch{batch};const saved old_lane{b.lane};const saved old_candidates{b.candidates};const saved old_rank{b.rank};
    CHECK(!executor.run_radius_spr_ranked_prefix(p,0,batch,e,mode?__UINT64_MAX__:0));
    if(!mode)CHECK(e.code==errc::invalid_graph&&old_job.matches(p)&&old_batch.matches(batch)&&old_lane.matches(b.lane)&&old_candidates.matches(b.candidates)&&old_rank.matches(b.rank)&&!b.work.current());
    else CHECK(e.code==(mode==1?errc::unsupported:errc::resource_limit)&&!p.checkpoint.available&&!p.checkpoint.budget_exhausted&&p.checkpoint.max_scan_ns==__UINT64_MAX__&&!p.checkpoint.completed_packets&&!p.scan.report.scan.ranked_moves&&!batch.submitted&&old_candidates.matches(b.candidates)&&p.scan.report.scan.cancelled==(mode==1));
    CHECK(control.current()==held&&!b.score.current()&&!tiny.current()&&!b.tree.trial_pending()&&frozen.unchanged(source));
  }CHECK(!control.current());
}
bool payload(const fitch_test::frozen& f,const graph& g){bool equal=f.count==fitch_test::frozen::size(g);if(equal)f.transfer(g,nullptr,equal);return equal&&!memcmp(&f.metrics,&g.metrics,sizeof f.metrics)&&!memcmp(&f.genomes,&g.genome_storage.metrics(),sizeof f.genomes);}
bool drained(const larch3::resident_spr_checkpoint_report& r){if(r.controller.current_bytes||r.main_working.current_bytes||r.output.current_bytes)return false;for(unsigned i=0;i<4;++i)if(r.lane_working[i].current_bytes||r.lane_scoring[i].current_bytes)return false;return true;}
void resident(const char* path){memory_budget main{64*mib};error e{};larch3::workspace_options settings{};settings.workers=1;settings.aggregate_bytes=512*mib;settings.controller_bytes=16*mib;settings.working_bytes=8*mib;settings.score_bytes=1;settings.output_bytes=16*mib;settings.max_nodes=128;settings.max_edges=512;settings.max_search_nodes=64;settings.max_search_leaves=16;settings.tile_sites=2;settings.max_active_sites=8;settings.max_node_site_work=1000000;settings.radius_scoring=working_fitch_scoring::affected_ancestors;
  {larch3::workspace w{main,settings};larch3::object_handle source{};REQUIRE(w.load("source",path,source,e));const auto* g=w.graph_view(source,e);REQUIRE(g);fitch_test::frozen frozen{*g};const auto held=main.current();auto out=source;larch3::resident_spr_checkpoint_report r{};
    CHECK(!w.spr_checkpoint("failed",source,{3,28,5,0,0,__UINT64_MAX__},out,r,e)&&e.code==errc::resource_limit);
    CHECK(r.attempted&&!r.scanned&&!r.published&&!r.checkpoint.available&&!r.checkpoint.budget_exhausted&&r.operation.max_scan_ns==__UINT64_MAX__&&drained(r)&&out.owner==source.owner&&out.slot==source.slot&&out.generation==source.generation&&w.object_count()==1&&w.graph_view(source,e)==g&&main.current()==held&&payload(frozen,*g));
  }CHECK(!main.current());
}
void authored(){memory_budget main{64*mib},parser{16*mib};error e{};
  {larch3::workspace w{main,{}};larch3::command_frontend f{parser};constexpr const char* commands[]{"spr_checkpoint(bad,missing,3,28,5,1,0,18446744073709551615);","spr_checkpoint(bad,missing,3,28,5,1,0,18446744073709551616);"};
    for(const auto command:commands){larch3::dispatch_result result{};const byte_view input{reinterpret_cast<const uint8_t*>(command),strlen(command)};const bool okay=f.begin(input,e)&&f.refine(1,e)==larch3::parse_status::ready&&f.dispatch(w,nullptr,result,e);CHECK(!okay&&strstr(e.message,"MS")&&!result.committed_commands&&!w.object_count()&&!main.current());}
  }CHECK(!main.current()&&!parser.current());
}
}
int main(){char directory[]="/tmp/ogi-spr-budget-guard-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/source.pb",directory);
  {memory_budget sm{16*mib},writer{8*mib};graph source{};error e{};if(!ct::selected_tree(source,options(&sm),e)||!save_native(source,path,writer,e))return 1;}
  for(unsigned mode=0;mode<3;++mode)native(mode);resident(path);authored();CHECK(!unlink(path)&&!rmdir(directory));return failures?1:0;
}
