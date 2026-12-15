#pragma once

#include "larch3_plateau_exchange.hpp"
#include "larch3_plateau_pairs.hpp"

namespace matsen::larch3::root_detail {
using plateau_detail::none;
using plateau_detail::row_span;

struct limits : plateau::exchange_limits {
  uint64_t degree{2}, contacts{4}, trials{512}, combinations{1'000'000};
  uint64_t improve_on{none}; // Shared mode skips publication of ineligible candidates.
};

struct result : plateau::exchange_result {
  uint64_t partitions{}, roots{}, marks{}, baseline{none}, baseline_row{none};
  uint64_t actions{}, combinations{}, forecasts{}, priced{}, rejected{}, winner{none}, exact_row{none};
  uint64_t grammar_work{}, chart_work{}, discovery_work{}, repair_work{};
  bool truncated{};
};

struct alternative { uint64_t child{}, mark{none}; };
struct partition {
  row_span slots{}, replies{};
  uint64_t rank{none}; // Terminal rank in leaves, none for internal partitions.
};
struct response {
  uint64_t node{}, cost{};
  row_span masks{}, children{}; // Original sorted one-based masks, child response IDs.
  uint64_t marks[2]{none, none}; // Ascending, padded by none.
  uint64_t total{none}; // UA-inclusive at roots only.
};
struct patch { uint64_t parent{}, slot{}, replacement{}; }; // Local slot, new response ID.
struct proposal {
  uint64_t baseline{}, forecast{}, count{}, marks[4]{none,none,none,none};
  row_span patches{};
  uint64_t total{none}, ua{none};
  bool nested{};
};

struct problem {
  const plateau_detail::tree& source;
  const buffer<uint64_t>& leaves; // Bytewise terminal rank to literal ID.
  const limits& cap;
  result& stats;
  memory_budget& memory;
  plateau_detail::meter& work;
  error& err{work.problem};
  // Canonical D1 internal partition ranks first. Then leaves by terminal rank.
  buffer<partition> nodes{memory,true};
  buffer<row_span> slots{memory,true}; // Each slot spans alternatives.
  buffer<alternative> alternatives{memory,true};
  buffer<uint64_t> order{memory,true}, roots{memory,true}; // Bottom up, root partition IDs.
  buffer<response> rows{memory,true};
  buffer<plateau_detail::mask_entry> masks{memory,true};
  buffer<uint64_t> children{memory,true};
  buffer<patch> patches{memory,true};
  buffer<proposal> offers{memory,true};
  bool stop(const char* reason) noexcept {
    work.stop = reason;
    return fail(err, errc::resource_limit, work.spent, reason);
  }
  bool invalid(const char* reason) noexcept {
    return fail(err, errc::invalid_graph, work.spent, reason);
  }
};

struct join_table {
  struct support {
    int32_t margin[4][4]{};
    uint32_t count[4]{}, seen{};
    uint16_t possibilities{};
    uint8_t forced{};
    bool active{};
  };
  problem& p;
  buffer<support> votes{p.memory,true};
  buffer<int32_t> touched{p.memory,true};
  bool init() noexcept;
  bool touch(int32_t site, size_t degree) noexcept;
  bool join(const buffer<uint64_t>& children, buffer<plateau_detail::mask_entry>& out,
            uint64_t& cost) noexcept;
};

// Inputs and their leaf ranks have been checked against the first literal.
bool grammar(problem&, const graph* const*, const buffer<uint64_t>* const*, size_t count) noexcept;
// Fill rows, children, masks, node.replies, root row.total and baseline[_row].
bool chart(problem&) noexcept;
// Build the bounded ranked list of strict supports and patch recipes.
bool discover(problem&) noexcept;
// Price offers, record a winning offer, an exact marked row or the baseline.
// Emit layouts[0] as the root, stats.total and stats.ua as its exact price.
bool repair(problem&, buffer<plateau_detail::layout_node>& layouts, buffer<uint64_t>& links) noexcept;

// Frozen tree first, then up to seven optional TREE/DAG inputs. Only the
// returned verified witness is publishable. No claim is made on other trees.
inline constexpr size_t input_limit = 8;
bool solve(const char* const* paths, size_t count, const char* output, const char* trace,
           const limits&, result&, error&) noexcept;
} // namespace matsen::larch3::root_detail
