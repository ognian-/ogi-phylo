#pragma once
#include "rs_sampled_round_fixture.hpp"
#include <ogi_phylo/rs_locus_round.hpp>

// Independent App319 literals, frozen against eb658df before implementation.
// Only public fixed-fold observations and held fixture writers are used.
namespace locus_selection_index_test {
using namespace ogi_phylo;
namespace t=rs_sampled_round_test;
constexpr uint64_t none=__UINT64_MAX__,mib=uint64_t{1}<<20;
constexpr uint64_t increment=0x9e3779b97f4a7c15ULL,rejection_seed=uint64_t{0}-increment;
[[noreturn]] inline void die(char const* text,int line){fprintf(stderr,"locus index original:%d %s\n",line,text);abort();}
#define INDEX_CHECK(x) do{if(!(x))::locus_selection_index_test::die(#x,__LINE__);}while(false)
inline t::tree several(){auto x=t::start(14);const auto primary=t::join(x,0,1),left=t::six(x,2),right=t::six(x,8);
  const auto twelve=t::join(x,left,right);x.root=t::join(x,primary,twelve);return x;}
inline t::tree singleton(){auto x=t::start(8);const auto primary=t::join(x,0,1),six=t::six(x,2);x.root=t::join(x,primary,six);return x;}
inline t::tree empty(){auto x=t::start(14);auto root=t::join(x,0,1);for(unsigned i=2;i<14;++i)root=t::join(x,root,int(i));x.root=root;return x;}
inline void initialize(rs_fold& out,memory_budget& owner,t::tree const& shape,storage_backend storage=storage_backend::chain){
  memory_budget raw_owner{32*mib};{
    graph raw{};error e{};rs_fold_metrics r{};const auto data=t::weighted_data();
    INDEX_CHECK(t::fixture(raw,{.memory=&raw_owner,.storage=storage},e,shape,data)&&
      out.initialize(raw,{.memory=&owner,.storage=storage},rs_normalization::input_order_left_comb,{},r,e)&&r.prepared);
  }INDEX_CHECK(!raw_owner.current());
}
struct row {uint64_t cut{},part{},left{},right{};};
struct roster {row rows[2048]{};uint64_t count{};};
inline roster enumerate(rs_fold const& source,uint64_t low,uint64_t high){
  roster out{};INDEX_CHECK(low&&low<=high&&source.usable());
  for(uint64_t id=0;id<source.node_count();++id){const auto* n=source.node(id);INDEX_CHECK(n);
    if(id==source.root()||n->logical_leaf!=none)continue;
    INDEX_CHECK(n->partition_count==1);const auto* p=source.partition(n->partitions_begin);INDEX_CHECK(p&&p->slot_count==2);
    const auto* l=source.slot(p->slots_begin);const auto* r=source.slot(p->slots_begin+1);
    INDEX_CHECK(l&&r&&l->alternative_count==1&&r->alternative_count==1);
    const auto* a=source.node(source.alternative(l->alternatives_begin));const auto* b=source.node(source.alternative(r->alternatives_begin));
    INDEX_CHECK(a&&b&&n->clade.count==a->clade.count+b->clade.count);
    if(n->clade.count>=low&&n->clade.count<=high&&a->clade.count>=3&&b->clade.count>=3){
      INDEX_CHECK(out.count<2048);out.rows[out.count++]={id,n->clade.count,a->clade.count,b->clade.count};
    }
  }return out;
}
inline void manual(roster const& actual,rs_fold const& source,uint64_t const* masks,unsigned count){
  // Expected member sets are authored below, never obtained from eligibility.
  const auto literal=t::read(source);INDEX_CHECK(actual.count==count);row wanted[4]{};INDEX_CHECK(count<=4);
  for(unsigned i=0;i<count;++i){wanted[i].cut=t::find(literal,masks[i]);wanted[i].part=t::population(masks[i]);
    wanted[i].left=t::population(t::members(literal,literal.left[wanted[i].cut]));
    wanted[i].right=t::population(t::members(literal,literal.right[wanted[i].cut]));}
  for(unsigned i=0;i<count;++i)for(unsigned j=i+1;j<count;++j)if(wanted[j].cut<wanted[i].cut){const auto x=wanted[i];wanted[i]=wanted[j];wanted[j]=x;}
  for(unsigned i=0;i<count;++i)INDEX_CHECK(actual.rows[i].cut==wanted[i].cut&&actual.rows[i].part==wanted[i].part&&
    actual.rows[i].left==wanted[i].left&&actual.rows[i].right==wanted[i].right);
}
constexpr uint64_t mix(uint64_t x){x=(x^(x>>30))*0xbf58476d1ce4e5b9ULL;x=(x^(x>>27))*0x94d049bb133111ebULL;return x^(x>>31);}
static_assert(mix(0)==0&&mix(increment)==16294208416658607535ULL&&mix(increment)%3==1);
// For bound3 the rejection threshold is1: seed -increment first emits0,
// then emits the accepted value above and selects the literal ordinal1.
inline uint64_t draw(uint64_t& state,uint64_t bound,uint64_t& draws){INDEX_CHECK(bound);if(bound==1)return 0;
  const auto threshold=(uint64_t{0}-bound)%bound;for(;;){state+=increment;++draws;const auto value=mix(state);if(value>=threshold)return value%bound;}}
inline void expected(rs_locus_selection_metrics const& r,roster const& domain,uint64_t low,uint64_t high,uint64_t seed){
  uint64_t state=seed,draws{},ordinal=none;if(domain.count)ordinal=draw(state,domain.count,draws);
  INDEX_CHECK(r.status==rs_status::complete&&r.prepared&&r.completed&&!r.cancelled&&r.eligible_loci==domain.count&&
    r.min_leaves==low&&r.max_leaves==high&&r.initial_rng_state==seed&&r.final_rng_state==state&&r.rng_draws==draws&&
    r.no_eligible==!domain.count&&r.selected==bool(domain.count));
  if(domain.count){const auto row=domain.rows[ordinal];INDEX_CHECK(r.selected_ordinal==ordinal&&r.selected_cut==row.cut&&
    r.part_leaves==row.part&&r.child_leaves[0]==row.left&&r.child_leaves[1]==row.right);}
  else INDEX_CHECK(r.selected_ordinal==none&&r.selected_cut==none&&!r.part_leaves&&!r.child_leaves[0]&&!r.child_leaves[1]);
}
inline void equivalent(rs_locus_selection_metrics const& x,rs_locus_selection_metrics const& z){
  INDEX_CHECK(x.status==z.status&&x.min_leaves==z.min_leaves&&x.max_leaves==z.max_leaves&&x.classes==z.classes&&
    x.sites==z.sites&&x.logical_leaves==z.logical_leaves&&x.eligible_loci==z.eligible_loci&&
    x.selected_ordinal==z.selected_ordinal&&x.selected_cut==z.selected_cut&&x.part_leaves==z.part_leaves&&
    x.child_leaves[0]==z.child_leaves[0]&&x.child_leaves[1]==z.child_leaves[1]&&
    x.initial_rng_state==z.initial_rng_state&&x.final_rng_state==z.final_rng_state&&x.rng_draws==z.rng_draws&&
    x.prepared==z.prepared&&x.completed==z.completed&&x.no_eligible==z.no_eligible&&x.selected==z.selected&&x.cancelled==z.cancelled);
}
} // namespace locus_selection_index_test
