#include <ogi_phylo/sampling_export.hpp>
#include <ogi_phylo/sampling_view.hpp>
#include <ogi/io/prepared_output.hpp>
#include "sampling_output_path_internal.hpp"

#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>

namespace ogi_phylo {
namespace {
struct export_observation {
  sample_export_metrics& metrics;
  uint64_t started{clock_ns()};
  ~export_observation() { metrics.total_ns = clock_ns() - started; }
};
struct map_observation {
  memory_budget& memory;
  map_save_metrics& metrics;
  uint64_t started{clock_ns()}, allocations{memory.allocation_count()}, copies{memory.tracked_copy_bytes()};
  ~map_observation() {
    metrics.allocations = memory.allocation_count() - allocations;
    metrics.tracked_copy_bytes = memory.tracked_copy_bytes() - copies;
    metrics.total_ns = clock_ns() - started;
  }
};
class map_writer {
  buffer<uint8_t> bytes_;
  ogi::io::prepared_output sink_{};
  memory_budget& memory_;
  map_save_metrics& metrics_;
  error& err_;
  void synchronize() noexcept {
    const auto& actual = sink_.metrics();
    metrics_.encoded_bytes = actual.accepted_bytes;
    metrics_.bytes_written = actual.bytes_written;
    metrics_.write_calls = actual.write_calls;
  }
 public:
  map_writer(memory_budget& memory, map_save_metrics& metrics, error& err) noexcept
    : bytes_{memory, true}, memory_{memory}, metrics_{metrics}, err_{err} {}
  ~map_writer() { if(sink_.owns_descriptor())(void)sink_.cancel();synchronize(); }
  bool open(const char* path) noexcept {
    const auto before = memory_.current();
    if (!bytes_.resize(65536, err_)) return false;
    metrics_.buffer_bytes = bytes_.size();
    metrics_.scratch_charge_bytes = memory_.current() - before;
    if (sink_.open_exclusive(path)) return fail(err_, errc::io, 0, "cannot exclusively create sampling provenance map");
    return !sink_.bind_buffer({bytes_.data(), bytes_.size()}) ||
      fail(err_, errc::invalid_graph, 0, "sampling provenance map buffer could not bind");
  }
  bool flush() noexcept {
    const auto problem = sink_.flush();
    synchronize();
    return !problem || fail(err_, errc::io, 0, "sampling provenance map write failed");
  }
  bool byte(uint8_t value) noexcept {
    return !sink_.byte(value) || fail(err_, errc::io, 0, "sampling provenance map write failed");
  }
  bool integer(uint64_t value) noexcept {
    for (unsigned shift = 0; shift < 64; shift += 8)
      if (!byte(uint8_t(value >> shift))) return false;
    return true;
  }
  bool finish() noexcept {
    const auto problem=sink_.finish();synchronize();
    return !problem||fail(err_,errc::io,0,
      sink_.error_operation()==ogi::io::prepared_output_operation::close?
        "sampling provenance map close failed":"sampling provenance map write failed");
  }
};
}  // namespace

bool save_provenance_map(const sampling_job& job, uint64_t seed, const char* path,
                         bool direct, map_save_metrics& metrics, error& err) noexcept {
  metrics = {};
  if (!job.options.memory || !path)
    return fail(err, errc::invalid_graph, job.id, "sampling map needs a path and private budget");
  map_observation observation{*job.options.memory, metrics};
  if ((direct && (!job.view || !job.view->usable())) || (!direct && !job.output))
    return fail(err, errc::invalid_graph, job.id, "sampling map needs a verified output");
  map_writer out{*job.options.memory, metrics, err};
  if (!out.open(path)) return false;
  const uint8_t magic[] = {'O', 'G', 'I', 'S', 'M', 'A', 'P', '1'};
  for (auto ch : magic) if (!out.byte(ch)) return false;
  const auto nodes = direct ? job.view->node_count() : job.output->nodes.size();
  const auto edges = direct ? job.view->edge_count() : job.output->edges.size();
  if (!out.integer(seed) || !out.integer(job.id) || !out.integer(nodes) || !out.integer(edges)) return false;
  for (uint64_t i = 0; i < nodes; ++i) {
    if (!direct && job.output->nodes[i].source_id < 0)
      return fail(err, errc::invalid_graph, i, "negative sampling node provenance");
    if (!out.integer(direct ? job.view->source_node_id(i) : uint64_t(job.output->nodes[i].source_id))) return false;
  }
  for (uint64_t i = 0; i < edges; ++i) {
    if (!direct && job.output->edges[i].source_id < 0)
      return fail(err, errc::invalid_graph, i, "negative sampling edge provenance");
    if (!out.integer(direct ? job.view->source_edge_id(i) : uint64_t(job.output->edges[i].source_id))) return false;
  }
  return out.finish();
}

bool save_sample_pair(const sampling_job& job, uint64_t seed, const char* prefix,
                      error& err, sample_export_metrics& metrics) noexcept {
  metrics = {};
  if (!prefix) return true;
  export_observation observation{metrics};
  if (!job.options.memory)
    return fail(err, errc::invalid_graph, job.id, "sampling export needs a private budget");
  const auto length = strlen(prefix);
  if (length > __SIZE_MAX__ - 96)
    return fail(err, errc::overflow, 0, "sampling output path overflow");
  buffer<char> path{*job.options.memory, true};
  if (!path.resize(length + 96, err)) return false;
  const auto digits=sampling_output_path_detail::format_sample_id(job.id);
  if(!sampling_output_path_detail::build_sample_path(path.data(),path.size(),prefix,length,digits,{".pb",3}))
    return fail(err,errc::overflow,0,"sampling output path overflow");
  const bool direct = job.mode == sampling_output_mode::source_view;
  if (direct) {
    if (!job.view) return fail(err, errc::invalid_graph, job.id, "native export needs a source view");
    if (!save_native(*job.view, path.data(), *job.options.memory, err, metrics.native)) return false;
  } else {
    if (!job.output) return fail(err, errc::invalid_graph, job.id, "native export needs an owned graph");
    if (!save_native(*job.output, path.data(), *job.options.memory, err, metrics.native)) return false;
  }
  metrics.native_complete = true;
  if(!sampling_output_path_detail::build_sample_path(path.data(),path.size(),prefix,length,digits,{".map",4}))
    return fail(err,errc::overflow,0,"sampling provenance path overflow");
  if (!save_provenance_map(job, seed, path.data(), direct, metrics.map, err)) return false;
  metrics.map_complete = true; return true;
}
}  // namespace ogi_phylo
