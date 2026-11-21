#pragma once
#include <ogi_phylo/native_enrichment_feedback.hpp>
namespace ogi_phylo::native_context_detail {
struct checkpoint_resources {
 memory_budget& owner;memory_budget& scratch;memory_budget& working;memory_budget& raw;
 dag_fitch_chart& chart;const graph* input{};const memory_budget* extra[3]{};
 bool extend{};uint64_t chart_work_before{};
 const graph* previous{};memory_budget* response_memory{};
 const native_enrichment_response_request* response_request{};uint64_t owner_revision{};
};
bool checkpoint_with_resources(const graph&,uint64_t,graph*,const load_options*,
 native_enrichment_checkpoint_policy,native_enrichment_checkpoint_report&,error&,ogi::stop_token,
 checkpoint_resources*) noexcept;
}
