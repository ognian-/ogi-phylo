#include "rs_part_bank_pair_cached_fixture.hpp"

using namespace ogi_phylo;
namespace {
namespace k=rs_part_bank_pair_cached_test;
namespace h=k::h;
namespace f=k::f;
namespace l=larch3;
constexpr uint64_t mib=f::mib;
const char* stage="setup";
[[noreturn]] void failed(const char* text,int line){fprintf(stderr,"secondary-aware donor:%d %s stage=%s\n",line,text,stage);abort();}
#define CHECK(x) do{if(!(x))failed(#x,__LINE__);}while(false)
struct fixture {storage_backend storage{storage_backend::chain};bool partitioned{},reverse{},tie{};unsigned original{};};
f::tree tree(unsigned a,unsigned b,bool donor=false,bool second_partition=false){auto t=k::right_display(a,b,donor);if(second_partition&&b)k::swap_root(t,t.anchor[1]);return t;}
f::data data(const fixture& x){return x.tie?f::ua_tie():f::observations();}
void write(const char* const* paths,const fixture& x){const auto d=data(x);f::write(paths[0],tree(x.original,x.original),d,true);f::write(paths[1],tree(x.original,1-x.original,true),d);f::write(paths[2],tree(1-x.original,x.original,true),d,true);f::write(paths[3],tree(x.original,x.original,true),d);}
l::rs_part_bank_handle begin(l::workspace& w,const char* path,bool partitioned,rs_part_family_limits limits={}){return h::begin(w,path,partitioned?l::rs_part_bank_mode::partitioned:l::rs_part_bank_mode::strict,limits);}
l::resident_rs_part_bank_pair_add_report add(l::workspace& w,l::rs_part_bank_handle bank,const char* path,uint64_t a_before,uint64_t a_after,uint64_t b_before,uint64_t b_after,bool changed=true,rs_context_limits limits={}){
  const auto source=h::load(w,"donor",path);const auto before=h::stats(w,bank);error e{};
  l::resident_rs_part_bank_pair_add_report r{};CHECK(w.add_rs_part_bank_pair(bank,source,f::selector(1),limits,r,e));const auto& p=r.primary;
  CHECK(p.attempted&&p.completed&&p.changed==changed&&p.published==changed&&!p.query.current_bytes&&p.work<=p.max_work&&r.secondary_selector_work&&r.secondary_cut!=before.anchor_cut);
  CHECK(p.before.family.derivations==a_before&&p.after.family.derivations==a_after&&p.preparation.derivations==a_after&&r.secondary_before.derivations==b_before&&r.secondary_after.derivations==b_after&&p.preparation.prepared&&p.preparation.seed_verified&&r.secondary_before.prepared&&r.secondary_before.seed_verified&&r.secondary_after.prepared&&r.secondary_after.seed_verified);
  // Primary preparation is an immutable construction-origin snapshot. The
  // current append validates just this donor; both secondary builds are fresh.
  CHECK(p.append.attempted&&p.append.completed&&p.append.context_reused&&p.append.seed_reused&&
    p.append.family_reused==(a_before==a_after)&&p.append.sources_before==before.donor_count&&
    p.append.sources_after==before.donor_count+1);
  CHECK(p.work>=p.append.work+r.secondary_before.work+r.secondary_after.work+r.secondary_selector_work);
  CHECK(p.after.version==before.version+uint64_t(changed));
  CHECK(p.after.donor_count==before.donor_count+uint64_t(changed));
  CHECK(p.controller.current_bytes==p.after.controller.current_bytes);
  if(p.append.family_reused)CHECK(p.preparation.work==before.family.work&&p.preparation.sources_checked==before.family.sources_checked);
  if(!changed)h::stable(before,h::stats(w,bank));
  rs_part_partition_metrics row{};CHECK(w.inspect_rs_part_bank_partition(bank,0,row,e)&&row.slot_leaves[0]==1&&row.slot_leaves[1]==3&&row.slot_options[0]==1&&row.slot_options[1]==a_after&&!row.derivation_offset&&row.derivations==a_after);
  CHECK(w.drop_rs_fold(source,e)&&!h::snapshot(w).fold_count&&!h::snapshot(w).graph_count);return r;
}
l::resident_rs_part_bank_pair_add_report rejected(l::workspace& w,l::rs_part_bank_handle bank,l::rs_fold_handle source,l::rs_part_anchor_selector selector,rs_context_limits limits={},errc code=errc::resource_limit){
  const auto before=h::stats(w,bank);const auto snapshot=h::snapshot(w);l::resident_rs_part_bank_pair_add_report r{};error e{};
  CHECK(!w.add_rs_part_bank_pair(bank,source,selector,limits,r,e)&&e.code==code&&!r.primary.completed&&!r.primary.changed&&!r.primary.published&&!r.primary.query.current_bytes&&r.primary.work<=r.primary.max_work);
  h::stable(before,h::stats(w,bank));h::same_snapshot(snapshot,h::snapshot(w));return r;
}
struct truth {unsigned a{},b{};uint64_t total{},ua{},local_gains{};};
truth expected(const fixture& x,unsigned da,unsigned db,unsigned a0,unsigned b0){const auto d=data(x);auto first=f::full_score(tree(a0,b0),d);truth out{0,0,first.total,first.ua,0};
  for(unsigned a=0;a<da;++a){auto local=f::full_score(tree(a0^a,b0),d);for(unsigned b=0;b<db;++b){const auto v=f::full_score(tree(a0^a,b0^b),d);if(v.total<local.total){local=v;++out.local_gains;}if(v.total<out.total){out.a=a;out.b=b;out.total=v.total;out.ua=v.ua;}}}return out;}
constexpr uint64_t copy_bytes=19*sizeof(rs_fold_node)+9*sizeof(rs_fold_partition)+18*sizeof(rs_fold_slot)+18*sizeof(uint64_t);
l::resident_rs_part_bank_pair_report query(l::workspace& w,l::rs_part_bank_handle bank,const fixture& x,unsigned da,unsigned db,unsigned a0,unsigned b0,unsigned mode,bool keep=false,bool second_partition=false){
  const auto t=expected(x,da,db,a0,b0);const auto before=h::stats(w,bank);const auto snapshot=h::snapshot(w);l::rs_fold_handle output{};l::resident_rs_part_bank_pair_report r{};error e{};
  CHECK(w.create_rs_part_bank_joint("winner",bank,f::selector(1),k::policy(mode),output,r,e)&&r.attempted&&r.published&&output.owner==&w&&!r.query.current_bytes&&!r.working.current_bytes&&r.output.current_bytes);
  const auto& q=r.optimization;const auto& c=r.conditioned;const auto whole=83*f::weighted(data(x)).count;
  CHECK(q.completed&&q.optimal&&q.verified&&q.side_derivations[0]==da&&q.side_derivations[1]==db&&q.derivations==da*db&&q.candidates_scored+c.covered_derivations==da*db&&q.selected_derivation==t.a*db+t.b&&q.score==t.total&&q.ua_score==t.ua);
  CHECK(q.identity_verifications==1&&q.identity_verification.completed&&q.identity_work==whole&&q.identity_verification.score==before.family.seed_score&&q.verification.completed&&q.verification.work==whole&&q.verification.score==t.total&&q.verification.ua_score==t.ua&&q.incumbents_verified==uint64_t(t.total<before.family.seed_score));
  CHECK(r.second_preparation.prepared&&r.second_preparation.seed_verified&&r.second_preparation.sources_checked==before.donor_count&&r.work==r.selector_work+r.preparation_work+q.work&&r.work<=r.max_work&&r.controller.current_bytes==before.controller.current_bytes);
  CHECK(q.selected[0].partition==0&&!q.selected[0].left&&q.selected[0].right==t.a&&q.selected[0].derivation==t.a&&q.selected[1].partition==(second_partition?t.b:0)&&q.selected[1].left==0&&q.selected[1].right==(second_partition?0:t.b)&&q.selected[1].derivation==t.b);
  if(mode){const auto rebuilt=da-1;CHECK(c.prefixes_started==da&&c.prefixes_completed==da&&c.a_materializations==rebuilt&&c.working_restorations==rebuilt&&c.b_rebuilds==da-1&&!c.b_preparation_seed_verifications&&c.b_search_identity_verifications==da&&c.b_incumbents_verified==t.local_gains&&c.a_verification_work==whole&&c.b_search_identity_work==da*whole&&c.b_selector_work&&c.correspondence_work&&c.b_selections_completed==da&&c.b_selections_verified==da&&!c.b_final_verifications);const auto emissions=da+t.local_gains;CHECK(q.materialized_nodes==19*emissions&&q.materialized_clade_members==48*emissions&&q.topology_copy_bytes==copy_bytes*emissions);if(da==1)CHECK(!r.working.peak_bytes&&!r.working.allocations&&c.a_work==whole+3);}
  const auto* fold=w.rs_fold_view(output,e);CHECK(fold);h::verified(*fold,tree(a0^t.a,b0^t.b,false,second_partition),data(x),t.total,t.ua);h::stable(before,h::stats(w,bank));
  if(!keep){CHECK(w.drop_rs_fold(output,e));h::same_snapshot(snapshot,h::snapshot(w));}return r;
}
void modes(l::workspace& w,l::rs_part_bank_handle bank,const fixture& x,unsigned da,unsigned db,unsigned a0,unsigned b0){for(unsigned mode=0;mode<3;++mode)query(w,bank,x,da,db,a0,b0,mode);}
void primary_only(l::workspace& w,l::rs_part_bank_handle bank,const fixture& x,unsigned da){stage="retention expands the donor pool while the primary family and legacy four modes stay exact";const auto before=h::stats(w,bank);error e{};const auto identity=f::full_score(tree(x.original,x.original),data(x));
  for(unsigned mode=0;mode<4;++mode){l::rs_fold_handle output{};l::resident_rs_part_bank_query_report r{};auto limits=k::policy(mode);limits.bound_early_cut=mode==3;CHECK(w.create_rs_part_bank_joint("primary",bank,limits,output,r,e)&&r.optimization.completed&&r.optimization.verified&&r.optimization.derivations==da&&r.optimization.selected_identity&&r.optimization.score==identity.total&&r.optimization.ua_score==identity.ua);h::verified(*w.rs_fold_view(output,e),tree(x.original,x.original),data(x),identity.total,identity.ua);CHECK(w.drop_rs_fold(output,e));h::stable(before,h::stats(w,bank));}
}
void checkpoint(l::workspace& w,l::rs_part_bank_handle bank,const char* path){error e{};l::resident_rs_part_bank_checkpoint_report r{};CHECK(w.checkpoint_rs_part_bank(bank,path,{},r,e)&&r.completed&&r.published);}
void finish(l::workspace& w,l::rs_part_bank_handle bank,const fixture& x,const char* path){query(w,bank,x,2,2,x.original,x.original,2,true);error e{};l::rs_fold_handle output{};CHECK(w.lookup_rs_fold("winner",output,e)&&w.retire_rs_part_bank(bank,e));const auto t=expected(x,2,2,x.original,x.original);h::verified(*w.rs_fold_view(output,e),tree(x.original^t.a,x.original^t.b),data(x),t.total,t.ua);l::resident_rs_checkpoint_report r{};CHECK(w.rs_checkpoint(output,path,{},r,e)&&r.checkpoint.verified&&r.checkpoint.published&&w.drop_rs_fold(output,e));h::empty(w);}
void core(const char* const* paths,const fixture& x){stage="separate B-only and A-only donors yield the full independent joint winner in either order";write(paths,x);const unsigned first=x.reverse?2:1,last=x.reverse?1:2,da=x.reverse?2:1,db=x.reverse?1:2;memory_budget memory{64*mib};{
  l::workspace w{memory,f::options(x.storage,x.storage==storage_backend::chain?1:4)};const auto bank=begin(w,paths[0],x.partitioned);h::add(w,bank,paths[1],false);
  add(w,bank,paths[3],1,1,1,1,false);add(w,bank,paths[first],1,da,1,db);const auto first_stats=h::stats(w,bank);CHECK(first_stats.version==2&&first_stats.donor_count==1&&first_stats.family.pinned_sources==da&&first_stats.family.sources_checked==uint64_t(da>1));primary_only(w,bank,x,da);modes(w,bank,x,da,db,x.original,x.original);checkpoint(w,bank,paths[4]);
  add(w,bank,paths[last],da,2,db,2);add(w,bank,paths[first],2,2,2,2,false);const auto full=h::stats(w,bank);CHECK(full.version==3&&full.donor_count==2&&full.family.pinned_sources==2&&full.family.sources_checked==(x.reverse?1u:2u));modes(w,bank,x,2,2,x.original,x.original);finish(w,bank,x,paths[5]);
}CHECK(!memory.current());memory_budget restored_memory{64*mib};{
  l::workspace w{restored_memory,f::options(x.storage)};l::rs_part_bank_handle bank{};l::resident_rs_part_bank_restore_report r{};error e{};CHECK(w.restore_rs_part_bank("restored",paths[4],{},bank,r,e)&&r.completed&&r.published);const auto before=h::stats(w,bank);CHECK(before.version==2&&before.donor_count==1&&before.family.derivations==da&&before.family.pinned_sources==da&&before.family.sources_checked==1);modes(w,bank,x,da,db,x.original,x.original);add(w,bank,paths[last],da,2,db,2);add(w,bank,paths[first],2,2,2,2,false);modes(w,bank,x,2,2,x.original,x.original);finish(w,bank,x,paths[6]);
}CHECK(!restored_memory.current());for(unsigned i=5;i<7;++i){memory_budget fresh_memory{64*mib};{
  l::workspace w{fresh_memory,f::options(x.storage)};const auto output=h::load(w,"fresh",paths[i]);error e{};const auto t=expected(x,2,2,x.original,x.original);h::verified(*w.rs_fold_view(output,e),tree(x.original^t.a,x.original^t.b),data(x),t.total,t.ua);CHECK(w.drop_rs_fold(output,e));h::empty(w);
}CHECK(!fresh_memory.current());}for(unsigned i=0;i<7;++i)CHECK(!unlink(paths[i]));}
void singleton_gain(const char* const* paths,const fixture& x,bool changed_partition=false){stage="A singleton with a retained B-only strict gain still needs incumbent and global owned witnesses";const auto d=data(x);f::write(paths[0],tree(1,0),d,true);f::write(paths[1],tree(1,1,true,changed_partition),d);memory_budget memory{64*mib};{
  l::workspace w{memory,f::options(x.storage)};const auto bank=begin(w,paths[0],x.partitioned);add(w,bank,paths[1],1,1,1,2);const auto stats=h::stats(w,bank);CHECK(stats.version==2&&stats.donor_count==1&&stats.family.derivations==1&&stats.family.pinned_sources==1);for(unsigned mode=0;mode<3;++mode){const auto r=query(w,bank,x,1,2,1,0,mode,false,changed_partition);CHECK(r.optimization.score==15&&r.optimization.ua_score==2&&r.optimization.selected_derivation==1);if(mode==2)CHECK(r.conditioned.b_incumbents_verified==1&&r.optimization.temporary_restorations==1&&r.optimization.materialized_nodes==38&&r.output.peak_bytes&&!r.working.peak_bytes);}
  checkpoint(w,bank,paths[4]);error e{};CHECK(w.retire_rs_part_bank(bank,e));h::empty(w);
}CHECK(!memory.current());memory_budget restored_memory{64*mib};{
  l::workspace w{restored_memory,f::options(x.storage)};l::rs_part_bank_handle bank{};l::resident_rs_part_bank_restore_report r{};error e{};CHECK(w.restore_rs_part_bank("restored",paths[4],{},bank,r,e)&&r.completed);const auto stats=h::stats(w,bank);CHECK(stats.donor_count==1&&stats.family.pinned_sources==1&&stats.family.sources_checked==1);query(w,bank,x,1,2,1,0,2,true,changed_partition);l::rs_fold_handle output{};CHECK(w.lookup_rs_fold("winner",output,e)&&w.retire_rs_part_bank(bank,e));h::verified(*w.rs_fold_view(output,e),tree(1,1,false,changed_partition),d,15,2);CHECK(w.drop_rs_fold(output,e));h::empty(w);
}CHECK(!restored_memory.current()&&!unlink(paths[0])&&!unlink(paths[1])&&!unlink(paths[4]));}
void limits_and_rollback(const char* const* paths){fixture x{};write(paths,x);stage="new add cumulative work exact and one-less preserves the previously published bank";uint64_t work{},controller_peak{},begin_peak{};{
  memory_budget memory{64*mib};{l::workspace w{memory,f::options()};const auto bank=begin(w,paths[0],false);begin_peak=h::stats(w,bank).controller.peak_bytes;const auto r=add(w,bank,paths[1],1,1,1,2);work=r.primary.work;controller_peak=r.primary.controller.peak_bytes;error e{};CHECK(work>1&&controller_peak>begin_peak&&w.retire_rs_part_bank(bank,e));h::empty(w);}CHECK(!memory.current());}
  for(unsigned exact=0;exact<2;++exact){memory_budget memory{64*mib};{l::workspace w{memory,f::options()};const auto bank=begin(w,paths[0],false);if(exact){rs_context_limits limits{};limits.work.max_work=work;CHECK(add(w,bank,paths[1],1,1,1,2,true,limits).primary.work==work);}else{const auto source=h::load(w,"donor",paths[1]);rs_context_limits limits{};limits.work.max_work=work-1;rejected(w,bank,source,f::selector(1),limits);error e{};CHECK(w.drop_rs_fold(source,e));modes(w,bank,x,1,1,0,0);}error e{};CHECK(w.retire_rs_part_bank(bank,e));h::empty(w);}CHECK(!memory.current());}
  stage="controller old/staged and secondary preparation overlap exact and one-less after valid producer";
  for(unsigned exact=0;exact<2;++exact){memory_budget memory{64*mib};{auto options=f::options();options.controller_bytes=controller_peak-uint64_t(!exact);l::workspace w{memory,options};const auto bank=begin(w,paths[0],false);if(exact)add(w,bank,paths[1],1,1,1,2);else{const auto source=h::load(w,"donor",paths[1]);rejected(w,bank,source,f::selector(1));error e{};CHECK(w.drop_rs_fold(source,e));}error e{};CHECK(w.retire_rs_part_bank(bank,e));h::empty(w);}CHECK(!memory.current());}
  stage="resident-source option and simultaneous-product caps remain authoritative";
  for(unsigned kind=0;kind<5;++kind){memory_budget memory{64*mib};{l::workspace w{memory,f::options()};rs_part_family_limits limits{};if(kind==0)limits.max_sources=1;if(kind==1)limits.max_options=1;if(kind==2)limits.max_derivations=1;if(kind==3)limits.max_derivations=3;if(kind==4)limits.max_derivations=4;const auto bank=begin(w,paths[0],false,limits);error e{};
    if(kind==1||kind==2){const auto source=h::load(w,"donor",paths[1]);rejected(w,bank,source,f::selector(1));CHECK(w.drop_rs_fold(source,e));modes(w,bank,x,1,1,0,0);}
    else{add(w,bank,paths[1],1,1,1,2);if(kind==4){add(w,bank,paths[2],1,2,2,2);query(w,bank,x,2,2,0,0,2);}else{const auto source=h::load(w,"donor",paths[2]);rejected(w,bank,source,f::selector(1));CHECK(w.drop_rs_fold(source,e));if(kind==0){const auto duplicate=h::load(w,"duplicate",paths[1]);const auto capped=rejected(w,bank,duplicate,f::selector(1));CHECK(!capped.primary.attempted);CHECK(w.drop_rs_fold(duplicate,e));}modes(w,bank,x,1,2,0,0);}}
    CHECK(w.retire_rs_part_bank(bank,e));h::empty(w);
  }CHECK(!memory.current());}
  stage="selector source cancellation and class failures retire all staged ownership";memory_budget memory{64*mib};{
    l::workspace w{memory,f::options()};const auto bank=begin(w,paths[0],false);const auto source=h::load(w,"donor",paths[1]);error e{};
    rejected(w,bank,source,f::selector(0),{},errc::unsupported);auto missing=f::selector(1);missing.descendant=f::text("absent-secondary-name");rejected(w,bank,source,missing,{},errc::unsupported);
    ogi::stop_source stop{};CHECK(stop.request_stop());rs_context_limits limits{};limits.cancellation=stop.get_token();CHECK(rejected(w,bank,source,f::selector(1),limits).primary.cancelled);limits={};limits.max_classes=5;rejected(w,bank,source,f::selector(1),limits);CHECK(w.drop_rs_fold(source,e));
    auto bad=data(x);bad.mask[9][6]=2;CHECK(!unlink(paths[3]));f::write(paths[3],tree(0,1,true),bad);const auto incompatible=h::load(w,"bad",paths[3]);rejected(w,bank,incompatible,f::selector(1),{},errc::unsupported);CHECK(w.drop_rs_fold(incompatible,e));
    const auto stale=h::load(w,"expired",paths[1]);CHECK(w.drop_rs_fold(stale,e));const auto current=h::load(w,"current",paths[1]);CHECK(current.slot==stale.slot&&current.generation!=stale.generation);l::resident_rs_part_bank_pair_add_report r{};const auto before=h::stats(w,bank);const auto snapshot=h::snapshot(w);CHECK(!w.add_rs_part_bank_pair(bank,stale,f::selector(1),{},r,e)&&!r.primary.attempted&&!r.primary.published);h::stable(before,h::stats(w,bank));h::same_snapshot(snapshot,h::snapshot(w));CHECK(w.drop_rs_fold(current,e));add(w,bank,paths[1],1,1,1,2);modes(w,bank,x,1,2,0,0);CHECK(w.retire_rs_part_bank(bank,e));h::empty(w);
  }CHECK(!memory.current());for(unsigned i=0;i<4;++i)CHECK(!unlink(paths[i]));
}
void partition_policy(const char* const* paths){stage="secondary root partition uses the bank's existing strict or partitioned policy";fixture x{};f::write(paths[0],tree(1,0),data(x));f::write(paths[1],tree(1,1,true,true),data(x));memory_budget memory{64*mib};{
  l::workspace w{memory,f::options()};const auto bank=begin(w,paths[0],false);const auto source=h::load(w,"donor",paths[1]);rejected(w,bank,source,f::selector(1),{},errc::unsupported);error e{};CHECK(w.drop_rs_fold(source,e)&&w.retire_rs_part_bank(bank,e));h::empty(w);
}CHECK(!memory.current()&&!unlink(paths[0])&&!unlink(paths[1]));x.partitioned=true;singleton_gain(paths,x,true);}
} // namespace
int main(){const auto d=f::observations(),tie=f::ua_tie();const uint64_t totals[]{18,18,18,15};for(unsigned a=0;a<2;++a)for(unsigned b=0;b<2;++b){const auto score=f::full_score(tree(a,b),d),tied=f::full_score(tree(a,b),tie);CHECK(score.total==totals[2*a+b]&&score.ua==2&&tied.total==2&&tied.ua==uint64_t(!a));}CHECK(f::full_score(tree(1,0),d).total==18&&f::full_score(tree(1,1),d).total==15);
  char directory[]="/tmp/ogi-secondary-donors-XXXXXX";CHECK(mkdtemp(directory));char names[7][512]{};const char* paths[7]{};for(unsigned i=0;i<7;++i){snprintf(names[i],sizeof names[i],"%s/record%u.pb",directory,i);paths[i]=names[i];}
  for(unsigned backend=0;backend<2;++backend)for(unsigned part=0;part<2;++part){fixture x{};x.storage=backend?storage_backend::cdra:storage_backend::chain;x.partitioned=part;for(unsigned original=0;original<2;++original)for(unsigned reverse=0;reverse<2;++reverse){x.original=original;x.reverse=reverse;core(paths,x);}x.original=0;x.reverse=false;x.tie=true;core(paths,x);x.tie=false;singleton_gain(paths,x);}
  limits_and_rollback(paths);partition_policy(paths);CHECK(!rmdir(directory));puts("secondary-aware admission: separate donors expose full joint winner, honest primary pin subset, transactional bounds and owned restore");
}
