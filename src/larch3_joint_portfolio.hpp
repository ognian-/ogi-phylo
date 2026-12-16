#pragma once

#include <larch3/topology_bound.hpp>

namespace matsen::larch3::portfolio {

// Immutable caller-owned forecast. Values are ranked by [donor][action].
// Dimensions are in [1,64], [1,64], [1,9]. Slot zero is unavailable.
// Scores (including the terminal objective at stages-1) may rise or fall.
struct trajectory {
  uint64_t slot{}, score[9]{};
  // Advisory values, never part of a feedback key or a proof receipt.
  uint64_t proof_utility{}, risk{};
};

struct model {
  size_t actions{}, donors{}, stages{}, match{}; // 0 matches all, otherwise first match scores
  // Positive weights must sum to at most UINT64_MAX. Costs are positive.
  // Lower positive insurance ranks win. Zero opts that action out.
  uint64_t weights[64]{}, costs[64]{}, insurance[64]{};
  trajectory values[64][64]{};
  bool joint{};
};

struct state {
  // used and support are bit sets of purchased actions and surviving
  // donor rows. mass sums survivor weights. best is the minimum observed
  // terminal score when calls>0, including calls with unsupported paths.
  uint64_t used{}, support{}, mass{}, work{}, best{UINT64_MAX};
  // matching counts retained score checkpoints. stalls counts updates
  // requiring recovery (a shorter prefix or a failed slot intersection).
  size_t calls{}, matching{}, stalls{};
  // proof means that some branch supplied a checked lower. insured
  // means that the one optional final purchase was already made.
  bool proof{}, insured{};

  // Private to a single immutable model and its observed branch history.
  const model* owner{};
  uint64_t slots{}, prefixes[9]{}, minima[64]{}, winners[64]{};
};

struct decision {
  size_t action{64}; // 64 means stop
  bool insurance{};
  size_t prefix{};
  bool recovered{};
};

// Scheduling advice. None of these calls checks a graph or grants a score,
// membership, or bound. The controller must verify every purchased branch.
// state.work counts units of successful calls. The meter also debits failures.
// Prepare resets state. Keep model alive and immutable until the last call.
bool prepare(const model&, state&, topology_bound_meter&, error&) noexcept;

// The initial greedy choice minimizes expected terminal score. Later calls
// maximize expected additional savings per estimated cost. With bellman,
// choose the first two actions by expected best score then expected calls.
// The pilot partitions by the match prefix plus slot when available for
// every donor of an action. This two-call calculation is exact under full,
// deterministic feedback. For truncated forecasts the pilot integrates
// over hidden terminal scores, while the actual second decision uses
// the measured incumbent. After two calls continue with the greedy ratio.
// In joint mode, ties favor higher expected proof utility while missing
// a lower bound, then lower expected risk. Both expectations integrate over
// the current support. Remaining ties prefer earlier menu indices.
// Insurance may buy one final unused action
// after positive score gains run out and no purchased branch gave a proof.
bool choose(const model&, state&, bool bellman, bool insure, decision&, topology_bound_meter&,
            error&) noexcept;

// Commit one completed action with independently checked proof availability.
// Match known slots, treating either zero as unavailable. If no donor
// survives, discard the slot restriction. Within that set retain the
// longest common matching score prefix over all completed actions.
// Failed observations leave all posterior masks unchanged.
bool observe(const model&, state&, decision, const trajectory&, bool proof, topology_bound_meter&,
             error&) noexcept;

} // namespace matsen::larch3::portfolio
