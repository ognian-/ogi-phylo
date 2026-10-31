#include "rs_part_bank_pair_cached_fixture.hpp"

using namespace ogi_phylo;
namespace {
namespace k=rs_part_bank_pair_cached_test;
namespace h=k::h;
namespace f=k::f;
namespace l=larch3;
constexpr uint64_t mib=f::mib;
const char* stage="setup";
[[noreturn]] void failed(const char* text,int line){fprintf(stderr,"original identity seed:%d %s stage=%s\n",line,text,stage);abort();}
#define CHECK(x) do{if(!(x))failed(#x,__LINE__);}while(false)
enum class model {ordinary,tie,singleton,nonzero};
struct fixture {model kind{model::ordinary};bool partitioned{};unsigned original{};storage_backend storage{storage_backend::chain};};
unsigned a_count(const fixture& x){return x.kind==model::singleton?1u:2u;}
unsigned b_count(const fixture& x){return x.kind==model::singleton||x.kind==model::nonzero?1u:2u;}
f::tree tree(const fixture& x,unsigned a,unsigned b,bool donor=false){
  auto t=k::right_display(a,b,donor);
  if(x.kind==model::nonzero&&!a)k::swap_root(t,t.anchor[0]);
  return t;
}
f::data data(const fixture& x){
  if(x.kind==model::tie)return f::ua_tie();
  if(x.kind!=model::nonzero)return f::observations();
  auto d=k::multi_data();d.identity="direct-identity-seed-A-only";d.reference[0]=0;
  for(auto& leaf:d.mask)leaf[0]=1;
  d.mask[1][0]=d.mask[2][0]=2;d.mask[3][0]=4;return d;
}
unsigned av(const fixture& x,unsigned ordinal){return x.original^ordinal;}
unsigned bv(const fixture& x,unsigned ordinal){return b_count(x)==1?0u:x.original^ordinal;}
void write(const char* const* paths,const fixture& x,const f::data& d){
  for(unsigned i=0;i<a_count(x);++i)f::write(paths[i],tree(x,av(x,i),bv(x,i),i!=0),d,(i+x.original)&1);
}
struct truth {unsigned a{},b{};uint64_t total{},ua{};};
truth expected(const fixture& x,const f::data& d){
  const auto first=f::full_score(tree(x,av(x,0),bv(x,0)),d);truth out{0,0,first.total,first.ua};
  for(unsigned a=0;a<a_count(x);++a)for(unsigned b=0;b<b_count(x);++b){
    const auto score=f::full_score(tree(x,av(x,a),bv(x,b)),d);
    if(score.total<out.total)out={a,b,score.total,score.ua};
  }
  return out;
}
l::rs_part_bank_handle begin(l::workspace& w,const char* const* paths,const fixture& x){
  const auto bank=h::begin(w,paths[0],x.partitioned?l::rs_part_bank_mode::partitioned:l::rs_part_bank_mode::strict);
  if(a_count(x)>1){h::add(w,bank,paths[1]);h::add(w,bank,paths[1],false);}
  CHECK(!h::snapshot(w).fold_count&&!h::snapshot(w).graph_count);
  const auto s=h::stats(w,bank);CHECK(s.family.derivations==a_count(x));
  if(x.kind==model::nonzero){
    CHECK(s.family.partition_count==2);
    for(unsigned p=0;p<2;++p){rs_part_partition_metrics row{};error e{};
      CHECK(w.inspect_rs_part_bank_partition(bank,p,row,e)&&row.slot_options[0]==1&&row.slot_options[1]==1&&row.derivations==1&&row.derivation_offset==p);
    }
  }
  return bank;
}
constexpr uint64_t copy_bytes=19*sizeof(rs_fold_node)+9*sizeof(rs_fold_partition)+18*sizeof(rs_fold_slot)+18*sizeof(uint64_t);
// Ten leaves, nine binary internal nodes and one reference closure, per class.
uint64_t whole_work(const f::data& d){return 83*f::weighted(d).count;}
l::resident_rs_part_bank_pair_report query(l::workspace& w,l::rs_part_bank_handle bank,const fixture& x,const f::data& d,const truth& t,unsigned mode,bool keep=false){
  const auto before=h::stats(w,bank);const auto snapshot=h::snapshot(w);error e{};
  l::rs_fold_handle output{};l::resident_rs_part_bank_pair_report r{};
  CHECK(w.create_rs_part_bank_joint("winner",bank,f::selector(1),k::policy(mode),output,r,e)&&r.attempted&&r.published&&output.owner==&w&&r.result.owner==&w&&r.result.slot==output.slot&&r.result.generation==output.generation);
  const auto da=a_count(x),db=b_count(x);const auto& q=r.optimization;const auto& c=r.conditioned;
  CHECK(q.completed&&q.optimal&&q.verified&&q.derivations==da*db&&q.side_derivations[0]==da&&q.side_derivations[1]==db&&q.selected_derivation==t.a*db+t.b&&q.score==t.total&&q.ua_score==t.ua&&q.candidates_scored+c.covered_derivations==q.derivations);
  CHECK(q.identity_verifications==1&&q.identity_verification.completed&&q.identity_verification.nodes==19&&q.identity_verification.classes==f::weighted(d).count&&q.identity_work==whole_work(d)&&q.identity_verification.work==whole_work(d)&&q.identity_verification.score==before.family.seed_score&&q.identity_verification.ua_score==before.family.seed_ua_score);
  CHECK(r.second_preparation.prepared&&r.second_preparation.seed_verified&&r.second_preparation.seed_verification.completed&&r.second_preparation.seed_verification.work==whole_work(d)&&q.verification.completed&&q.verification.work==whole_work(d)&&q.verification.score==t.total&&q.verification.ua_score==t.ua);
  CHECK(!r.query.current_bytes&&!r.working.current_bytes&&r.output.current_bytes&&r.controller.current_bytes==before.controller.current_bytes&&r.work==r.selector_work+r.preparation_work+q.work&&r.work<=r.max_work);
  CHECK(q.selected[0].partition==(x.kind==model::nonzero?t.a:0)&&!q.selected[0].left&&q.selected[0].right==(x.kind==model::nonzero?0:t.a)&&q.selected[0].derivation==t.a&&q.selected[1].partition==0&&!q.selected[1].left&&q.selected[1].right==t.b&&q.selected[1].derivation==t.b);
  if(mode){
    const auto local_gains=x.kind==model::ordinary&&!x.original?1u:0u;
    CHECK(c.b_incumbents_verified==local_gains&&q.incumbents_verified==uint64_t(t.total<before.family.seed_score));
    CHECK(c.prefixes_started==da&&c.prefixes_completed==da&&c.working_restorations==(mode==2?da-1:da)&&c.a_materializations==(mode==2?da-1:da)&&c.a_verification_work==da*whole_work(d)&&c.a_work>=c.a_verification_work);
    CHECK(c.b_rebuilds==(mode==2?da-1:da)&&c.b_preparation_seed_verifications==(mode==2?da-1:da)&&c.b_search_identity_verifications==da&&c.b_search_identity_work==da*whole_work(d)&&c.b_search_identity_work<=c.b_search_work&&c.b_selector_work&&c.correspondence_work);
    CHECK(c.b_final_verifications==(mode==2?0u:da)&&c.b_selections_completed==(mode==2?da:0u)&&c.b_selections_verified==(mode==2?da:0u)&&q.temporary_restorations==(mode==2?0u:da)+c.b_incumbents_verified);
    const auto emissions=(mode==2?da-1:2*da)+c.b_incumbents_verified+1;
    CHECK(q.materialized_nodes==19*emissions&&q.materialized_clade_members==48*emissions&&q.topology_copy_bytes==copy_bytes*emissions);
    if(mode==2&&da==1)CHECK(c.a_work==whole_work(d)+3&&!r.working.peak_bytes&&!r.working.allocations&&!r.working.tracked_copy_bytes&&!c.b_preparation_work&&!c.b_preparation_seed_work);
  }else CHECK(!c.prefixes_started&&q.candidates_scored==da*db&&q.materialized_nodes==19*da*db);
  if(mode==2&&db>1)CHECK(c.right_cache_solvers_prepared==da&&c.right_cache_partitions_prepared==da&&c.right_topologies_prepared==da*db&&c.right_cache_options_completed==da*db&&c.right_cache_rows==f::weighted(d).count&&c.right_cache_work);
  else k::same_cache(c,{});
  const auto* fold=w.rs_fold_view(output,e);CHECK(fold);h::verified(*fold,tree(x,av(x,t.a),bv(x,t.b)),d,t.total,t.ua);
  h::stable(before,h::stats(w,bank));
  if(!keep){CHECK(w.drop_rs_fold(output,e));h::same_snapshot(snapshot,h::snapshot(w));}
  return r;
}
l::resident_rs_part_bank_pair_report denied(l::workspace& w,l::rs_part_bank_handle bank,rs_part_joint_limits limits){
  const auto before=h::stats(w,bank);const auto snapshot=h::snapshot(w);error e{};
  l::rs_fold_handle output{29,31,nullptr};l::resident_rs_part_bank_pair_report r{};
  CHECK(!w.create_rs_part_bank_joint("denied",bank,f::selector(1),limits,output,r,e)&&e.code==errc::resource_limit&&output.slot==29&&output.generation==31&&!output.owner&&!r.published&&!r.optimization.completed&&!r.optimization.optimal&&!r.optimization.verified&&!r.optimization.baseline_total&&!r.optimization.score&&!r.optimization.ua_score&&!r.optimization.identity_verification.completed&&!r.optimization.verification.completed&&!r.query.current_bytes&&!r.working.current_bytes&&!r.output.current_bytes&&r.work<=r.max_work);
  h::stable(before,h::stats(w,bank));h::same_snapshot(snapshot,h::snapshot(w));
  l::rs_fold_handle absent{};CHECK(!w.lookup_rs_fold("denied",absent,e));return r;
}
void resources(l::workspace& w,l::rs_part_bank_handle bank,const char* const* paths,const fixture& x,const f::data& d,const truth& t,const l::resident_rs_part_bank_pair_report& full,const l::resident_rs_part_bank_pair_report& uncached){
  stage="fresh query whole identity must complete before UB or current-B selection";
  auto limits=k::policy(2);limits.kernel.work.max_work=full.selector_work+full.preparation_work+whole_work(d)-1;
  const auto seed=denied(w,bank,limits);
  CHECK(seed.second_preparation.seed_verified&&seed.second_preparation.seed_verification.completed&&seed.conditioned.prefixes_started==1&&!seed.conditioned.prefixes_completed&&!seed.conditioned.a_materializations&&seed.conditioned.a_verification_work>0&&seed.conditioned.a_verification_work<whole_work(d)&&seed.conditioned.a_work==seed.conditioned.a_verification_work+3&&seed.optimization.identity_work==seed.conditioned.a_verification_work&&!seed.optimization.identity_verifications&&!seed.conditioned.b_selector_work&&!seed.conditioned.b_rebuilds&&!seed.conditioned.b_search_work&&!seed.conditioned.b_search_identity_verifications&&!seed.conditioned.b_selections_completed&&!seed.optimization.materialized_nodes&&!seed.working.peak_bytes);
  stage="query seed is separate from fresh B selection seed and global owned verification";
  limits=k::policy(2);limits.kernel.work.max_work=full.work-full.optimization.final_work-1;
  const auto bseed=denied(w,bank,limits);
  CHECK(bseed.second_preparation.seed_verified&&bseed.conditioned.a_verification_work==whole_work(d)&&!bseed.conditioned.a_materializations&&bseed.conditioned.b_selector_work>0&&!bseed.conditioned.b_rebuilds&&!bseed.conditioned.b_preparation_seed_verifications&&!bseed.conditioned.b_search_identity_verifications&&bseed.conditioned.b_search_identity_work>0&&!bseed.conditioned.b_selections_completed);
  limits=k::policy(2);limits.kernel.work.max_work=full.work-1;const auto final=denied(w,bank,limits);
  CHECK(final.conditioned.prefixes_completed==1&&final.conditioned.b_search_identity_verifications==1&&final.conditioned.b_selections_completed==1&&final.conditioned.b_selections_verified==1&&!final.optimization.verification.completed);
  limits=k::policy(2);limits.kernel.work.max_work=full.work;error e{};l::rs_fold_handle exact{};l::resident_rs_part_bank_pair_report r{};
  CHECK(w.create_rs_part_bank_joint("exact",bank,f::selector(1),limits,exact,r,e)&&r.work==full.work&&w.drop_rs_fold(exact,e));
  ogi::stop_source stop{};CHECK(stop.request_stop());limits=k::policy(2);limits.kernel.cancellation=stop.get_token();CHECK(denied(w,bank,limits).cancelled);
  limits=k::policy(2);limits.kernel.max_classes=f::weighted(d).count-1;denied(w,bank,limits);query(w,bank,x,d,t,2);
  stage="one-byte working budget fits direct identity; uncached still needs its owned A carrier";
  CHECK(!full.working.peak_bytes&&uncached.working.peak_bytes>1);
  for(unsigned kind=0;kind<3;++kind){memory_budget memory{64*mib};{
    auto options=f::options();options.working_bytes=kind?uncached.working.peak_bytes-uint64_t(kind==1):1;
    l::workspace probe{memory,options};const auto b=begin(probe,paths,x);
    if(!kind){const auto success=query(probe,b,x,d,t,2);CHECK(!success.working.peak_bytes&&!success.working.allocations);denied(probe,b,k::policy(1));}
    else if(kind==1)denied(probe,b,k::policy(1));else query(probe,b,x,d,t,1);
    CHECK(probe.retire_rs_part_bank(b,e));h::empty(probe);
  }CHECK(!memory.current());}
}
void run(const char* const* paths,const fixture& x){
  stage="same complete literal domain and exact ORIGINAL identity coordinates";
  const auto d=data(x);const auto t=expected(x,d);write(paths,x,d);memory_budget memory{64*mib};{
    l::workspace w{memory,f::options(x.storage,x.storage==storage_backend::chain?1:4)};const auto bank=begin(w,paths,x);
    const auto off=query(w,bank,x,d,t,0),uncached=query(w,bank,x,d,t,1),cached=query(w,bank,x,d,t,2);
    CHECK(off.optimization.selected_derivation==cached.optimization.selected_derivation&&uncached.optimization.selected_derivation==cached.optimization.selected_derivation&&uncached.conditioned.a_materializations==cached.conditioned.a_materializations+1&&uncached.conditioned.a_work>cached.conditioned.a_work&&uncached.conditioned.a_verification_work==cached.conditioned.a_verification_work&&uncached.optimization.candidates_scored==cached.optimization.candidates_scored&&uncached.conditioned.covered_derivations==cached.conditioned.covered_derivations);
    if(x.kind==model::singleton&&x.storage==storage_backend::chain&&!x.partitioned)resources(w,bank,paths,x,d,t,cached,uncached);
    query(w,bank,x,d,t,2,true);error e{};l::rs_fold_handle output{};CHECK(w.lookup_rs_fold("winner",output,e)&&w.retire_rs_part_bank(bank,e));
    h::verified(*w.rs_fold_view(output,e),tree(x,av(x,t.a),bv(x,t.b)),d,t.total,t.ua);
    l::resident_rs_checkpoint_report cp{};CHECK(w.rs_checkpoint(output,paths[2],{},cp,e)&&cp.checkpoint.verified&&cp.checkpoint.published&&w.drop_rs_fold(output,e));h::empty(w);
  }CHECK(!memory.current());memory_budget fresh_memory{64*mib};{
    l::workspace fresh{fresh_memory,f::options(x.storage)};const auto output=h::load(fresh,"fresh",paths[2]);error e{};
    h::verified(*fresh.rs_fold_view(output,e),tree(x,av(x,t.a),bv(x,t.b)),d,t.total,t.ua);CHECK(fresh.drop_rs_fold(output,e));h::empty(fresh);
  }CHECK(!fresh_memory.current()&&!unlink(paths[2]));for(unsigned i=0;i<a_count(x);++i)CHECK(!unlink(paths[i]));
}
} // namespace
int main(){
  fixture x{};const uint64_t totals[]{18,18,18,15};
  for(unsigned a=0;a<2;++a)for(unsigned b=0;b<2;++b){const auto score=f::full_score(tree(x,a,b),data(x));CHECK(score.total==totals[2*a+b]&&score.ua==2);}
  x.kind=model::tie;for(unsigned a=0;a<2;++a)for(unsigned b=0;b<2;++b){const auto score=f::full_score(tree(x,a,b),data(x));CHECK(score.total==2&&score.ua==uint64_t(!a));}
  x.kind=model::nonzero;for(unsigned a=0;a<2;++a){const auto score=f::full_score(tree(x,a,0),data(x));CHECK(score.total==(a?2u:3u)&&!score.ua);}
  char directory[]="/tmp/ogi-identity-seed-XXXXXX";CHECK(mkdtemp(directory));char names[3][512]{};const char* paths[3]{};
  for(unsigned i=0;i<3;++i){snprintf(names[i],sizeof names[i],"%s/record%u.pb",directory,i);paths[i]=names[i];}
  for(unsigned backend=0;backend<2;++backend)for(unsigned part=0;part<2;++part){
    fixture s{};s.storage=backend?storage_backend::cdra:storage_backend::chain;s.partitioned=part;
    for(unsigned original=0;original<2;++original){s.original=original;run(paths,s);}
    s.original=0;s.kind=model::tie;run(paths,s);s.kind=model::singleton;run(paths,s);
  }
  for(unsigned backend=0;backend<2;++backend)for(unsigned original=0;original<2;++original){
    fixture s{};s.kind=model::nonzero;s.partitioned=true;s.original=original;s.storage=backend?storage_backend::cdra:storage_backend::chain;run(paths,s);
  }
  CHECK(!rmdir(directory));puts("fresh original whole query seed before UB; separate B seeds and ORIGINAL owned final; no A0 copy");
}
