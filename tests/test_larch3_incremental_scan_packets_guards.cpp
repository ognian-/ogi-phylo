#include "final_context_fixture.hpp"
#include "../src/larch3_fanout_response.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace fc=final_context_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool v,int line){if(!v){fprintf(stderr,"resident incremental packet guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
fc::model star(){fc::model m{};m.nodes=10;fc::add(m,0,1,0,-0.0f);for(unsigned i=0;i<8;++i){m.name[2+i]=uint8_t('a'+i);m.state[2+i][0]=uint8_t(i/2);fc::add(m,1,2+i,i,float(i+2));}return m;}
bool wide(graph& g,memory_budget& memory,error& e){load_options o{.memory=&memory};if(!g.initialize({.nodes=10,.edges=9,.mutations=384,.alleles=384,.strings=72,.samples=8},o,e))return false;for(unsigned p=0;p<64;++p)g.strings[p]='A';g.reference_sequence={0,64};for(unsigned n=0;n<10;++n){g.nodes[n].source_id=n;if(n<2)continue;const auto s=n-2;g.strings[64+s]=uint8_t('a'+s);g.samples[s]={64+s,1};g.nodes[n].sample_count=1;g.nodes[n].samples_begin=s;g.nodes[n].compat_sample_present=true;g.nodes[n].compat_sample=g.samples[s];}
  uint64_t mutation{};for(unsigned edge=0;edge<9;++edge){const auto child=edge+1;auto& arc=g.edges[edge];arc={.source_id=int64_t(edge),.parent=edge?1u:0u,.child=child,.clade=edge?edge-1:0,.mutation_begin=mutation,.weight=edge?float(edge+1):-0.0f};const auto allele=child>=2?(child-2)/2:0;if(allele)for(int32_t p=1;p<=64;++p){g.mutations[mutation]={.position=p,.parent=0,.reference=0,.has_reference=true,.alleles_begin=mutation,.allele_count=1};g.alleles[mutation++]=allele;++arc.mutation_count;}}return mutation==384&&finalize_graph(g,o,e);}
larch3::workspace_options options(working_fitch_scoring scoring=working_fitch_scoring::affected_ancestors){larch3::workspace_options o{};o.workers=4;o.storage=storage_backend::cdra;o.aggregate_bytes=768*mib;o.max_nodes=128;o.max_edges=512;o.merge_bytes=32*mib;o.controller_bytes=o.output_bytes=16*mib;o.working_bytes=o.seed_bytes=o.score_bytes=8*mib;o.max_search_nodes=64;o.max_search_leaves=8;o.tile_sites=2;o.max_active_sites=64;o.radius_scoring=scoring;return o;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e){larch3::object_handle input{};larch3::resident_merger_begin_report r{};return w.load("source",path,input,e)&&w.begin_merger("builder",input,h,r,e)&&w.drop_graph(input,e);}
larch3::fanout_materialization_options material(uint64_t packet=3,uint64_t output=16*mib){larch3::fanout_materialization_options m{4,4*mib,output};m.packet_pairs=packet;return m;}
void released(const larch3::resident_merger_walk_fanout_report& r){CHECK(!r.common.source_budget.current_bytes&&!r.common.controller.current_bytes);for(unsigned i=0;i<4;++i)CHECK(!r.common.working[i].current_bytes&&!r.common.assigned[i].current_bytes);CHECK(!r.fanout.materialization_waves.working.current_bytes&&!r.fanout.materialization_waves.assigned.current_bytes);}
bool number(const char* line,const char* key,uint64_t expected){char needle[128]{};snprintf(needle,sizeof needle," %s=",key);const auto* at=strstr(line,needle);if(!at)return false;at+=strlen(needle);char* end{};const auto value=strtoull(at,&end,10);return end>at&&value==expected&&(!*end||*end==' '||*end=='\n');}
void wire(const larch3::resident_merger_walk_fanout_report& r){FILE* file=tmpfile();REQUIRE(file);char line[65536]{};CHECK(larch3::write_merger_walk_fanout_response(file,"historical",r)&&!fflush(file)&&!fseek(file,0,SEEK_SET)&&fgets(line,sizeof line,file));const auto& c=r.common.phase.parallel_walk.cohort.cache;
  if(r.fanout.materialization.packet_pairs)CHECK(number(line,"walk_parallel_cohort_cache_calls",c.calls)&&number(line,"walk_parallel_cohort_cache_scoring",uint64_t(c.scoring))&&number(line,"walk_parallel_cohort_cache_policy",uint64_t(c.policy))&&number(line,"walk_parallel_cohort_cache_baseline_node_site_cells",c.baseline_node_site_cells)&&number(line,"walk_parallel_cohort_cache_mask_write_bytes",c.mask_write_bytes));
  else CHECK(!strstr(line," walk_parallel_cohort_cache_calls="));fclose(file);}
void quota(const char* path){memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::resident_merger_walk_fanout_report r{};CHECK((10+64)*64>4096);CHECK(!w.walk_merger_fanout(h,1979,16,1,{2,128,64,1979},{2,128,2},material(3,4096),r,e)&&e.code==errc::resource_limit);const auto& p=r.common.phase.parallel_walk;const auto& c=p.cohort.cache;
    CHECK(r.common.baseline_added==1&&!r.common.endpoint_added&&r.common.merge.graphs_added==2&&!r.common.merge.add_failures&&p.attempted&&!p.completed&&c.calls==1&&c.scoring==working_fitch_scoring::affected_ancestors&&c.policy==radius_spr_walk_cache_policy::incremental&&c.build_attempts==1&&!c.builds&&!c.reuses&&!c.promotion_attempts&&!c.promotions&&
      !p.last_scan.scan.index.prepared&&!p.last_scan.scan.baseline_scored&&!p.execution.submitted&&!r.common.phase.jobs[0].search.rng_draws&&!r.common.phase.jobs[0].search.accepted_steps&&!r.fanout.attempted&&!r.fanout.parallel_scan.source_preparation.attempted);released(r);wire(r);
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));CHECK(!retired.released.current_bytes);
  }CHECK(!main.current());}
void histories(const char* path){larch3::resident_merger_walk_fanout_report history[3]{};error e{};
  for(unsigned mode=0;mode<3;++mode){const bool indexed=mode!=1,packet=mode!=2;memory_budget main{64*mib},scratch{16*mib};
    {larch3::workspace w{main,options(indexed?working_fitch_scoring::affected_ancestors:working_fitch_scoring::full_tree)};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::object_handle prior{};larch3::resident_merger_prepared_publish_report publication{};REQUIRE(w.publish_merger_prepared("prior",h,prior,publication,e));const auto* original=w.graph_view(prior,e);REQUIRE(original);fitch_test::frozen frozen{*original};auto& r=history[mode];
      CHECK(!w.walk_merger_fanout(h,1979,16,1,{2,128,2,1979},{2,1,2},material(packet?3:0),r,e)&&e.code==errc::resource_limit);const auto& p=r.common.phase.parallel_walk;const auto& c=p.cohort.cache;
      CHECK(r.common.baseline_added==1&&r.common.endpoint_added==1&&r.common.merge.graphs_added==3&&!r.common.merge.add_failures&&r.common.status.phase==larch3::merger_phase::ready&&r.common.phase.jobs[0].search.accepted_steps==2&&r.common.phase.jobs[0].search.score==6&&!r.common.phase.jobs[0].search.ua_score&&p.completed&&p.execution.scan_calls==2&&
        r.fanout.attempted&&!r.fanout.completed&&!r.fanout.ranked_moves&&!r.fanout.alternatives_added&&r.fanout.parallel_scan.native.scan.incomplete&&r.fanout.parallel_scan.native.scan.pairs==1&&!r.fanout.parallel_scan.batch.submitted&&frozen.unchanged(*original));
      if(packet){CHECK(c.calls==1&&c.scoring==(indexed?working_fitch_scoring::affected_ancestors:working_fitch_scoring::full_tree)&&c.policy==(indexed?radius_spr_walk_cache_policy::incremental:radius_spr_walk_cache_policy::rebuild)&&p.cohort.promotions_completed==1&&!p.execution.refresh_attempted&&r.fanout.parallel_scan.source_preparation.completed==1);
        if(indexed)CHECK(c.build_attempts==1&&c.builds==1&&c.reuses==1&&c.promotion_attempts==1&&c.promotions==1&&c.prepared_nodes==10&&c.active_sites==1&&c.mask_cells==10&&c.mask_bytes==12&&c.workspace_bytes>=c.mask_bytes&&c.baseline_node_site_cells==10&&c.baseline_edge_site_cells==9&&c.dirty_nodes==3&&c.node_site_cells==3&&c.edge_site_cells==10&&c.mask_write_bytes==3&&c.parent_writes==3&&c.appended_rows==1&&!c.reused_rows&&!p.last_scan.scan.index.prepared);
        else CHECK(!c.build_attempts&&!c.builds&&!c.reuses&&!c.promotion_attempts&&!c.promotions&&!c.prepared_nodes&&!c.mask_cells&&!c.mask_bytes&&!c.baseline_node_site_cells&&!c.node_site_cells&&!c.mask_write_bytes);}
      else CHECK(!c.calls&&c.policy==radius_spr_walk_cache_policy::rebuild&&!c.build_attempts&&!c.builds&&!c.reuses&&!c.mask_bytes&&!c.node_site_cells&&!p.cohort.forks_attempted&&p.execution.refresh_completed==1&&p.last_scan.scan.index.prepared&&!r.fanout.parallel_scan.source_preparation.attempted);
      released(r);wire(r);
      if(packet&&indexed)for(unsigned which=0;which<5;++which){auto bad=r;auto& phase=bad.common.phase.parallel_walk;auto& cache=phase.cohort.cache;auto& row=phase.rows[0].cohort.cache;if(!which){cache.scoring=row.scoring=working_fitch_scoring::full_tree;}if(which==1)++cache.baseline_node_site_cells;if(which==2)++cache.mask_bytes;if(which==3){++cache.mask_write_bytes;++row.mask_write_bytes;}if(which==4)cache.calls=row.calls=0;FILE* file=tmpfile();REQUIRE(file);CHECK(!larch3::write_merger_walk_fanout_response(file,"bad",bad)&&ftell(file)==0);fclose(file);}
      larch3::object_handle out{};larch3::resident_merger_retire_report retired{};REQUIRE(w.publish_merger_prepared("prefix",h,out,publication,e)&&w.retire_merger(h,retired,e));const auto* g=w.graph_view(out,e);REQUIRE(g);CHECK(!retired.released.current_bytes&&g->samples.size()==8&&validate_semantics(*g,{.memory=&scratch},e)&&validate_semantics_dense(*g,{.memory=&scratch},e)&&frozen.unchanged(*original));
    }CHECK(!main.current()&&!scratch.current());}
  // Reported selection/work belongs to its call, after its owners and later
  // workspaces with different scoring have retired. Formatting is report-only.
  CHECK(history[0].common.phase.parallel_walk.cohort.cache.policy==radius_spr_walk_cache_policy::incremental&&history[1].common.phase.parallel_walk.cohort.cache.policy==radius_spr_walk_cache_policy::rebuild);for(const auto& r:history)wire(r);
}
} // namespace
int main(){char directory[]="/tmp/ogi-resident-incremental-guards-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{},large[512]{};snprintf(path,sizeof path,"%s/star.pb",directory);snprintf(large,sizeof large,"%s/wide.pb",directory);
  {memory_budget memory{32*mib},writer{8*mib};graph g{},wide_source{};error e{};if(!fc::emit(star(),g,{.memory=&memory},e)||!wide(wide_source,memory,e)||!save_native(g,path,writer,e)||!save_native(wide_source,large,writer,e))return 1;}
  quota(large);histories(path);CHECK(!unlink(path)&&!unlink(large)&&!rmdir(directory));if(!failures)puts("resident incremental policy capture, planned quota, strict copied cache folds and historical paid-prefix reports pass");return failures?1:0;}
