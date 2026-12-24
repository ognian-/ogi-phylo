#pragma once
#include "topology_family.hpp"
#include "topology_family_dual.hpp"
#include "topology_family_slack.hpp"
#include "topology_family_grammar.hpp"
#include "topology_family_plan.hpp"
#include "topology_family_target.hpp"
#include "topology_certify_verify_internal.hpp"
#include <ogi/io/file_path.hpp>
#include <ogi/io/json_writer.hpp>
#include <ogi/io/owned_temporary_directory.hpp>
#include <ogi/io/prepared_output.hpp>
#include <sys/stat.h>

namespace matsen::larch3::family_commands {
namespace io = ogi::io;
using io::byte_sink;
using io::json_writer;
using ogi::string_view;
using namespace matsen::family;
using path = char[4096];
using hash_text = char[65];
constexpr char hex_digits[] = "0123456789abcdef";

struct options {
  const char *source{}, *out{}, *contains{}, *certificate{}, *program{}, *reuse{};
  const char *extend{}, *focus{}, *pair_focus{}, *limited_focus{}, *split_focus{};
  const char *priority{}, *local_focus{};
  const char *partitions{}, *pressure{}, *pressure_arm{}, *pivot_blocks{};
  const char *transfer{}, *sweep{}, *founders{}, *menus{}, *rectangles{}, *rectangle_base{};
  const char* others[7]{};
  size_t unions{}, filters{};
  uint64_t probes{}, release{}, protected_count{}, pairs{}, adaptive{}, probe_work{}, reserve_tests{};
  uint64_t absence_prefix{}, second{}, iterations{1};
  uint64_t tuple_limit{1'000'000};
  int nargs{};
  char** args{};
  bool optimal{}, plan{}, symbolic{}, query{}, verify{}, node_ids{}, support{}, proof{}, conditional{},
      bounded{}, slack{}, tight{}, multiset{}, if_better{}, grammar{}, read_grammar{}, repack{}, target{},
      random_release{}, stars{}, direct{}, decompose{}, factor{}, refactor{}, joint{}, residual{}, frontier{}, partitioned{},
      propagate{}, disjoint{}, resume_boxes{}, continue_boxes{}, early_stop{}, recycle{}, chart_split{},
      responses{}, blocks{}, regions{}, reroot{}, exchange{}, moments{}, suffix{}, locality{},
      interfaces{}, overlaps{}, compact{}, lift{}, cover{}, distinguish{}, exact_marks{}, witnesses{},
      contexts{}, generators{}, reverse_delete{}, directed{}, capacity{}, mixed{}, condition_probes{},
      coarsen{}, spectrum{}, singleton_boxes{}, shared_sides{}, compatible{}, winning{}, lazy_probes{},
      any_probe{}, stream_suffix{}, batch_suffix{}, intersection_sums{}, separators{},
      block_ranges{}, equal_partitions{}, pivot_partitions{}, pressure_census{},
      thresholds{}, single_credit{}, fourth{}, update_menu{};
  bool continuation() const noexcept { return resume_boxes || continue_boxes; }
  uint64_t memory_mib{1024}, work{12'000'000'000}, seconds{120}, max_limbs{65536}, samples{}, seed{1};
  bool parse(int argc, char** argv) noexcept;
};

void format_hash(ogi::sha256_digest hash, hash_text& text) noexcept;
bool join(path& dest, string_view base, const char* suffix, error& err) noexcept;
bool write_uint(byte_sink, uint64_t) noexcept;
bool write_mask(byte_sink, const uint64_t*, size_t words) noexcept;
struct comparison {
  string_view expected;
  static bool consume(void* ptr, string_view actual) noexcept {
    auto& rest = static_cast<comparison*>(ptr)->expected;
    if (actual.size() > rest.size() || rest.substr(0, actual.size()) != actual) return false;
    rest = rest.substr(actual.size());
    return true;
  }
};

struct run {
  const options& opts;
  memory_budget memory{opts.memory_mib << 20};
  topology_bound_meter work{.limit = opts.work};
  error err{};
  graph source{};
  hash_text pin{}, proof_pin{};
  uint64_t receipt_peak{}, certificate_lower{};
  path destination{}, dir{};
  io::owned_temporary_directory temp{};
  bool published{};

  ~run();
  bool start() noexcept;
  bool load(const char*, graph&, hash_text&) noexcept;
  bool publish() noexcept;
  bool label(size_t, buffer<char>&) noexcept;
  bool ranks(json_writer&, const buffer<uint64_t>&) noexcept;
  bool counts() noexcept;
  bool exchange() noexcept;
  bool expansion() noexcept;
  bool rectangles() noexcept;
  bool verify_totals(const family_circuit&, size_t clades, family_totals&) noexcept;
  bool optimal() noexcept;
  bool equal_partitions() noexcept;
  bool block_ranges(topology_bound_input, uint64_t, const buffer<uint64_t>&,
                    const topology_bound_report&, const buffer<forced_clade>&) noexcept;
  bool projection_pressure() noexcept;
  bool pivot_blocks() noexcept;
  bool direct_optimal(topology_bound_input, uint64_t, const buffer<uint64_t>&,
                      const topology_bound_report&, const buffer<forced_clade>&,
                      const dual_report&, const hierarchy_plan&, size_t joint_clades,
                      symbolic_masks forbidden = {}) noexcept;
  bool tight_covers() noexcept;
  bool emit_grammar(const family_grammar&, const buffer<uint64_t>&, const topology_bound_report&,
                    uint64_t score, string_view expected) noexcept;
  bool grammar_query() noexcept;
  bool write_repacking(json_writer&, const hierarchy_plan&) noexcept;
  bool projection(byte_sink, const family_dag&, const buffer<uint64_t>&) noexcept;
  bool reprice(topology_bound_input, uint64_t, const topology_bound_report&, dual_report&,
               buffer<uint64_t>&, slack_rows* = nullptr) noexcept;
  void write_dual(json_writer&, const dual_report&) noexcept;
  bool hierarchy() noexcept;
  bool frontier(topology_bound_input, uint64_t ceiling, const hierarchy_plan&, const plan_prices&,
                const joint_state&, const symbolic_result&, symbolic_masks required,
                symbolic_masks banned, natural left, family_math&) noexcept;
  bool filters(size_t, buffer<uint64_t>&, bool protect = false) noexcept;
  bool query_dag() noexcept;
  bool refinements() noexcept;
  bool dispatch() noexcept;
  bool premise(const char* suffix, buffer<uint8_t>& raw, string_view& text) noexcept;
  template <class Writer>
  bool plan_file(const char* suffix, Writer write, string_view saved = {}) noexcept {
    const auto* name = opts.direct && string_view{suffix} == "/RESULT.json" ? "/plan.json" : suffix;
    if (opts.reuse) {
      buffer<uint8_t> bytes{memory, true};
      if (saved.empty() && !premise(suffix, bytes, saved)) return false;
      comparison cmp{saved};
      if (!write(byte_sink{&cmp, comparison::consume, nullptr}) || !cmp.expected.empty()) {
        if (err.code != errc::none) return false;
        return fail(err, errc::invalid_graph, 0, "saved plan differs from verified premises");
      }
      return artifact(name, [&](byte_sink sink) noexcept {
        return work.take(saved.size()) && (saved.empty() || sink.write(saved)) && sink.flush();
      });
    }
    return artifact(name, write);
  }
  template <class Writer>
  bool artifact(const char* suffix, Writer write) noexcept {
    path file{};
    if (!work.take() || !join(file, dir, suffix, err)) return false;
    if (opts.verify) {
      buffer<uint8_t> saved{memory, true};
      struct stat st{};
      if (::lstat(file, &st) || !S_ISREG(st.st_mode))
        return fail(err, errc::io, 0, "missing result artifact");
      if (st.st_size && !topology_receipt_detail::load_bytes(file, saved, work, err)) return false;
      comparison cmp{{saved.empty() ? "" : reinterpret_cast<const char*>(saved.data()), saved.size()}};
      if (!write(byte_sink{&cmp, comparison::consume, nullptr}) || !cmp.expected.empty()) {
        if (err.code != errc::none) return false;
        return fail(err, errc::invalid_graph, 0, "canonical replay differs from saved result");
      }
    } else {
      uint8_t bytes[32768];
      io::prepared_output stream{};
      if (stream.open_exclusive(file, 0600) || stream.bind_buffer({bytes, sizeof(bytes)}) ||
          !write(io::buffered_writer_sink(stream)) || stream.finish()) {
        if (err.code != errc::none) return false;
        return fail(err, errc::io, 0, "cannot serialize topology result");
      }
    }
    return work.take(0);
  }

  static string_view decimal(const family_totals& t, decimal_range n) noexcept {
    return {t.digits.data() + n.begin, n.count};
  }
};
}  // namespace matsen::larch3::family_commands
