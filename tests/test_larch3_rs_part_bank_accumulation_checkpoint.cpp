#include "rs_part_bank_preserving_fixture.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/rs_fold.hpp>
#include <ogi_phylo/rs_context.hpp>
#include <ogi_phylo/rs_checkpoint.hpp>
#include <dirent.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace {
namespace g=rs_part_bank_preserving_test;
namespace a=rs_part_bank_accumulate_test;
namespace t=rs_sampled_round_test;
namespace l=larch3;
using stream=l::rs_part_bank_accumulation_stream;
uint64_t saves{},save_returned{},save_checked{},restores{},restore_returned{},restore_checked{};
uint64_t begins{},nexts{},directs{},optimizers{},points{},rounds{},matrices{},grammar_runs{},cursor_denials{};
const char* stage="setup";
[[noreturn]]void die(const char* x,int line) {
  fprintf(stderr,"accumulation checkpoint:%d %s stage=%s save=%llu save_returned=%llu save_checked=%llu restore=%llu restore_returned=%llu restore_checked=%llu\n",
      line,x,stage,(unsigned long long)saves,(unsigned long long)save_returned,(unsigned long long)save_checked,
      (unsigned long long)restores,(unsigned long long)restore_returned,(unsigned long long)restore_checked);abort();
}
#define CHECK(x) do {if(!(x))die(#x,__LINE__);}while(false)
bool ck_equal(stream x,stream z) {
  return x.configured==z.configured&&x.next_rng_state==z.next_rng_state&&x.draws==z.draws&&
      x.min_leaves==z.min_leaves&&x.max_leaves==z.max_leaves&&x.basis_version==z.basis_version;
}
l::rs_part_bank_stats ck_stats(l::workspace& w,l::rs_part_bank_handle h) {
  error e{};l::rs_part_bank_stats r{};CHECK(w.inspect_rs_part_bank(h,r,e));return r;
}
void ck_cursor_same(const l::rs_part_bank_stats& x,const l::rs_part_bank_stats& z) {
  CHECK(x.cursor_available==z.cursor_available&&x.next_rng_state==z.next_rng_state&&x.lineage_rounds==z.lineage_rounds);
}
void ck_stable(const l::rs_part_bank_stats& x,const l::rs_part_bank_stats& z) {
  ck_cursor_same(x,z);CHECK(x.handle.owner==z.handle.owner&&x.handle.generation==z.handle.generation&&
      x.version==z.version&&x.donor_count==z.donor_count&&x.mode==z.mode&&x.anchor_cut==z.anchor_cut&&
      x.family.derivations==z.family.derivations&&x.family.pinned_sources==z.family.pinned_sources&&
      x.family.seed_score==z.family.seed_score&&x.family.seed_ua_score==z.family.seed_ua_score&&
      x.owned_bytes==z.owned_bytes&&x.reserved_bytes==z.reserved_bytes);
}
void ck_inventory(const l::workspace_snapshot& x,const l::workspace_snapshot& z) {
  CHECK(x.fold_count==z.fold_count&&x.graph_count==z.graph_count&&x.has_part_bank==z.has_part_bank&&
      x.private_owned_bytes==z.private_owned_bytes&&x.private_reserved_bytes==z.private_reserved_bytes);
}
l::rs_fold_handle ck_load(l::workspace& w,const char* name,const char* path,rs_normalization normalization) {
  l::object_handle raw{};l::rs_fold_handle out{};l::resident_rs_fold_report r{};error e{};
  CHECK(w.load("raw",path,raw,e)&&w.create_rs_fold(name,raw,normalization,{},out,r,e)&&w.drop_graph(raw,e));return out;
}
a::bank ck_model(l::workspace& w,l::rs_fold_handle c,const t::tree& input,bool strict,uint64_t anchor=3) {
  error e{};const auto* f=w.rs_fold_view(c,e);CHECK(f);a::bank b{};b.carrier=t::read(*f);
  a::geometry(b.carrier,input);t::observations(*f,a::observations(input.leaves),input.leaves);
  b.anchor=anchor;b.strict=strict;return b;
}
l::rs_part_bank_handle ck_bank(l::workspace& w,l::rs_fold_handle c,const a::bank& b) {
  unsigned leaf{};while(!(b.anchor&(uint64_t{1}<<leaf)))++leaf;char name[48]{};t::leaf_name(leaf,name);
  error e{};l::rs_part_bank_handle h{};l::resident_rs_part_bank_report r{};
  CHECK(w.begin_rs_part_bank("bank",c,{t::text(name),a::pop(b.anchor)},{},
      b.strict?l::rs_part_bank_mode::strict:l::rs_part_bank_mode::partitioned,h,r,e)&&r.completed&&r.published);return h;
}
void ck_state(const l::rs_part_bank_stats& r,const a::bank& b) {
  const auto p=a::primary(b);CHECK(r.version==b.count+1&&r.donor_count==b.count&&
      r.family.derivations==p.derivations&&r.family.pinned_sources==p.pins);
}
stream ck_begin(l::workspace& w,l::rs_part_bank_handle h,uint64_t seed,uint64_t draws=2,uint64_t lo=6,uint64_t hi=6) {
  const auto before=ck_stats(w,h);error e{};l::resident_rs_part_bank_accumulation_stream_report r{};++begins;
  CHECK(w.begin_rs_part_bank_accumulation_stream(h,seed,draws,lo,hi,{},r,e)&&r.completed&&r.stream_committed&&
      r.after_current&&r.after.configured&&r.after.next_rng_state==seed&&r.after.draws==draws&&
      r.after.min_leaves==lo&&r.after.max_leaves==hi&&r.after.basis_version==before.version);
  ck_stable(before,ck_stats(w,h));return r.after;
}
void ck_batch(const l::resident_rs_part_bank_preserving_report& r,const l::rs_part_bank_preserving_trace& tr,const g::batch& truth) {
  const auto& x=r.accumulation;const auto& m=truth.base;
  CHECK(x.completed&&m.completed&&x.initial_rng_state==m.initial&&x.next_rng_available&&x.next_rng_state==m.attempted&&
      x.attempted_rng_state==m.attempted&&x.rng_draws==m.rng&&x.sources_staged==m.staged&&x.sources_published==m.staged&&
      x.duplicates==m.duplicates&&x.primary_changes==m.primary_changes&&x.materialized==m.materialized&&
      x.loci_attempted==m.locus_count&&x.loci_completed==m.loci_completed&&x.draws_attempted==m.proposal_count&&
      x.proposals_completed==m.proposals_completed&&r.no_preserving_proposals==truth.no_preserving&&
      tr.completed&&tr.accumulation.loci.size()==m.locus_count&&tr.accumulation.proposals.size()==m.proposal_count&&
      tr.preserving.size()==m.proposal_count);
  ck_state(x.before,m.before);ck_state(x.after,m.after);ck_cursor_same(x.before,x.after);
  for(unsigned i=0;i<m.locus_count;++i){const auto& a=tr.accumulation.loci[i];const auto& b=m.loci[i];
    CHECK(a.ordinal==b.ordinal&&a.cut==b.cut&&a.eligible_loci==b.eligible&&a.selected_ordinal==b.selected_ordinal&&
        a.initial_rng_state==b.initial&&a.final_rng_state==b.final&&a.rng_draws==b.rng&&a.first_proposal==b.first&&
        a.proposals_attempted==b.attempted&&a.proposals_completed==b.completed_proposals&&a.completed==b.completed&&a.no_eligible==b.no_eligible);}
  for(unsigned i=0;i<m.proposal_count;++i){const auto& a=tr.accumulation.proposals[i];const auto& b=m.proposals[i];
    const auto& p=tr.preserving[i];const auto& want=truth.generations[i];
    CHECK(a.locus==b.locus&&a.draw==b.draw&&a.slot==b.slot&&a.ordinal==b.ordinal&&a.cut==b.selected.cut&&a.target==b.selected.target&&
        a.initial_rng_state==b.initial&&a.final_rng_state==b.final&&a.rng_draws==b.rng&&a.materialized==want.materialized&&
        a.staged==b.staged&&a.whole_duplicate==b.duplicate&&a.primary_changed==b.primary_changed&&a.completed&&
        p.raw_moves[0]==want.raw[0]&&p.raw_moves[1]==want.raw[1]&&p.preserving_moves[0]==want.compatible[0]&&
        p.preserving_moves[1]==want.compatible[1]&&p.selected_raw_ordinal==want.raw_ordinal&&
        p.selected_preserving_ordinal==want.compatible_ordinal&&p.raw_counts_completed&&p.counts_completed&&p.completed&&
        p.raw_empty==want.raw_empty&&p.no_preserving_pair==want.preserving_empty);}
}
stream ck_next(l::workspace& w,l::rs_part_bank_handle h,const g::batch& truth,unsigned loci) {
  memory_budget tm{8*g::mib};stream after{};
  {error e{};l::resident_rs_part_bank_accumulation_stream_report r{};l::rs_part_bank_preserving_trace tr{tm};++nexts;
    CHECK(w.continue_rs_part_bank_accumulation_stream(h,loci,{},r,e,&tr)&&r.completed&&r.stream_committed&&r.after_current);
    ck_batch(r.accumulation,tr,truth);ck_state(ck_stats(w,h),truth.base.after);after=r.after;}
  CHECK(!tm.current());return after;
}
void ck_primary(l::workspace& w,l::rs_part_bank_handle h) {
  error e{};l::rs_fold_handle p{};l::resident_rs_part_bank_round_report r{};++rounds;
  CHECK(w.create_rs_part_bank_round("primary",h,1979,2,{},p,r,e)&&r.completed&&r.no_eligible&&w.drop_rs_fold(p,e));
  const auto s=ck_stats(w,h);CHECK(s.cursor_available&&s.next_rng_state==1979&&s.lineage_rounds==1);
}
struct ck_blob {
  uint8_t* data{};size_t size{};
  explicit ck_blob(const char* path){FILE* f=fopen(path,"rb");CHECK(f&&!fseek(f,0,SEEK_END));const auto n=ftell(f);
    CHECK(n>0&&n<4*int64_t(g::mib)&&!fseek(f,0,SEEK_SET));size=size_t(n);data=static_cast<uint8_t*>(malloc(size+1));
    CHECK(data&&fread(data,1,size,f)==size&&!fclose(f));}
  ~ck_blob(){free(data);}ck_blob(const ck_blob&)=delete;ck_blob& operator=(const ck_blob&)=delete;
};
uint64_t ck_word(const ck_blob& b,size_t at) {
  CHECK(at<=b.size&&b.size-at>=8);uint64_t x{};for(unsigned i=0;i<8;++i)x|=uint64_t(b.data[at+i])<<(8*i);return x;
}
void ck_word(ck_blob& b,size_t at,uint64_t x) {
  CHECK(at<=b.size&&b.size-at>=8);for(unsigned i=0;i<8;++i)b.data[at+i]=uint8_t(x>>(8*i));
}
void ck_write(const char* path,const ck_blob& b,size_t size) {
  CHECK(size<=b.size+1);FILE* f=fopen(path,"wb");CHECK(f&&fwrite(b.data,1,size,f)==size&&!fclose(f));
}
void ck_same_files(const char* a,const char* b) {ck_blob x{a},z{b};CHECK(x.size==z.size&&!memcmp(x.data,z.data,x.size));}
unsigned ck_files(const char* path) {
  DIR* d=opendir(path);CHECK(d);unsigned n{};
  while(auto* e=readdir(d)){if(strcmp(e->d_name,".")&&strcmp(e->d_name,".."))++n;}
  CHECK(!closedir(d));return n;
}
struct ck_layout {size_t members[3]{},payload[17]{},frame[17]{},end{};};
ck_layout ck_wire(const char* path,const a::bank& bank,stream s,const l::rs_part_bank_stats& primary,rs_normalization normalization) {
  ck_blob b{path};CHECK(b.size>=216&&!memcmp(b.data,"L3PBANK\0",8)&&ck_word(b,8)==4&&ck_word(b,16)==1&&
      ck_word(b,24)==bank.count+1&&ck_word(b,32)==bank.count&&ck_word(b,88)==bank.carrier.leaves&&
      ck_word(b,96)==a::observations(bank.carrier.leaves).sites);
  const uint64_t expected[]{2,s.next_rng_state,s.draws,s.min_leaves,s.max_leaves,s.basis_version,
      uint64_t(primary.cursor_available),primary.next_rng_state,primary.lineage_rounds};
  for(unsigned i=0;i<9;++i)CHECK(ck_word(b,144+8*i)==expected[i]);
  size_t at=216;const auto family=a::primary(bank);CHECK(ck_word(b,at)==uint64_t(!bank.strict)&&
      ck_word(b,at+8)==family.partitions&&ck_word(b,at+16)==family.derivations);at+=24;uint64_t offset{};
  for(unsigned p=0;p<family.partitions;++p){const uint64_t row[]{a::pop(family.masks[p][0]),a::pop(family.masks[p][1]),
      family.left[p],family.right[p],offset,uint64_t(family.left[p])*family.right[p]};
    for(auto x:row){CHECK(ck_word(b,at)==x);at+=8;}offset+=row[5];}
  ck_layout out{};const uint64_t groups[]{bank.anchor,family.masks[0][0],family.masks[0][1]};
  for(unsigned group=0;group<3;++group){CHECK(ck_word(b,at)==a::pop(groups[group]));at+=8;
    for(unsigned leaf=0;leaf<bank.carrier.leaves;++leaf)if(groups[group]&(uint64_t{1}<<leaf)){
      const auto size=ck_word(b,at);at+=8;CHECK(size<=b.size-at);char name[48]{};t::leaf_name(leaf,name);
      CHECK(size==strlen(name)&&!memcmp(b.data+at,name,size));if(!out.members[group])out.members[group]=at;at+=size_t(size);}}
  for(unsigned i=0;i<=bank.count;++i){out.frame[i]=at;CHECK(ck_word(b,at)==i&&
      ck_word(b,at+8)==uint64_t(i?rs_normalization::explicit_binary:normalization)&&ck_word(b,at+16)==1);
    const auto size=ck_word(b,at+24);at+=32;CHECK(size&&size<=b.size-at);out.payload[i]=at;at+=size_t(size);}
  CHECK(at+8==b.size&&!memcmp(b.data+at,"L3PBEND\0",8));out.end=at;return out;
}
bool ck_save(l::workspace& w,l::rs_part_bank_handle h,const char* path,l::rs_part_bank_checkpoint_policy policy,
    rs_checkpoint_limits limits,l::resident_rs_part_bank_checkpoint_report& r,error& e,bool live=true) {
  l::rs_part_bank_stats before{};if(live)before=ck_stats(w,h);const auto inv=t::snapshot(w);++saves;
  fprintf(stderr,"accumulation_checkpoint_save_start call=%llu policy=%u\n",(unsigned long long)saves,unsigned(policy));fflush(stderr);
  const bool ok=w.checkpoint_rs_part_bank(h,path,policy,limits,r,e);++save_returned;
  fprintf(stderr,"accumulation_checkpoint_save_return call=%llu ok=%u wire=%llu configured=%u current=%u saved=%u work=%llu\n",
      (unsigned long long)saves,unsigned(ok),(unsigned long long)r.wire_version,unsigned(r.accumulation_stream.configured),
      unsigned(r.accumulation_current),unsigned(r.accumulation_saved),(unsigned long long)r.work);fflush(stderr);
  CHECK(r.completed==ok&&r.published==ok&&!r.writer.current_bytes&&!r.reload_graph.current_bytes&&
      !r.reload_fold.current_bytes&&!r.query.current_bytes&&(!r.temp_created||r.temp_cleaned));
  if(live)ck_stable(before,ck_stats(w,h));
  ck_inventory(inv,t::snapshot(w));
  if(policy!=l::rs_part_bank_checkpoint_policy::accumulation)CHECK(!r.accumulation_stream.configured&&
      !r.accumulation_current&&!r.accumulation_saved&&!r.accumulation_copy_bytes);
  else if(ok)CHECK(r.wire_version==4&&r.accumulation_stream.configured&&r.accumulation_current&&r.accumulation_saved&&r.accumulation_copy_bytes);
  else CHECK(!r.accumulation_saved);
  ++save_checked;return ok;
}
l::resident_rs_part_bank_checkpoint_report ck_save_ok(l::workspace& w,l::rs_part_bank_handle h,const char* path,
    l::rs_part_bank_checkpoint_policy policy=l::rs_part_bank_checkpoint_policy::accumulation) {
  error e{};l::resident_rs_part_bank_checkpoint_report r{};CHECK(ck_save(w,h,path,policy,{},r,e));return r;
}
bool ck_restore(l::workspace& w,const char* path,rs_checkpoint_limits limits,l::rs_part_bank_handle& out,
    l::resident_rs_part_bank_restore_report& r,error& e) {
  ++restores;fprintf(stderr,"accumulation_checkpoint_restore_start call=%llu\n",(unsigned long long)restores);fflush(stderr);
  const bool ok=w.restore_rs_part_bank("bank",path,limits,out,r,e);++restore_returned;
  fprintf(stderr,"accumulation_checkpoint_restore_return call=%llu ok=%u wire=%llu decoded=%u current=%u restored=%u configured=%u work=%llu\n",
      (unsigned long long)restores,unsigned(ok),(unsigned long long)r.wire_version,unsigned(r.accumulation_decoded),
      unsigned(r.accumulation_current),unsigned(r.accumulation_restored),unsigned(r.accumulation_stream.configured),(unsigned long long)r.work);fflush(stderr);
  CHECK(r.completed==ok&&r.published==ok&&!r.reload_graph.current_bytes&&!r.query.current_bytes);
  if(ok&&r.wire_version==4)CHECK(r.accumulation_decoded&&r.accumulation_current&&r.accumulation_restored&&r.accumulation_stream.configured&&r.accumulation_copy_bytes);
  else if(!ok)CHECK(!r.accumulation_current&&!r.accumulation_restored&&!r.controller.current_bytes&&!r.backing.current_bytes);
  if(!r.accumulation_decoded)CHECK(ck_equal(r.accumulation_stream,{})&&!r.accumulation_copy_bytes);
  ++restore_checked;return ok;
}
l::rs_part_bank_handle ck_restore_ok(l::workspace& w,const char* path,stream s,bool primary) {
  error e{};l::rs_part_bank_handle h{};l::resident_rs_part_bank_restore_report r{};
  CHECK(ck_restore(w,path,{},h,r,e)&&r.wire_version==4&&ck_equal(r.accumulation_stream,s)&&r.continuation_restored==primary);return h;
}
void ck_verify(l::workspace& w,l::rs_fold_handle h,const t::literal& whole,const t::data& obs) {
  error e{};const auto* f=w.rs_fold_view(h,e);CHECK(f);a::verified(*f,whole,obs);
}
l::rs_fold_handle ck_optimize(l::workspace& w,l::rs_part_bank_handle h,const a::bank& b) {
  const auto obs=a::observations(b.carrier.leaves);const auto want=a::solve(b,obs);error e{};
  l::rs_fold_handle point{};l::resident_rs_chart_optimize_report r{};++optimizers;
  CHECK(w.create_rs_chart_optimize("point",h,6,6,100000,1000,{},point,r,e)==rs_scaffold_outcome::complete&&r.published&&r.retained&&
      r.optimization.completed&&r.optimization.optimal&&r.optimization.initial.bounds.derivations==want.raw&&
      r.optimization.initial.bounds.lower_bound==want.lower_bound&&r.optimization.upper_bound==want.value.total);
  ck_verify(w,point,want.winner,obs);return point;
}
void ck_cursorless(l::workspace& w,l::rs_fold_handle point) {
  error e{};l::rs_fold_handle out{71,73,nullptr};const auto sentinel=out;l::resident_rs_sampled_search_report r{};++cursor_denials;
  CHECK(w.create_rs_sampled_search("unexpected",point,1,{},out,r,e)==l::rs_sampled_search_outcome::unavailable&&
      e.code==errc::unsupported&&out.owner==sentinel.owner&&out.slot==sentinel.slot&&out.generation==sentinel.generation&&!r.published&&!r.work);
}
void ck_matrix(const char* input,const char* const* p,storage_backend backend,bool strict,rs_normalization normalization) {
  stage="actual source growth then format4 boundary, all-owner retirement and exact fresh continuation";++matrices;
  memory_budget mem{64*g::mib};a::bank base{},after{};stream midpoint{},final{};l::rs_part_bank_stats primary{};
  {l::workspace w{mem,t::options(backend)};error e{};const auto c=ck_load(w,"carrier",input,normalization);
    base=ck_model(w,c,a::singleton(),strict);const auto h=ck_bank(w,c,base);ck_primary(w,h);primary=ck_stats(w,h);
    ck_save_ok(w,h,p[5],l::rs_part_bank_checkpoint_policy::family);ck_save_ok(w,h,p[6],l::rs_part_bank_checkpoint_policy::continuation);
    ck_begin(w,h,0);ck_save_ok(w,h,p[7],l::rs_part_bank_checkpoint_policy::family);ck_same_files(p[5],p[7]);CHECK(!unlink(p[7]));
    ck_save_ok(w,h,p[7],l::rs_part_bank_checkpoint_policy::continuation);ck_same_files(p[6],p[7]);CHECK(!unlink(p[7]));
    const auto one=g::predict(base,0,1,2,6,6);CHECK(one.base.staged==2&&!one.base.primary_changes&&a::primary(one.base.after).pins==1);
    midpoint=ck_next(w,h,one,1);CHECK(ck_stats(w,h).version==3&&ck_stats(w,h).donor_count==2);
    const auto saved=ck_save_ok(w,h,p[0]);CHECK(ck_equal(saved.accumulation_stream,midpoint)&&saved.continuation_saved);ck_wire(p[0],one.base.after,midpoint,primary,normalization);
    const auto second=g::predict(one.base.after,midpoint.next_rng_state,1,2,6,6);final=ck_next(w,h,second,1);after=second.base.after;
    ck_save_ok(w,h,p[1]);ck_wire(p[1],after,final,primary,normalization);ck_cursor_same(primary,ck_stats(w,h));
    CHECK(w.drop_rs_fold(c,e)&&w.retire_rs_part_bank(h,e));t::empty(w);
  }CHECK(!mem.current());
  {l::workspace w{mem,t::options(backend)};error e{};const auto c=ck_load(w,"carrier",input,normalization);const auto h=ck_bank(w,c,base);ck_primary(w,h);
    const auto truth=g::predict(base,0,2,2,6,6);memory_budget tm{8*g::mib};
    {l::rs_part_bank_preserving_trace tr{tm};l::resident_rs_part_bank_preserving_report r{};++directs;
      CHECK(w.accumulate_rs_part_bank_chart_preserving(h,0,2,2,6,6,{},r,e,&tr));ck_batch(r,tr,truth);}
    CHECK(!tm.current());ck_state(ck_stats(w,h),after);ck_begin(w,h,truth.base.attempted);ck_save_ok(w,h,p[2]);ck_same_files(p[1],p[2]);
    CHECK(w.drop_rs_fold(c,e)&&w.retire_rs_part_bank(h,e));t::empty(w);
  }CHECK(!mem.current());
  {l::workspace w{mem,t::options(backend)};error e{};const auto h=ck_restore_ok(w,p[0],midpoint,true);ck_cursor_same(primary,ck_stats(w,h));
    const auto one=g::predict(base,0,1,2,6,6);const auto truth=g::predict(one.base.after,midpoint.next_rng_state,1,2,6,6);
    CHECK(ck_equal(ck_next(w,h,truth,1),final));ck_save_ok(w,h,p[3]);ck_same_files(p[1],p[3]);
    const auto point=ck_optimize(w,h,after);const auto winner=a::solve(after,a::observations(8));CHECK(w.retire_rs_part_bank(h,e));
    ck_verify(w,point,winner.winner,a::observations(8));ck_cursorless(w,point);l::resident_rs_checkpoint_report r{};++points;
    CHECK(w.rs_checkpoint(point,p[4],{},r,e)&&r.checkpoint.verified&&w.drop_rs_fold(point,e));t::empty(w);
  }CHECK(!mem.current());
  {l::workspace w{mem,t::options(backend)};error e{};const auto point=ck_load(w,"fresh",p[4],rs_normalization::input_order_left_comb);
    ck_verify(w,point,a::solve(after,a::observations(8)).winner,a::observations(8));ck_cursorless(w,point);CHECK(w.drop_rs_fold(point,e));
    for(unsigned i=5;i<=6;++i){l::rs_part_bank_handle h{};l::resident_rs_part_bank_restore_report r{};
      CHECK(ck_restore(w,p[i],{},h,r,e)&&!r.accumulation_decoded&&!r.accumulation_restored&&!r.accumulation_current&&ck_equal(r.accumulation_stream,{}));
      l::resident_rs_part_bank_accumulation_stream_report next{};++nexts;CHECK(!w.continue_rs_part_bank_accumulation_stream(h,0,{},next,e)&&
          next.stop==l::rs_part_bank_stream_stop::unconfigured&&!next.stream_committed&&w.retire_rs_part_bank(h,e));
      if(i==6&&normalization==rs_normalization::lexical_left_comb){ck_blob old{p[i]};ck_word(old,8,4);ck_write(p[7],old,old.size);
        l::rs_part_bank_handle result{191,nullptr};l::resident_rs_part_bank_restore_report bad{};
        CHECK(!ck_restore(w,p[7],{},result,bad,e)&&e.code==errc::unsupported&&!bad.accumulation_decoded&&
            result.generation==191&&!result.owner);CHECK(!unlink(p[7]));}}
    t::empty(w);
  }CHECK(!mem.current());for(unsigned i=0;i<=6;++i)CHECK(!unlink(p[i]));
}
void ck_failed_restore(l::workspace& w,const char* path,stream expected,int decoded,rs_checkpoint_limits limits={},errc code=errc::none) {
  const auto before=t::snapshot(w);error e{};l::rs_part_bank_handle out{191,nullptr};const auto sentinel=out;l::resident_rs_part_bank_restore_report r{};
  CHECK(!ck_restore(w,path,limits,out,r,e)&&e.code!=errc::none&&out.owner==sentinel.owner&&out.generation==sentinel.generation);
  if(code!=errc::none)CHECK(e.code==code);if(decoded>=0)CHECK(r.accumulation_decoded==bool(decoded));
  if(r.accumulation_decoded)CHECK(ck_equal(r.accumulation_stream,expected)&&r.accumulation_copy_bytes&&r.wire_version==4);
  else CHECK(ck_equal(r.accumulation_stream,{}));
  CHECK(!r.after.version);ck_inventory(before,t::snapshot(w));
}
struct ck_measure {uint64_t save_work{},restore_work{},wire_bytes{};};
g::batch ck_growth(const a::bank& b) {
  for(uint64_t seed=0;seed<4096;++seed){const auto truth=g::predict(b,seed,1,2,6,6);
    if(truth.base.completed&&truth.base.staged)return truth;}
  die("no growth seed in bounded fixture search",__LINE__);
}
ck_measure ck_boundaries(const char* input,const char* saved,const char* legacy,const char* scratch) {
  stage="begin-only zero state, absent PRIMARY, duplicate boundary and stale save guards";ck_measure measured{};memory_budget mem{64*g::mib};
  {l::workspace w{mem,t::options()};error e{};const auto c=ck_load(w,"carrier",input,rs_normalization::input_order_left_comb);
    const auto b=ck_model(w,c,a::singleton(),true);const auto h=ck_bank(w,c,b);l::resident_rs_part_bank_checkpoint_report bad{};
    CHECK(!ck_save(w,h,scratch,l::rs_part_bank_checkpoint_policy::accumulation,{},bad,e)&&e.code==errc::unsupported&&!bad.temp_created&&access(scratch,F_OK));
    const auto s=ck_begin(w,h,0);const auto saved_report=ck_save_ok(w,h,saved);CHECK(ck_equal(s,saved_report.accumulation_stream)&&!saved_report.continuation_saved);
    ck_wire(saved,b,s,ck_stats(w,h),rs_normalization::input_order_left_comb);measured.save_work=saved_report.work;measured.wire_bytes=saved_report.wire_bytes;
    ck_save_ok(w,h,legacy,l::rs_part_bank_checkpoint_policy::family);
    const auto first=g::predict(b,0,1,2,6,6);ck_next(w,h,first,1);ck_begin(w,h,0);
    const auto duplicate=g::predict(first.base.after,0,1,2,6,6);CHECK(duplicate.base.duplicates==2&&!duplicate.base.staged);
    ck_next(w,h,duplicate,1);ck_save_ok(w,h,scratch);CHECK(!unlink(scratch));
    ck_begin(w,h,23,2,100,100);const auto empty=g::predict(first.base.after,23,2,2,100,100);
    CHECK(empty.base.no_eligible);ck_next(w,h,empty,2);ck_save_ok(w,h,scratch);CHECK(!unlink(scratch));
    ck_begin(w,h,0);l::resident_rs_part_bank_preserving_report external{};++directs;
    const auto growth=ck_growth(first.base.after);CHECK(growth.base.staged);
    CHECK(w.accumulate_rs_part_bank_chart_preserving(h,growth.base.initial,1,2,6,6,{},external,e)&&external.accumulation.sources_published==growth.base.staged);
    CHECK(!ck_save(w,h,scratch,l::rs_part_bank_checkpoint_policy::accumulation,{},bad,e)&&
        e.code==errc::invalid_graph&&bad.accumulation_stream.configured&&!bad.accumulation_current&&!bad.temp_created&&access(scratch,F_OK));
    CHECK(w.drop_rs_fold(c,e)&&w.retire_rs_part_bank(h,e));t::empty(w);
  }CHECK(!mem.current());
  {l::workspace w{mem,t::options()};error e{};const stream s{0,2,6,6,1,true};l::rs_part_bank_handle h{};l::resident_rs_part_bank_restore_report r{};
    CHECK(ck_restore(w,saved,{},h,r,e)&&ck_equal(r.accumulation_stream,s)&&!r.continuation_restored);measured.restore_work=r.work;
    ck_next(w,h,g::predict(a::bank{.carrier=rs_part_bank_continuation_test::from_tree(a::singleton()),.anchor=3,.strict=true},0,0,2,6,6),0);
    CHECK(w.retire_rs_part_bank(h,e));t::empty(w);
  }CHECK(!mem.current()&&measured.save_work>1&&measured.restore_work>1);return measured;
}
void ck_tamper(const char* input,const char* saved,const char* altered,const char* directory,const ck_measure& measured) {
  stage="typed prefix versus installed owner, actual framing/cap/cancel precedence";const stream s{0,2,6,6,1,true};ck_blob original{saved};
  a::bank b{};b.carrier=rs_part_bank_continuation_test::from_tree(a::singleton());b.anchor=3;b.strict=true;
  l::rs_part_bank_stats primary{};const auto layout=ck_wire(saved,b,s,primary,rs_normalization::input_order_left_comb);
  memory_budget mem{64*g::mib};{l::workspace w{mem,t::options()};error e{};
    const auto unrelated=ck_load(w,"unrelated",input,rs_normalization::input_order_left_comb);const auto count=ck_files(directory);
    constexpr size_t trunc[]{0,143,144,151,152,215};for(auto n:trunc){ck_write(altered,original,n);ck_failed_restore(w,altered,s,0);CHECK(!unlink(altered));}
    constexpr uint64_t fields[][2]{{144,1},{160,0},{160,65},{168,0},{168,7},{184,2},{192,2},{200,1},{208,1}};
    for(const auto& field:fields){ck_blob x{saved};ck_word(x,size_t(field[0]),field[1]);ck_write(altered,x,x.size);
      ck_failed_restore(w,altered,s,0,{},field[0]==144?errc::unsupported:errc::malformed);CHECK(!unlink(altered));}
    {ck_blob x{saved};ck_word(x,192,1);ck_write(altered,x,x.size);ck_failed_restore(w,altered,s,0,{},errc::malformed);CHECK(!unlink(altered));}
    ck_write(altered,original,216);ck_failed_restore(w,altered,s,1);CHECK(!unlink(altered));
    const size_t late[]{216,layout.members[0],layout.payload[0],layout.end};
    for(auto at:late){ck_blob x{saved};x.data[at]^=0x40;ck_write(altered,x,x.size);ck_failed_restore(w,altered,s,1);CHECK(!unlink(altered));}
    original.data[original.size]=0;ck_write(altered,original,original.size+1);ck_failed_restore(w,altered,s,1);CHECK(!unlink(altered));
    rs_checkpoint_limits limits{};limits.work.max_work=measured.restore_work-1;ck_failed_restore(w,saved,s,1,limits);
    limits={};limits.max_nodes=1;ck_failed_restore(w,saved,s,-1,limits);
    limits={};limits.max_output_bytes=original.size-1;ck_failed_restore(w,saved,s,-1,limits);
    ogi::stop_source stop{};CHECK(stop.request_stop());limits={};limits.cancellation=stop.get_token();ck_failed_restore(w,saved,s,0,limits);
    CHECK(ck_files(directory)==count);CHECK(w.drop_rs_fold(unrelated,e));t::empty(w);
  }CHECK(!mem.current());
  for(unsigned which=0;which<3;++which){auto options=t::options();if(which==0)options.controller_bytes=64;
    if(which==1)options.score_bytes=64;if(which==2)options.aggregate_bytes=1024;
    {l::workspace w{mem,options};ck_failed_restore(w,saved,s,-1);t::empty(w);}CHECK(!mem.current());}
  {ck_blob x{saved};ck_word(x,152,g::none);ck_write(altered,x,x.size);const stream maximum{g::none,2,6,6,1,true};
    {l::workspace w{mem,t::options()};error e{};const auto h=ck_restore_ok(w,altered,maximum,false);
      CHECK(w.retire_rs_part_bank(h,e));t::empty(w);}CHECK(!mem.current()&&!unlink(altered));}
}
void ck_save_limits(const char* input,const char* path,const char* existing,const char* directory,const ck_measure& measured) {
  stage="real output/reload/work caps, exclusive publication and scalar-state preservation";memory_budget mem{64*g::mib};
  {l::workspace w{mem,t::options()};error e{};const auto c=ck_load(w,"carrier",input,rs_normalization::input_order_left_comb);
    const auto b=ck_model(w,c,a::singleton(),true);const auto h=ck_bank(w,c,b);const auto s=ck_begin(w,h,0);const auto count=ck_files(directory);
    ck_blob held{existing};l::resident_rs_part_bank_checkpoint_report r{};
    CHECK(!ck_save(w,h,existing,l::rs_part_bank_checkpoint_policy::accumulation,{},r,e));ck_blob after{existing};
    CHECK(held.size==after.size&&!memcmp(held.data,after.data,held.size));
    for(unsigned which=0;which<5;++which){rs_checkpoint_limits limits{};ogi::stop_source stop{};
      if(which==0)limits.max_output_bytes=measured.wire_bytes-1;if(which==1)limits.work.max_work=measured.save_work-1;
      if(which==2)limits.max_record_bytes=1;if(which==3)limits.max_nodes=1;
      if(which==4){CHECK(stop.request_stop());limits.cancellation=stop.get_token();}
      CHECK(!ck_save(w,h,path,l::rs_part_bank_checkpoint_policy::accumulation,limits,r,e)&&!r.accumulation_saved&&access(path,F_OK));
      CHECK(ck_equal(r.accumulation_stream,s)&&r.accumulation_current&&ck_files(directory)==count);}
    rs_checkpoint_limits exact{};exact.work.max_work=measured.save_work;exact.max_output_bytes=measured.wire_bytes;
    CHECK(ck_save(w,h,path,l::rs_part_bank_checkpoint_policy::accumulation,exact,r,e)&&ck_equal(r.accumulation_stream,s));CHECK(!unlink(path));
    const auto old=h;CHECK(w.retire_rs_part_bank(h,e));l::resident_rs_part_bank_checkpoint_report stale{};
    CHECK(!ck_save(w,old,path,l::rs_part_bank_checkpoint_policy::accumulation,{},stale,e,false)&&access(path,F_OK));
    CHECK(w.drop_rs_fold(c,e));t::empty(w);
  }CHECK(!mem.current());
}
void ck_grammar() {
  memory_budget mem{16*g::mib};const char* good[]{"rs_part_bank_checkpoint(bank,\"output.bank\",accumulation);","rs_part_bank_checkpoint(bank,\"output.bank\");"};
  const char* bad[]{"rs_part_bank_checkpoint(bank,\"output.bank\",accumulation,1);","rs_part_bank_checkpoint(bank,accumulation,\"output.bank\");","rs_part_bank_checkpoint(bank,\"output.bank\",3);"};
  constexpr unsigned workers[]{1,4};for(auto n:workers){for(const auto p:good){l::command_frontend front{mem};error e{};++grammar_runs;
      CHECK(front.begin(t::text(p),e)&&front.refine(n,e)==l::parse_status::ready);}
    for(const auto p:bad){l::command_frontend front{mem};error e{};++grammar_runs;CHECK(front.begin(t::text(p),e)&&front.refine(n,e)==l::parse_status::invalid&&e.code==errc::malformed);}}
  CHECK(!mem.current());
}
}
int main() {
  char directory[]="/tmp/ogi-accumulation-checkpoint-original-XXXXXX";CHECK(mkdtemp(directory));char names[11][256]{};const char* p[11]{};
  for(unsigned i=0;i<11;++i){CHECK(snprintf(names[i],sizeof names[i],"%s/%u.bank",directory,i)>0);p[i]=names[i];}
  t::write_fixture(p[10],a::singleton(),a::observations(8));
  ck_matrix(p[10],p,storage_backend::chain,true,rs_normalization::lexical_left_comb);
  ck_matrix(p[10],p,storage_backend::chain,false,rs_normalization::input_order_left_comb);
  ck_matrix(p[10],p,storage_backend::cdra,true,rs_normalization::input_order_left_comb);
  ck_matrix(p[10],p,storage_backend::cdra,false,rs_normalization::input_order_left_comb);
  const auto measured=ck_boundaries(p[10],p[0],p[5],p[7]);ck_tamper(p[10],p[0],p[8],directory,measured);
  ck_save_limits(p[10],p[7],p[0],directory,measured);ck_grammar();CHECK(!unlink(p[0])&&!unlink(p[5])&&!unlink(p[10])&&!rmdir(directory));
  CHECK(saves==save_returned&&saves==save_checked&&restores==restore_returned&&restores==restore_checked&&
      saves==46&&restores==44&&begins==13&&nexts==24&&matrices==4&&directs==5&&optimizers==4&&
      points==4&&rounds==8&&grammar_runs==10&&a::fresh_scores==12&&cursor_denials==8);
  printf("PASS accumulation checkpoint saves=%llu save_returned=%llu save_checked=%llu restores=%llu restore_returned=%llu restore_checked=%llu begin=%llu next=%llu direct=%llu optimize=%llu points=%llu primary=%llu matrices=%llu grammar=%llu cursorless=%llu external_scores=%llu\n",
      (unsigned long long)saves,(unsigned long long)save_returned,(unsigned long long)save_checked,
      (unsigned long long)restores,(unsigned long long)restore_returned,(unsigned long long)restore_checked,
      (unsigned long long)begins,(unsigned long long)nexts,(unsigned long long)directs,(unsigned long long)optimizers,
      (unsigned long long)points,(unsigned long long)rounds,(unsigned long long)matrices,(unsigned long long)grammar_runs,
      (unsigned long long)cursor_denials,(unsigned long long)a::fresh_scores);
}
