// ORIGINAL App372 epoch/container tests; root owns compilation and execution.
#include "epoch_fixture.hpp"
#include "app368/app368_fixture.hpp"

namespace a=archive372;
namespace legacy=app368;
using namespace ogi_phylo;
namespace {
uint64_t accepted{},refused{},mutations{},minima{};
template<class Roles> load_options output(Roles& roles){return roles.options();}
template<> load_options output(legacy::memory_roles& roles){return roles.output();}
template<class Roles> rs_local_domain_persistence_metrics restore(const char* file,Roles& roles,rs_local_domain& domain,
    uint64_t& extra,rs_chart_persistence_limits limits=a::epoch_persistence()){
  a::epoch_io io{};rs_local_domain_persistence_metrics m{};error e{};
  ARCH372(domain.restore(file,roles.budgets(),output(roles),io.budgets(roles.scratch),io.io,limits,extra,m,e));
  ARCH372(m.attempted&&m.completed&&m.restored&&m.published&&m.carrier.verified&&m.carrier.reload_score.completed&&io.empty());
  ++accepted;return m;
}
void reject(const char* file,rs_chart_persistence_limits limits=a::epoch_persistence(),bool legacy_roles=false){
  const auto invoke=[&](auto& roles){
    rs_local_domain domain{};a::epoch_io io{};rs_local_domain_persistence_metrics m{};error e{};uint64_t extra=41;
    ARCH372(!domain.restore(file,roles.budgets(),output(roles),io.budgets(roles.scratch),io.io,limits,extra,m,e));
    ARCH372(e.code!=errc::none&&!m.completed&&!m.restored&&!m.published&&m.work<=limits.work.max_work&&extra==41+m.work&&io.empty());
    rs_local_domain_metrics missing{};ARCH372(!domain.inspect(missing,e));domain.reset();ARCH372(roles.empty());
  };
  if(legacy_roles){legacy::memory_roles roles{};invoke(roles);}else{a::epoch_roles roles{};invoke(roles);}
  ++refused;
}
void policy(const rs_local_domain& domain,bool moderate){
  rs_locus_trajectory_limits p{};rs_local_experiment_geometry g{};error e{};
  ARCH372(domain.inspect_policy(p,g,e));
  ARCH372(p.experiment==(moderate?rs_locus_experiment_kind::moderate:rs_locus_experiment_kind::legacy));
  ARCH372(p.search.local.cut_batch==(moderate?8u:1u));
  if(moderate){ARCH372(p.whole.min_leaves==101&&p.whole.max_leaves==300&&p.whole.retain_per_locus==2&&p.max_loci==16);
    ARCH372(p.search.starts==10&&p.search.max_sweeps==3&&p.search.perturbations==16&&p.search.max_keys==128&&p.search.max_donors==16);
    ARCH372(p.search.local.max_nodes==100000&&p.search.local.max_trials==12672320);}
}
void legacy_container(const char* directory){
  a::phase="legacy epoch35 words and unchanged outer v1 compatibility";
  legacy::fixture f{};f.setup(legacy::data{},0,16,3,legacy::allowances(17,23));
  a::epoch_io io{};char good[1024]{},v1path[1024]{},bad[1024]{};
  a::path(good,directory,"legacy-epoch-v1.outer-v2");a::path(v1path,directory,"legacy-epoch-v1.outer-v1");a::path(bad,directory,"legacy-epoch-bad");
  a::erase(good);a::erase(v1path);a::erase(bad);error e{};rs_local_domain_persistence_metrics saved{};
  ARCH372(f.domain.checkpoint(good,io.budgets(f.roles.scratch),io.io,a::epoch_persistence(),saved,e)&&saved.completed&&saved.published&&io.empty());
  policy(f.domain,false);a::bytes wire;wire.read(good);const auto x=a::outer(wire);
  ARCH372(x.version==2&&x.epoch[0]==1&&x.epoch_words==35&&x.epoch[19]<=1&&x.epoch[15]<=100);
  a::bytes old;a::outer_v1(wire,x,old);old.write(v1path);const auto framing=a::outer(old);ARCH372(framing.version==1&&framing.epoch_words==35);
  {legacy::memory_roles roles{};rs_local_domain reloaded{};uint64_t extra{};restore(v1path,roles,reloaded,extra);policy(reloaded,false);reloaded.reset();ARCH372(roles.empty());}
  {legacy::memory_roles roles{};rs_local_domain reloaded{};uint64_t extra{};restore(good,roles,reloaded,extra);policy(reloaded,false);reloaded.reset();ARCH372(roles.empty());}
  // A version word cannot conjure two missing experiment words from the same
  // legacy payload. Rehash it so the refusal reaches shape/policy validation.
  {a::bytes changed;a::clone(wire,changed);changed.set(x.sections[3],2);a::seal(changed,"L3LOCE2\0");changed.write(bad);reject(bad,a::epoch_persistence(),true);++mutations;}
  f.domain.reset();ARCH372(f.roles.empty());
}
void moderate_container(const char* directory){
  a::phase="moderate epoch37 and outer v2 retains source/PLAN/P provenance";
  a::epoch_source source{};a::epoch_roles roles{};rs_local_domain domain{};a::initialize_epoch(domain,source,roles);
  a::epoch_io io{};char good[1024]{},v1path[1024]{},bad[1024]{},copy[1024]{};
  a::path(good,directory,"moderate-epoch-v2.outer-v2");a::path(v1path,directory,"moderate-epoch-v2.outer-v1");a::path(bad,directory,"moderate-epoch-bad");a::path(copy,directory,"moderate-immutable.copy");
  a::erase(good);a::erase(v1path);a::erase(bad);a::erase(copy);error e{};rs_local_domain_persistence_metrics saved{};
  ARCH372(domain.checkpoint(good,io.budgets(roles.scratch),io.io,a::epoch_persistence(),saved,e)&&saved.completed&&saved.published&&saved.carrier.verified&&io.empty());
  a::zero_objective(domain);policy(domain,true);a::bytes wire;wire.read(good);wire.write(copy);const auto x=a::outer(wire);
  ARCH372(x.version==2&&x.epoch_words==37&&x.epoch[0]==2&&x.epoch[35]==1&&x.epoch[36]==8);
  ARCH372(x.epoch[1]==204&&x.epoch[14]==101&&x.epoch[15]==300&&x.epoch[16]==2&&x.epoch[17]==10&&x.epoch[18]==3&&x.epoch[19]==16);
  ARCH372(x.epoch[20]==128&&x.epoch[21]==16&&x.epoch[22]==100000&&x.epoch[24]==12672320&&x.epoch[11]==16);
  ARCH372(!x.epoch[30]&&!x.epoch[31]&&!x.epoch[33]);
  a::epoch_roles restored_roles{};rs_local_domain restored{};uint64_t extra{};
  const auto loaded=restore(good,restored_roles,restored,extra);a::zero_objective(restored);policy(restored,true);
  ARCH372(extra==loaded.work&&loaded.domain.allowances.work_spent==saved.domain.allowances.work_spent&&loaded.domain.allowances.persistence_spent>=saved.domain.allowances.persistence_spent);
  restored.reset();ARCH372(restored_roles.empty());
  // The old envelope has no moderate-domain authority even if its trailer and
  // four section extents are perfectly valid and its full v2 epoch is retained.
  a::bytes old;a::outer_v1(wire,x,old);old.write(v1path);reject(v1path);++mutations;
  const auto mutate=[&](unsigned field,uint64_t value){a::bytes changed;a::clone(wire,changed);changed.set(x.sections[3]+8*field,value);a::seal(changed,"L3LOCE2\0");changed.write(bad);reject(bad);++mutations;};
  mutate(0,0);mutate(0,1);mutate(0,3);mutate(35,0);mutate(35,2);mutate(36,0);mutate(36,9);mutate(36,a::none);
  mutate(14,100);mutate(15,301);mutate(17,17);mutate(18,65);mutate(19,17);mutate(25,0);mutate(26,2);
  mutate(30,17);mutate(31,a::none);mutate(32,a::none);mutate(33,a::none);mutate(34,a::none);
  mutate(3,x.epoch[2]+1);mutate(5,x.epoch[4]+1);
  // Save restore minima are separate from saved W/P ceilings. Minus-one byte
  // and exact measured reconstruction work exercise admission without refuel.
  auto limit=a::epoch_persistence();limit.max_bytes=wire.size-1;reject(good,limit);
  limit=a::epoch_persistence();limit.max_record_bytes=1;reject(good,limit);
  limit=a::epoch_persistence();ARCH372(loaded.work);limit.work.max_work=loaded.work-1;reject(good,limit);
  {a::epoch_roles exact{};rs_local_domain current{};uint64_t p{};limit=a::epoch_persistence();limit.max_bytes=wire.size;limit.work.max_work=loaded.work;
    const auto m=restore(good,exact,current,p,limit);ARCH372(m.work==loaded.work&&p==loaded.work);a::zero_objective(current);current.reset();ARCH372(exact.empty());++minima;}
  const uint64_t cuts[]{0,7,15,wire.size/2,wire.size-1};for(auto n:cuts){a::truncated(wire,bad,n);reject(bad);}
  a::appended(wire,bad);reject(bad);{a::bytes corrupted;a::clone(wire,corrupted);corrupted.data[x.sections[3]+16]^=0x80;corrupted.write(bad);reject(bad);}
  a::same_file(good,copy);domain.reset();ARCH372(roles.empty()&&io.empty());
}
}
int main(int argc,char** argv){ARCH372(argc==2);legacy_container(argv[1]);moderate_container(argv[1]);
  printf("ORIGINAL App372 epoch archive PASS accepts=%llu refusals=%llu resealed_shape_policy_mutations=%llu exact_minima=%llu\n",
    (unsigned long long)accepted,(unsigned long long)refused,(unsigned long long)mutations,(unsigned long long)minima);
}
