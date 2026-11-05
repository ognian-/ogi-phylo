#pragma once
#include "rs_spr_internal.hpp"

namespace ogi_phylo {
// Concrete resident state shared only by native execution and its explicit
// wire codec. It owns no meter, error, cancellation or borrowed row view.
struct rs_spr_session::state {
  memory_budget& query;
  rs_fold source;
  rs_spr_limits limits{};
  rs_spr_session_metrics progress{};
  rs_context_detail::fixed_tree whole;
  buffer<uint64_t> index,subtree;
  rs_spr_detail::reuse_state* engine{};
  rs_spr_detail::sweep_rank rank{};
  uint64_t search_begin{};
  explicit state(memory_budget& memory) noexcept:query{memory},whole{memory},index{memory,true},subtree{memory,true}{}
  ~state(){retire_engine();}
  void synchronize() noexcept {
    if(engine){progress.next_source=engine->next;progress.completed_batches=engine->completed_batches;
      progress.neighborhood_complete=engine->complete;}
    progress.sweep.search_work=progress.sweep.work-search_begin;
  }
  void retire_engine() noexcept {
    if(engine){engine->~reuse_state();query.deallocate(engine);engine=nullptr;}
  }
  void retire_tree() noexcept {
    whole.nodes=buffer<rs_context_detail::fixed_node>{query,true};whole.children=buffer<uint64_t>{query,true};
    whole.members=buffer<uint64_t>{query,true};index=buffer<uint64_t>{query,true};subtree=buffer<uint64_t>{query,true};
  }
};
} // namespace ogi_phylo
