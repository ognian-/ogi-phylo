#pragma once

#include <ogi/unique_ptr.hpp>
#include <ogi_phylo/base.hpp>

namespace ogi_phylo {struct graph;}

namespace ogi_phylo::larch3::detail {

enum class staged_graph_observation { before_cleanup, after_graph_cleanup, before_detach };
struct staged_graph_observer {
  void* context{};
  void (*observe)(void*,staged_graph_observation,const memory_budget&) noexcept{};
};
struct staged_graph_pair {graph* value{};memory_budget* budget{};};

// Call-local staging of a graph and the private budget its contents borrow.
// Main and the optional observer context outlive this immovable stage. The
// observer is synchronous/nonfallible and must not mutate or reenter the stage.
class staged_graph_output {
  struct budget_delete {
    memory_budget* main;
    void operator()(memory_budget*) const noexcept;
  };
  struct graph_delete {
    memory_budget* main;
    void operator()(graph*) const noexcept;
  };
  // Keep the graph's budget alive through graph teardown, including fallback
  // member destruction. Both deleters bind the external main provider by value.
  ogi::unique_ptr<memory_budget,budget_delete> budget_;
  ogi::unique_ptr<graph,graph_delete> value_;
  staged_graph_observer observer_;

  void observe(staged_graph_observation) const noexcept;

 public:
  staged_graph_output(memory_budget&,staged_graph_observer) noexcept;
  ~staged_graph_output();
  staged_graph_output(const staged_graph_output&)=delete;
  staged_graph_output& operator=(const staged_graph_output&)=delete;
  staged_graph_output(staged_graph_output&&)=delete;
  staged_graph_output& operator=(staged_graph_output&&)=delete;

  // Exact two requests: private-budget object, then graph object. A failed
  // second request retains the first owner until cleanup; no hidden allocation.
  bool create(uint64_t limit,error&) noexcept;
  graph* value() const noexcept {return value_.get();}
  memory_budget* budget() const noexcept {return budget_.get();}
  // Observe before cleanup, destroy graph, observe current budget, destroy it.
  // Empty cleanup is harmless and invokes no observer.
  void clear() noexcept;
  // Nonfallible paired handoff at a completed consumer publication boundary.
  // An empty or partially created stage transfers nothing and remains owned.
  staged_graph_pair detach() noexcept;
};

} // namespace ogi_phylo::larch3::detail
