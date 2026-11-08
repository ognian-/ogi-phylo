#include "staged_graph_output.hpp"
#include <ogi_phylo/graph.hpp>

namespace ogi_phylo::larch3::detail {

void staged_graph_output::budget_delete::operator()(memory_budget* value) const noexcept {
  value->~memory_budget();main->deallocate(value);
}
void staged_graph_output::graph_delete::operator()(graph* value) const noexcept {
  value->~graph();main->deallocate(value);
}
staged_graph_output::staged_graph_output(memory_budget& main,staged_graph_observer observer) noexcept
  :budget_{nullptr,budget_delete{&main}},value_{nullptr,graph_delete{&main}},observer_{observer}{}
staged_graph_output::~staged_graph_output(){clear();}

void staged_graph_output::observe(staged_graph_observation phase) const noexcept {
  if(budget_&&observer_.observe)observer_.observe(observer_.context,phase,*budget_);
}
bool staged_graph_output::create(uint64_t limit,error& err) noexcept {
  if(budget_||value_)return fail(err,errc::invalid_graph,0,"private graph output is already initialized");
  auto* main=budget_.get_deleter().main;
  auto* allocation=main->allocate(sizeof(memory_budget),err);if(!allocation)return false;
  budget_.reset(::new(allocation)memory_budget{limit});
  allocation=main->allocate(sizeof(graph),err);if(!allocation)return false;
  value_.reset(::new(allocation)graph{});return true;
}
void staged_graph_output::clear() noexcept {
  observe(staged_graph_observation::before_cleanup);
  value_.reset();
  observe(staged_graph_observation::after_graph_cleanup);
  budget_.reset();
}
staged_graph_pair staged_graph_output::detach() noexcept {
  if(!value_||!budget_)return {};
  observe(staged_graph_observation::before_detach);
  const staged_graph_pair result{value_.release(),budget_.release()};return result;
}

} // namespace ogi_phylo::larch3::detail
