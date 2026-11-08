#pragma once
// C331 originals: only completed C330 fixtures and public workflow contracts.
#include "weighted_refresh_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
namespace owner_bank_test {
using namespace ogi_phylo;
namespace ac=all_collect_test;namespace fc=final_context_test;
namespace rf=weighted_refresh_test;namespace wr=weighted_radii_test;
constexpr uint64_t mib=uint64_t{1}<<20;
inline int failures{};
inline void check(bool v,int line,const char* s){if(!v){fprintf(stderr,"owner-bank original line %d: %s\n",line,s);++failures;}}
#define OB_CHECK(v) ::owner_bank_test::check(bool(v),__LINE__,#v)
#define OB_REQUIRE(v) do{if(!(v)){::owner_bank_test::check(false,__LINE__,#v);return;}}while(false)
inline fc::model star(unsigned families=0){fc::model m{};m.nodes=10+2*families;fc::add(m,0,1,0,-0.0f);
  for(unsigned i=0;i<8;++i){m.name[2+i]=uint8_t('a'+i);m.state[2+i][0]=uint8_t(i/2);fc::add(m,1,2+i,i,float(i+2));}
  for(unsigned color=1;color<=families;++color){const auto root=8+2*color,graft=root+1;m.state[graft][0]=uint8_t(color);fc::add(m,0,root,0,-0.0f);
    unsigned clade{};for(unsigned i=0;i<8;++i){if(i==2*color){fc::add(m,root,graft,clade++,1);++i;}else fc::add(m,root,2+i,clade++,float(i+2));}
    fc::add(m,graft,2+2*color,0,1);fc::add(m,graft,3+2*color,1,1);}return m;}
struct files{char directory[64]{"/tmp/ogi-owner-bank-original-XXXXXX"};char base[256]{},tree[256]{},stars[256]{};bool good{};
  files(){if(!mkdtemp(directory))return;snprintf(base,sizeof base,"%s/base.pb",directory);snprintf(tree,sizeof tree,"%s/tree.pb",directory);snprintf(stars,sizeof stars,"%s/stars.pb",directory);
    const char* paths[]{base,tree,stars};for(unsigned i=0;i<3;++i){memory_budget source{32*mib},writer{8*mib};graph g{};error e{};
      const bool made=i==0?ac::ct::emit(g,{.memory=&source},e):i==1?ac::ct::selected_tree(g,{.memory=&source},e):fc::emit(star(),g,{.memory=&source},e);
      if(!made||!save_native(g,paths[i],writer,e)){fprintf(stderr,"fixture: %s\n",e.message);return;}}good=true;}
  ~files(){if(*base)unlink(base);if(*tree)unlink(tree);if(*stars)unlink(stars);rmdir(directory);}};
inline larch3::workspace_options options(unsigned workers=4){auto o=larch3_test::options(storage_backend::chain,workers);o.aggregate_bytes=1024*mib;o.controller_bytes=o.output_bytes=16*mib;o.tile_sites=1;return o;}
struct inputs{larch3::object_handle base{},tree{};larch3::merger_handle merger{};};
inline bool open(larch3::workspace& w,const char* base,const char* tree,inputs& h,error& e){larch3::resident_merger_begin_report began{};larch3::object_handle source{},raw{},out[4]{};
  if(!w.load("base",base,h.base,e)||!w.begin_merger("builder",h.base,h.merger,began,e)||!w.load("source",tree,source,e)||!w.sample("sample",source,1979,12,raw,e))return false;
  const larch3::resident_fitch_request request{raw,"assigned"};larch3::resident_fitch_report assigned{};
  if(!w.fitch_trees(&request,1,out,assigned,e)||!w.drop_graph(source,e)||!w.drop_graph(raw,e))return false;h.tree=out[0];return true;}
inline bool open_builder(larch3::workspace& w,const char* path,inputs& h,error& e){larch3::resident_merger_begin_report began{};return w.load("base",path,h.base,e)&&w.begin_merger("builder",h.base,h.merger,began,e);}
inline bool immutable(const fitch_test::frozen& f,const graph& g){bool same=f.count==fitch_test::frozen::size(g);if(same)f.transfer(g,nullptr,same);
  return same&&f.live==g.memory->current()&&!memcmp(&f.metrics,&g.metrics,sizeof f.metrics)&&!memcmp(&f.genomes,&g.genome_storage.metrics(),sizeof f.genomes);}
inline larch3::automatic_clade_options selection(){return {.switch_after=1,.min_leaves=2,.max_leaves=8,.selection_seed=1979,.radius=2,.pair_cap=64};}
inline larch3::weighted_collect_options scoring(unsigned scans,unsigned evaluations=1){larch3::weighted_collect_options p{};p.query_bytes=evaluations>1?16*mib:0;p.novelty_coefficient=evaluations>1?-1:0;
  p.delta_ceiling=-1;p.max_moves=4;p.scan_lanes=scans;p.evaluation_lanes=evaluations;if(evaluations>1){p.evaluation_work_bytes=4*mib;p.evaluation_output_bytes=16*mib;}return p;}
inline larch3::automatic_round_options rounds(unsigned scans=1,unsigned evaluations=1){larch3::automatic_round_options p{};p.sample_seed=1979;p.max_iterations=p.patience=1;p.source_bytes=p.initial_tree_bytes=32*mib;
  p.selection=selection();p.radii.max_stages=3;p.radii.refresh_whole=true;p.radii.refresh_seed=1979;p.radii.refresh_source_bytes=32*mib;p.radii.scoring=scoring(scans,evaluations);return p;}
inline bool publish(larch3::workspace& w,const inputs& h,larch3::object_handle& out,error& e){if(h.tree.owner&&!w.drop_graph(h.tree,e))return false;if(h.base.owner&&!w.drop_graph(h.base,e))return false;
  larch3::resident_merger_prepared_publish_report published{};larch3::resident_merger_retire_report retired{};
  if(!w.publish_merger_prepared("owned",h.merger,out,published,e)||!w.retire_merger(h.merger,retired,e))return false;OB_CHECK(!retired.released.current_bytes);return true;}
inline void drained(const larch3::resident_merger_auto_best_report& r){OB_CHECK(!r.common.controller.current_bytes&&!r.parallel.working.current_bytes&&!r.parallel.scoring.current_bytes&&
    !r.evaluation_waves.working.current_bytes&&!r.evaluation_waves.assigned.current_bytes&&!r.generation.scoring.current_bytes&&!r.verification.scoring.current_bytes);
  for(unsigned i=0;i<4;++i)OB_CHECK(!r.common.extracted[i].current_bytes&&!r.common.working[i].current_bytes&&!r.common.assigned[i].current_bytes&&!r.query[i].current_bytes);}
inline void drained(const larch3::resident_merger_auto_rounds_report& r){drained(r.last.last);OB_CHECK(!r.initial_source.current_bytes&&!r.last.refresh_source.current_bytes);for(const auto& b:r.initial_trees)OB_CHECK(!b.current_bytes);}
}
