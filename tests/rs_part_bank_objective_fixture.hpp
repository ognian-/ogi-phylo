#pragma once

#include "rs_part_bank_continuation_fixture.hpp"

// Independent mathematical objectives and private-record eligibility model.
// Public row metrics are never inputs to this model. The only valid donor
// records below arise from a previous retained fresh full proposal, or from
// the mandatory fresh old-carrier seed when a strict adoption retains it.
namespace rs_part_bank_objective_test {
namespace q=rs_part_bank_continuation_test;
namespace t=rs_sampled_round_test;
namespace l=ogi_phylo::larch3;
using namespace ogi_phylo;
constexpr uint64_t none=t::none,mib=t::mib;
#define OBJECTIVE_CHECK(x) CONTINUE_CHECK(x)
struct record {uint64_t total{},ua{},observation_owner{1};bool valid{};};
struct bank {q::bank language{};record donors[q::max_donors]{};uint64_t observation_owner{1};};
struct round {
  q::round science{};bank before{},after{};bool reused[2]{};uint64_t source[2]{none,none},hits{},fresh{};
};
inline bool whole_equal(const t::literal& a,const t::literal& b) {return t::equal(a,a.root,b,b.root);}
inline bank original() {bank out{};out.language.carrier=q::from_tree(t::three_loci());out.language.anchor=uint64_t{63}<<6;return out;}
inline bank best_input(const t::data& data) {
  const auto initial=original();const auto strict=q::advance(initial.language,data,t::increment);
  OBJECTIVE_CHECK(strict.adopted&&strict.baseline.total==4&&strict.best.total==2);
  auto out=initial;out.language.carrier=strict.winner;return out;
}
inline t::data opposite_data() {
  auto out=t::strict_data();for(unsigned leaf=0;leaf<t::max_leaves;++leaf)out.masks[leaf][0]=1;return out;
}
inline round forecast(const bank& before,const t::data& data,uint64_t seed,bool continued=false) {
  round out{};out.before=out.after=before;out.science=q::advance(before.language,data,seed,continued);
  for(unsigned i=0;i<out.science.proposal_count;++i) {
    const auto& proposal=out.science.proposals[i];
    if(whole_equal(proposal.tree,before.language.carrier)) {
      out.reused[i]=true;out.source[i]=0;
      OBJECTIVE_CHECK(proposal.value.total==out.science.baseline.total&&proposal.value.ua==out.science.baseline.ua);
    }else for(unsigned donor=0;donor<before.language.donor_count;++donor) {
      const auto& candidate=before.donors[donor];
      if(candidate.valid&&candidate.observation_owner==before.observation_owner&&whole_equal(proposal.tree,before.language.donors[donor])) {
        out.reused[i]=true;out.source[i]=donor+1;
        OBJECTIVE_CHECK(proposal.value.total==candidate.total&&proposal.value.ua==candidate.ua);break;
      }
    }
    if(out.reused[i])++out.hits;else ++out.fresh;
  }
  unsigned next=before.language.donor_count;
  for(unsigned i=0;i<out.science.proposal_count;++i)if(out.science.proposals[i].retained) {
    // A whole exact BEFORE source is already in the language, so a retained
    // expansion must be a new fresh whole, never a reused part objective.
    OBJECTIVE_CHECK(!out.reused[i]&&next<q::max_donors);const auto value=out.science.proposals[i].value;
    out.after.donors[next++]={value.total,value.ua,before.observation_owner,true};
  }
  if(out.science.adopted) {
    OBJECTIVE_CHECK(next<q::max_donors);out.after.donors[next++]={out.science.baseline.total,out.science.baseline.ua,before.observation_owner,true};
  }
  out.after.language=out.science.after;OBJECTIVE_CHECK(next==out.after.language.donor_count);return out;
}
inline bank cold(bank before) {for(auto& record:before.donors)record={};return before;}
inline uint64_t mixed_seed(const bank& before,const t::data& data) {
  for(uint64_t seed=0;seed<4096;++seed) {
    const auto first=forecast(before,data,seed),next=forecast(first.after,data,first.science.final_rng_state,true);
    if(first.fresh==2&&first.science.retained==2&&!first.science.adopted&&next.hits==1&&next.fresh==1&&next.science.retained==1)return seed;
  }OBJECTIVE_CHECK(false);return 0;
}
inline void trace(const l::resident_rs_part_bank_round_report& actual,const round& predicted) {
  q::trace(actual,predicted.science);
  OBJECTIVE_CHECK(actual.proposals_objective_reused==predicted.hits&&actual.proposals_fresh_scored==predicted.fresh&&
    actual.proposals_objective_reused+actual.proposals_fresh_scored==actual.proposals_completed&&
    actual.proposal_objective_match_work+actual.proposal_fresh_score_work<=actual.proposal_work&&
    actual.seed_verification.completed&&actual.seed_verification.work&&actual.final_verification.completed&&actual.final_verification.work&&
    actual.optimization.identity_verifications==1&&actual.optimization.final_display.verification.completed);
  uint64_t matched{},fresh{};
  for(unsigned i=0;i<predicted.science.proposal_count;++i) {
    const auto& row=actual.proposals[i];OBJECTIVE_CHECK(row.objective_reused==predicted.reused[i]&&row.objective_source==predicted.source[i]&&
      row.objective_match_work&&row.work>=row.objective_match_work+row.fresh_score_work);
    if(predicted.reused[i])OBJECTIVE_CHECK(!row.fresh_score_work&&row.objective_source<=predicted.before.language.donor_count);
    else OBJECTIVE_CHECK(row.fresh_score_work&&row.objective_source==none);
    matched+=row.objective_match_work;fresh+=row.fresh_score_work;
  }
  OBJECTIVE_CHECK(actual.proposal_objective_match_work==matched&&actual.proposal_fresh_score_work==fresh&&
    actual.work==actual.seed_work+actual.proposal_work+actual.enrichment_work+actual.probe_work+actual.rebase_work+actual.final_work+actual.control_work);
}
} // namespace rs_part_bank_objective_test
