#pragma once
#include <ogi_phylo/native_enrichment_round.hpp>
#include "native_context_checked.hpp"
namespace ogi_phylo::native_context_detail {
bool prepare_retained_round_policy(const native_enrichment_round_policy&,native_enrichment_round_policy&,error&) noexcept;
bool retained_round_reservation(const native_enrichment_round_policy&,uint64_t,uint64_t,uint64_t&,error&) noexcept;
bool retained_round_work_bound(const native_enrichment_round_policy&,uint64_t&,error&) noexcept;
bool retained_round_actual_work(const native_enrichment_round_report&,uint64_t&,error&) noexcept;
bool run_retained_enrichment_round(const graph&,const graph&,graph&,const load_options&,graph&,const load_options&,
 native_enrichment_round_policy,native_enrichment_round_report&,error&,ogi::stop_token,checked_context_session* prepared=nullptr) noexcept;
}
