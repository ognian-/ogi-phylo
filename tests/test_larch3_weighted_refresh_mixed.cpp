#include "weighted_radii_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace fc=final_context_test;
namespace wr=weighted_radii_test;
namespace wb=weighted_best_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
int failures{};
void check(bool good,int line){if(!good){fprintf(stderr,"weighted refresh mixed assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
fc::model star(){fc::model m{};m.nodes=6;for(unsigned n=1;n<6;++n)m.state[n][0]=1;
  fc::add(m,0,1,0,-0.0f);for(unsigned n=2;n<6;++n){m.name[n]=uint8_t('a'+n-2);fc::add(m,1,n,n-2,float(n));}return m;}
fc::model context(unsigned state){auto m=wb::proper_base(state);m.state[7][0]=1;return m;}
fc::model balanced(){fc::model m{};m.nodes=8;for(unsigned n=1;n<8;++n)m.state[n][0]=1;
  for(unsigned n=4;n<8;++n)m.name[n]=uint8_t('a'+n-4);
  const fc::arc arcs[]{{0,1,0,-0.0f},{1,2,0,31},{1,3,1,32},{2,4,0,33},{2,5,1,34},{3,6,0,35},{3,7,1,36}};
  for(auto a:arcs)fc::add(m,a.parent,a.child,a.clade,a.weight);return m;}
// Full semantic roles; AAA ABC/AB and GAA exterior remain in the owned DAG.
// Identity includes each sorted child partition, not merely its leaf set.
fc::model expected(){fc::model m{};m.nodes=20;for(unsigned n=1;n<20;++n)m.state[n][0]=1;
  m.state[3][0]=2;m.state[4][0]=m.state[5][0]=0;for(unsigned n=6;n<10;++n)m.name[n]=uint8_t('a'+n-6);
  const fc::arc arcs[]{
    {0,1,0,-0.0f},{1,6,0,2},{1,7,1,3},{1,8,2,4},{1,9,3,5},
    {0,2,0,11},{0,3,0,11},{2,4,0,-0.0f},{2,9,1,14},{3,4,0,-0.0f},{3,9,1,14},
    {4,5,0,17},{4,8,1,18},{5,6,0,19},{5,7,1,20},
    {0,10,0,-0.0f},{10,11,0,31},{10,12,1,32},{11,6,0,19},{11,7,1,20},{12,8,0,35},{12,9,1,36},
    {2,13,0,-0.0f},{3,13,0,-0.0f},{13,11,0,17},{13,8,1,18},
    {0,14,0,1},{14,15,0,1},{14,8,1,35},{15,11,0,1},{15,9,1,1},
    {2,16,0,-0.0f},{3,16,0,-0.0f},{16,17,0,1},{16,7,1,1},{17,6,0,1},{17,8,1,1},
    {2,18,0,-0.0f},{3,18,0,-0.0f},{18,6,0,1},{18,19,1,1},{19,7,0,1},{19,8,1,1}};
  for(auto a:arcs)fc::add(m,a.parent,a.child,a.clade,a.weight);return m;}
uint64_t mix(uint64_t x){x=(x^(x>>30))*0xbf58476d1ce4e5b9ULL;x=(x^(x>>27))*0x94d049bb133111ebULL;return x^(x>>31);}
uint64_t first_draw(uint64_t seed,uint64_t id){constexpr uint64_t step=0x9e3779b97f4a7c15ULL;return mix((seed^mix(id+step))+step);}
struct inventory{larch3::object_handle handles[16]{};unsigned count{};void add(larch3::object_handle h){handles[count++]=h;}};
bool load(larch3::workspace& w,const char* name,const char* path,inventory& held,larch3::object_handle& out,error& e){
  if(!w.load(name,path,out,e))return false;held.add(out);return true;}
bool assigned(larch3::workspace& w,larch3::object_handle input,const char* raw_name,const char* assigned_name,
              uint64_t id,inventory& held,larch3::object_handle& out,error& e){
  larch3::object_handle raw{},objects[4]{};if(!w.sample(raw_name,input,1979,id,raw,e))return false;held.add(raw);
  const larch3::resident_fitch_request request{raw,assigned_name};larch3::resident_fitch_report report{};
  if(!w.fitch_trees(&request,1,objects,report,e))return false;out=objects[0];held.add(out);return true;}
void run(const char* const* paths,storage_backend storage,uint32_t workers,bool fallback){
  memory_budget main{64*mib},scratch{16*mib};error e{};auto o=larch3_test::options(storage,workers);
  o.aggregate_bytes=2048*mib;o.merge_bytes=64*mib;o.output_bytes=32*mib;o.controller_bytes=32*mib;o.working_bytes=16*mib;
  {larch3::workspace w{main,o};inventory held{};larch3::object_handle base[4]{},proper_source{},whole{},proper{};
    for(unsigned i=0;i<4;++i){char name[24]{};snprintf(name,sizeof name,"base%u",i);REQUIRE(load(w,name,paths[i],held,base[i],e));}
    larch3::merger_handle merger{};larch3::resident_merger_begin_report began{};larch3::resident_merger_add_report added{};
    REQUIRE(w.begin_merger("builder",base[0],merger,began,e));for(unsigned i=1;i<4;++i)REQUIRE(w.add_merger(merger,base[i],added,e));
    REQUIRE(load(w,"proper_source",paths[4],held,proper_source,e)&&
      assigned(w,base[3],"raw_whole","whole",12,held,whole,e)&&assigned(w,proper_source,"raw_proper","proper",13,held,proper,e));
    while(held.count<16){char name[24]{};snprintf(name,sizeof name,"held%u",held.count);larch3::object_handle h{};REQUIRE(load(w,name,paths[0],held,h,e));}
    const auto* gwhole=w.graph_view(whole,e);const auto* gproper=w.graph_view(proper,e);REQUIRE(gwhole&&gproper);
    fitch_test::frozen frozen_whole{*gwhole},frozen_proper{*gproper};const auto reserved=w.reserved_bytes(),current=main.current();
    const larch3::object_handle trees[]{whole,proper};
    const larch3::automatic_clade_options s{.iteration=1,.switch_after=1,.min_leaves=3,.max_leaves=fallback?3u:4u,.selection_seed=7,.radius=2,.pair_cap=32};
    larch3::weighted_radius_options p{};p.max_stages=2;p.refresh_whole=true;p.refresh_seed=0;p.refresh_source_bytes=32*mib;
    p.scoring.novelty_coefficient=-1;p.scoring.max_moves=1;p.scoring.query_bytes=16*mib;
    larch3::resident_merger_auto_radii_report r{};REQUIRE(w.collect_merger_auto_radii(merger,trees,2,12,s,p,r,e));
    const auto& c=r.last.common;const auto& refresh=r.last_refresh;
    CHECK(r.completed&&r.radius_bound_reached&&!r.stage_limit_reached&&r.attempted_stages==2&&r.completed_stages==2&&
      r.refresh_attempts==1&&r.refresh_completed==1&&r.baseline_added==3&&r.alternatives_added==3&&r.public_add_attempts==6&&
      r.completed_per_row[0]==1&&r.completed_per_row[1]==2&&r.source_generation[0]==1&&!r.source_generation[1]&&
      r.depth[0]==1&&r.radius_bound[0]==2&&r.depth[1]==2&&r.radius_bound[1]==4&&
      c.status.nodes==20&&c.status.edges==43&&c.merge.graphs_added==6&&c.merge.source_nodes==46&&c.merge.source_edges==40&&
      c.merge.fragment_calls==4&&c.merge.fragment_context_attachments==8&&c.merge.duplicate_nodes==41&&c.merge.duplicate_edges==21&&
      w.object_count()==16&&w.reserved_bytes()==reserved&&main.current()==current&&frozen_whole.unchanged(*gwhole)&&frozen_proper.unchanged(*gproper));
    CHECK(c.rows[0].whole&&!c.rows[0].proper&&c.rows[0].no_eligible==fallback&&c.rows[1].proper&&!c.rows[1].whole&&
      c.rows[1].boundary_entries==1&&c.rows[1].selection.selected_node==2&&!c.rows[0].selection.rng_draws&&c.rows[1].selection.rng_draws==uint64_t(!fallback));
    if(!fallback)CHECK(c.rows[1].selection.ticket==2&&c.rows[1].selection.total_weight==3&&
      c.rows[1].selection.initial_rng_state==16073233977741239344ULL);
    // Four minimum UA edges; CAA-context has TWO inner worlds but one root
    // choice. This locally-uniform keyed draw selects the literal STAR.
    CHECK(first_draw(0,14)==17391137031183575780ULL&&first_draw(0,14)%4==0&&refresh.trigger_stage==0&&refresh.next_radius==4&&refresh.generation==1&&
      refresh.count==1&&refresh.rows[0].id==14&&refresh.rows[0].sampling.rng_draws==1&&refresh.rows[0].nodes==6&&refresh.rows[0].edges==5&&
      refresh.rows[0].score==1&&refresh.rows[0].ua_score==1&&refresh.rows[0].old_depth==2&&refresh.rows[0].new_depth==1&&!refresh.rows[1].active);
    CHECK(r.private_whole_source[0]&&!r.private_whole_source[1]&&r.working_initializations[0]==2&&r.working_initializations[1]==1&&
      r.temporary_initializations[0]==1&&!r.temporary_initializations[1]&&r.retired_work[0].generations==1&&!r.retired_work[1].generations&&
      r.retired_work[0].node_slots==25&&r.retired_work[0].edge_slots==75&&c.phase.jobs[0].working.node_slots==6&&c.phase.jobs[0].working.edge_slots==5&&
      c.phase.jobs[1].working.node_slots==24&&c.phase.jobs[1].working.edge_slots==77&&
      r.stages[0].active_count==2&&r.stages[1].active_count==1&&!r.stages[1].active[0]&&r.stages[1].active[1]&&
      r.stages[1].source_generation[0]==1&&!r.stages[1].source_generation[1]&&c.last.batch.succeeded==1&&
      !c.last.jobs[0].begun&&c.last.jobs[1].begun&&c.last.jobs[1].rolled_back&&c.last.jobs[1].assignment.verified);
    CHECK(!r.last.selected_count[0]&&r.last.selected_count[1]==1&&r.last.selected[1][0].move.candidate_index==4&&
      r.last.selected[1][0].move.src==4&&r.last.selected[1][0].move.dst==5&&r.last.selected[1][0].novel_partitions==2&&
      r.last.selected[1][0].cost==-2&&!r.last.selected[1][0].move.score&&!r.last.selected[1][0].move.ua_score);
    CHECK(c.reserved_bytes==reserved+o.controller_bytes+2*(o.working_bytes+2*o.output_bytes+p.scoring.query_bytes)+p.refresh_source_bytes&&
      !c.controller.current_bytes&&!r.refresh_source.current_bytes&&r.refresh_source.allocations);
    for(unsigned i=0;i<2;++i)CHECK(!c.extracted[i].current_bytes&&!c.working[i].current_bytes&&!c.assigned[i].current_bytes&&!r.last.query[i].current_bytes);
    for(unsigned i=0;i<held.count;++i)REQUIRE(w.drop_graph(held.handles[i],e));
    larch3::object_handle output{};larch3::resident_merger_prepared_publish_report publication{};larch3::resident_merger_retire_report retired{};
    REQUIRE(w.publish_merger_prepared("owned",merger,output,publication,e)&&w.retire_merger(merger,retired,e));const auto* g=w.graph_view(output,e);REQUIRE(g);
    CHECK(g->mutations.size()==14&&wr::science(*g,expected(),scratch,e));
  }CHECK(!main.current()&&!scratch.current());}
} // namespace
int main(){
  char directory[]="/tmp/ogi-weighted-refresh-mixed-XXXXXX";if(!mkdtemp(directory))return 1;
  char files[5][512]{};const char* paths[5]{};
  for(unsigned i=0;i<5;++i){snprintf(files[i],sizeof files[i],"%s/source%u.pb",directory,i);paths[i]=files[i];
    memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};const auto model=i==0?star():i==1?context(1):i==2?context(2):i==3?balanced():wb::proper_source();
    if(!fc::emit(model,g,{.memory=&memory},e)||!save_native(g,files[i],writer,e))return 1;}
  run(paths,storage_backend::chain,1,true);run(paths,storage_backend::cdra,4,true);run(paths,storage_backend::chain,1,false);
  for(auto path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));if(!failures)puts("mixed whole-only keyed refresh, fixed CAA fragment, literal20/43/14 union, packed IDs/history and owned source-free science pass");
  return failures?1:0;
}
