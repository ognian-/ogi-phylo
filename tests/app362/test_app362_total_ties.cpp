// SOURCEBLIND C330 original. Only completed 04a4047 fixture/public interfaces
// and the curated App362 contract were read; Root alone compiles and runs it.
#include "rs_context_joint_fixture.hpp"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

using namespace ogi_phylo;
namespace {
namespace cf=rs_context_test;
namespace uf=rs_union_test;
constexpr uint64_t mib=uint64_t{1}<<20, none=__UINT64_MAX__;
constexpr const char* current_shape="((c,((a,b),(d,e))),f)";
constexpr const char* tied_shape="(((a,c),(b,(d,e))),f)";
constexpr const char* worse_shape="(((((a,c),d),b),e),f)";
[[noreturn]] void failed(const char* expression,int line) {
  fprintf(stderr,"App362 TOTAL-only ties:%d: %s\n",line,expression);abort();
}
#define CHECK(x) do { if(!(x))failed(#x,__LINE__); } while(false)

struct objective {uint64_t total{},ua{},assignments{};};

// Independent literal whole-tree oracle. Enumerate every legal endpoint state
// assignment, count original edges directly, and handle UA separately from the
// reference-edge TOTAL minimum. There are no production scores, DP rows,
// normalized fold IDs, context responses or old oracle calls in this function.
objective direct_whole(const char* shape,const cf::domain& data) {
  uf::parsed_tree tree{};CHECK(cf::parse_shape(shape,tree));
  CHECK(tree.count==11&&tree.root>=0&&data.sites==3);
  objective answer{};
  for(uint64_t site=0;site<data.sites;++site) {
    uint8_t states[16]{},minimum_root_states{};
    uint64_t minimum_total=none,minimum_inside=none;
    const auto enumerate=[&](auto&& self,unsigned at)->void {
      if(at==tree.count) {
        uint64_t inside{};
        for(unsigned id=0;id<tree.count;++id) {
          const auto& node=tree.nodes[id];
          if(node.leaf<0) {
            inside+=states[id]!=states[unsigned(node.left)];
            inside+=states[id]!=states[unsigned(node.right)];
          }
        }
        const auto root=states[unsigned(tree.root)];
        const auto total=inside+uint64_t(root!=data.reference[site]);
        if(total<minimum_total)minimum_total=total;
        if(inside<minimum_inside) {
          minimum_inside=inside;minimum_root_states=uint8_t(1u<<root);
        } else if(inside==minimum_inside)minimum_root_states|=uint8_t(1u<<root);
        ++answer.assignments;return;
      }
      const int leaf=tree.nodes[at].leaf;CHECK(leaf<6);
      const uint8_t allowed=leaf<0?uint8_t{15}:data.masks[unsigned(leaf)][site];
      for(unsigned state=0;state<4;++state)if(allowed&(1u<<state)) {
        states[at]=uint8_t(state);self(self,at+1);
      }
    };
    enumerate(enumerate,0);
    CHECK(minimum_total!=none&&minimum_inside!=none&&minimum_root_states);
    answer.total+=minimum_total;
    answer.ua+=!(minimum_root_states&(1u<<data.reference[site]));
  }
  return answer;
}

cf::domain observations() {
  cf::domain d{};d.sites=3;d.identity="app362-independent-total-tie-ambiguity";
  for(unsigned site=0;site<3;++site) {
    d.reference[site]=0;
    for(unsigned leaf=0;leaf<6;++leaf)d.masks[leaf][site]=leaf<2?1:leaf<5?2:15;
  }
  return d;
}

void shaped(rs_fold& fold,memory_budget& owner,const char* shape,const cf::domain& data) {
  memory_budget raw{8*mib};graph input{};error e{};rs_fold_metrics report{};
  CHECK(cf::fixture(input,{.memory=&raw},e,shape,data));
  CHECK(fold.initialize(input,{.memory=&owner,.force_hash_collisions=true},{},report,e));
  CHECK(report.prepared&&fold.observations().leaf_count()==6&&fold.observations().site_count()==3);
  CHECK(fold.observations().class_count()==1);
  const auto* pattern=fold.observations().class_info(0);CHECK(pattern&&pattern->weight==3&&pattern->reference==0);
}

void native_whole(const rs_fold& fold,const objective& exact,memory_budget& query) {
  error e{};rs_score_metrics r{};
  CHECK(fold.score({},r,e,&query)&&r.completed&&r.status==rs_status::complete);
  CHECK(r.score==exact.total&&r.ua_score==exact.ua&&r.classes==1&&r.sites==3&&r.logical_leaves==6);
  for(uint64_t leaf=0;leaf<6;++leaf)for(uint64_t site=1;site<=3;++site) {
    uint8_t mask{};CHECK(fold.mask(leaf,site,mask,e));CHECK(mask==(leaf<2?1:leaf<5?2:15));
  }
  CHECK(!query.current()&&!query.scratch_current());
}

void all_ties_and_worse_are_neutral_to_identity() {
  const auto data=observations();
  const auto identity=direct_whole(current_shape,data);
  const auto tied=direct_whole(tied_shape,data);
  const auto worse=direct_whole(worse_shape,data);
  CHECK(identity.total==6&&identity.ua==3);
  CHECK(tied.total==6&&tied.ua==0);
  CHECK(worse.total==9&&worse.ua==3);
  CHECK(identity.assignments==12288&&tied.assignments==12288&&worse.assignments==12288);
  CHECK(tied.total==identity.total&&tied.ua<identity.ua&&worse.total>identity.total);

  memory_budget carrier_owner{16*mib},tied_owner{16*mib},worse_owner{16*mib};
  memory_budget grammar_owner{16*mib},context_owner{16*mib},output_owner{16*mib},query{16*mib};
  {
    rs_fold retained{};
    {
      rs_fold carrier{},neutral{},bad{};
      shaped(carrier,carrier_owner,current_shape,data);
      shaped(neutral,tied_owner,tied_shape,data);
      shaped(bad,worse_owner,worse_shape,data);
      native_whole(carrier,identity,query);native_whole(neutral,tied,query);native_whole(bad,worse,query);
      error e{};const uint64_t selected_bits=31;
      const auto cut=cf::form_for_clade(carrier,selected_bits);CHECK(cut!=none);
      rs_context context{};rs_context_metrics prepared{};
      CHECK(context.initialize(carrier,cut,context_owner,query,{},prepared,e));
      CHECK(prepared.prepared&&prepared.baseline_total==identity.total&&prepared.baseline_ua==identity.ua&&prepared.identity_total==identity.total);
      CHECK(prepared.classes==1&&prepared.sites==3&&prepared.logical_leaves==6&&prepared.part_leaves==5);
      CHECK(context.row_count()==1);const auto* row=context.row(0);CHECK(row&&row->weight==3&&row->reference==0);
      // The outside consists of a free ambiguous leaf and the UA edge. Its
      // exact raw four-state response is0 at A and1 at every other state.
      const uint64_t inside[]{2,1,3,3};
      for(unsigned state=0;state<4;++state) {
        CHECK(row->outside[state]==uint64_t(state!=0));
        CHECK(row->incoming[state]==uint64_t(state!=0));
        CHECK(row->identity_inside[state]==inside[state]);
      }

      const rs_fold* candidates[]{&carrier,&neutral,&bad};
      const objective exact[]{identity,tied,worse};
      for(unsigned i=0;i<3;++i) {
        const auto candidate_cut=cf::form_for_clade(*candidates[i],selected_bits);CHECK(candidate_cut!=none);
        rs_context_score_metrics scored{};
        CHECK(context.score_fixed_candidate(*candidates[i],candidate_cut,query,{},scored,e));
        CHECK(scored.completed&&scored.compatibility.completed&&scored.compatibility.compatible);
        CHECK(scored.contextual_total==exact[i].total&&scored.classes==1&&scored.classes_completed==1);
      }

      for(unsigned order=0;order<2;++order) {
        rs_fold grammar{};rs_union_metrics joined{};
        const auto& first=order?bad:neutral;const auto& second=order?neutral:bad;
        CHECK(grammar.union_from(first,second,{.memory=&grammar_owner,.force_hash_collisions=true},query,{},joined,e));
        rs_partition_ref partition{};rs_slot_ref slot{};rs_slot_view listed{};
        CHECK(grammar.partition_at(grammar.root_form(),0,partition,e)&&grammar.slot_at(partition,0,slot,e)&&grammar.slot_view(slot,listed,e));
        CHECK(listed.alternative_count==2);
        rs_fold winner{};rs_context_joint_metrics result{};rs_joint_limits limits{};
        limits.context_candidate_completion=false;
        CHECK(context.optimize_candidate_slot(grammar,0,0,winner,{.memory=&output_owner},query,limits,result,e));
        CHECK(result.prepared&&result.completed&&result.optimal&&result.verified&&!result.cancelled);
        CHECK(result.candidates==3&&result.listed_alternatives==2&&result.candidates_scored==3&&!result.candidates_rejected);
        CHECK(result.selected_candidate==0&&result.selected_identity&&!result.improved);
        CHECK(result.baseline_total==identity.total&&result.score==identity.total&&result.ua_score==identity.ua);
        CHECK(result.verification.completed&&result.verification.score==identity.total&&result.verification.ua_score==identity.ua);
        CHECK(rs_fold_test::same(carrier,winner));native_whole(winner,identity,query);
        if(order)CHECK(retained.share_from(winner,e));
      }
      CHECK(!grammar_owner.current()&&!query.current()&&!query.scratch_current());
    }
    // This witness must retain the carrier observation owner after every
    // source/context/grammar wrapper has retired. Lower-UA tied donors have no
    // role in its objective or lifetime authority.
    CHECK(retained.usable()&&carrier_owner.current()&&output_owner.current());
    CHECK(!tied_owner.current()&&!worse_owner.current()&&!grammar_owner.current()&&!context_owner.current());
    native_whole(retained,identity,query);
  }
  CHECK(!carrier_owner.current()&&!tied_owner.current()&&!worse_owner.current()&&!grammar_owner.current());
  CHECK(!context_owner.current()&&!output_owner.current()&&!query.current()&&!query.scratch_current());
}
}
int main() {
  all_ties_and_worse_are_neutral_to_identity();
  puts("App362: weighted ambiguous TOTAL ties with different UA and worse donors retain the exact identity; direct whole oracle and four-state context agree; owners drain");
}
