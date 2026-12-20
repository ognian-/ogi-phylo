#include "topology_family_cli.hpp"
#include "topology_family.hpp"
#include "topology_certify_intake.hpp"
#include "topology_certify_verify_internal.hpp"
#include "larch3_certificate_cli.hpp"

#include <errno.h>
#include <fcntl.h>
#include <linux/fs.h>
#include <ogi/c_string_build.hpp>
#include <ogi/io/file_path.hpp>
#include <ogi/io/json_writer.hpp>
#include <ogi/io/owned_temporary_directory.hpp>
#include <ogi/io/prepared_output.hpp>
#include <ogi/io/protobuf_writer.hpp>
#include <ogi/parse_decimal_u64.hpp>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>

namespace matsen::larch3 {
namespace {
namespace io = ogi::io;
using io::byte_sink;
using io::json_writer;
using ogi::string_view;
using namespace matsen::family;
using path = char[4096];
using hash_text = char[65];
constexpr char hex_digits[] = "0123456789abcdef";

constexpr char usage[] =
    "larch3 optimal-topologies --source INPUT.pb --out NEW_DIR\n"
    "larch3 verify-topologies --source INPUT.pb --result DIR\n"
    "larch3 count-topologies --source DAG.pb --out NEW_DIR [--support] [--leaf-identity name|node-id]\n"
    "larch3 verify-count --source DAG.pb --result DIR [--support] [--leaf-identity name|node-id]\n"
    "Limits: --memory-mib 1024 --work 12000000000 --seconds 120 --max-limbs 65536\n"
    "Optimal uses the named observations and a fixed unary reference. It requires 2..63 leaves\n"
    "and at most 16 children per region after forcing, with exhaustive refinement replay.\n"
    "Count preserves the displayed arities. Support columns are hex mask, tree and route numerators.\n"
    "Node IDs require unnamed tips. Repeat the same identity and support flags on replay.\n";

struct options {
  const char *source{}, *out{};
  bool optimal{}, verify{}, node_ids{}, support{};
  uint64_t memory_mib{1024}, work{12'000'000'000}, seconds{120}, max_limbs{65536};
  bool parse(int argc, char** argv) noexcept {
    const string_view cmd{argv[1]};
    optimal = cmd == "optimal-topologies" || cmd == "verify-topologies";
    verify = cmd == "verify-topologies" || cmd == "verify-count";
    bool identity{};
    unsigned seen{};
    for (int i = 2; i < argc; ++i) {
      string_view arg{argv[i]};
      if (arg == "--support" && !optimal && !support) {
        support = true;
        continue;
      }
      if (++i == argc || !*argv[i]) return false;
      const string_view value{argv[i]};
      if (arg == "--source" && !source)
        source = argv[i];
      else if (arg == (verify ? "--result" : "--out") && !out)
        out = argv[i];
      else if (arg == "--leaf-identity" && !optimal && !identity) {
        if (value != "name" && value != "node-id") return false;
        node_ids = value == "node-id";
        identity = true;
      } else {
        const auto numeric = [&](unsigned flag, uint64_t& dst) noexcept {
          if (seen & flag) return false;
          seen |= flag;
          return ogi::parse_decimal_u64(value, dst) && dst && dst != UINT64_MAX;
        };
        if (arg == "--memory-mib") {
          if (!numeric(1, memory_mib)) return false;
        } else if (arg == "--work") {
          if (!numeric(2, work)) return false;
        } else if (arg == "--seconds") {
          if (!numeric(4, seconds)) return false;
        } else if (arg == "--max-limbs") {
          if (!numeric(8, max_limbs)) return false;
        } else
          return false;
      }
    }
    return out && source && memory_mib <= (SIZE_MAX >> 21) && max_limbs <= SIZE_MAX / 4;
  }
};

void format_hash(ogi::sha256_digest hash, hash_text& text) noexcept {
  for (size_t i = 0; i < 32; ++i) {
    text[2 * i] = hex_digits[hash.bytes[i] >> 4];
    text[2 * i + 1] = hex_digits[hash.bytes[i] & 15];
  }
  text[64] = 0;
}

bool join(path& dest, string_view base, const char* suffix, error& err) noexcept {
  const string_view parts[]{base, suffix};
  return bool(ogi::try_build_c_string(dest, sizeof(dest), parts, 2)) ||
         fail(err, errc::overflow, 0, "output path exceeds 4095 bytes");
}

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
  hash_text pin{};
  path destination{}, dir{};
  io::owned_temporary_directory temp{};
  bool published{};

  ~run() {
    if (published || temp.descriptor() < 0) return;
    const char* names[]{"dag.json", "topologies.pb", "support.tsv", "RESULT.json"};
    for (auto file : names) (void)io::remove_child(temp.descriptor(), file);
  }

  bool start() noexcept {
    const auto now = clock_ns();
    uint64_t duration{};
    if (!now || !checked_mul(opts.seconds, 1'000'000'000ULL, duration) ||
        !checked_add(now, duration, work.deadline_ns))
      return fail(err, errc::overflow, 0, "invalid time allowance");
    string_view base{opts.out};
    while (base.size() > 1 && base[base.size() - 1] == '/') base = base.substr(0, base.size() - 1);
    if (!join(destination, base, "", err)) return false;
    if (opts.verify) {
      if (!join(dir, base, "", err)) return false;
    } else {
      struct stat st{};
      if (!join(dir, base, ".tmp.XXXXXX", err) || !::lstat(destination, &st) || errno != ENOENT ||
          temp.create(dir))
        return fail(err, errc::io, 0, "a fresh result path with existing parent is required");
    }
    buffer<uint8_t> raw{memory, true};
    if (!topology_receipt_detail::load_bytes(opts.source, raw, work, err) || !work.take(raw.size()))
      return false;
    ogi::sha256_digest digest{};
    if (!ogi::sha256({raw.data(), raw.size()}, digest))
      return fail(err, errc::overflow, 0, "source hash extent overflows");
    format_hash(digest, pin);
    if (!decode_certificate_graph(raw, memory, work, err) || !work.take(raw.size())) return false;
    const load_options loader{.memory = &memory, .max_native_clade_work = work.limit - work.used};
    if (!load_native({raw.data(), raw.size()}, loader, source, err) ||
        !work.take(source.metrics.native_clade_repair_work))
      return false;
    if (source.metrics.native_clade_groups_repaired || source.metrics.native_clade_edges_reassigned)
      return fail(err, errc::invalid_graph, 0, "source would require a change to its raw child slots");
    if (opts.optimal && (!finalize_graph(source, loader, err) || !validate_semantics(source, loader, err)))
      return false;
    return work.take(0);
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

  bool publish() noexcept {
    if (!work.take(0)) return false;
    if (opts.verify) return true;
    if (::syscall(SYS_renameat2, AT_FDCWD, dir, AT_FDCWD, destination, RENAME_NOREPLACE))
      return fail(err, errc::io, 0, "cannot publish topology result without replacement");
    published = true;
    temp.retain();
    return true;
  }

  bool label(size_t id, buffer<char>& text) noexcept {
    const auto& n = source.nodes[id];
    const auto name = n.sample_count ? source.samples[n.samples_begin] : n.compat_sample;
    if (!work.take(name.size) || !text.resize(name.size, err)) return false;
    for (size_t j = 0; j < name.size; ++j) text[j] = char(source.strings[name.offset + j]);
    if (text.empty() || !io::valid_utf8_string({text.data(), text.size()}))
      return fail(err, errc::invalid_graph, id, "tip name must be nonempty UTF-8");
    return true;
  }

  bool ranks(json_writer& json, const buffer<uint64_t>& leaves) noexcept {
    buffer<char> text{memory, true};
    json.key("mask_order").array();
    for (auto v : leaves) {
      if (!work.take()) return false;
      if (opts.node_ids) {
        const auto id = source.nodes[v].source_id;
        if (id < 0) return fail(err, errc::unsupported, v, "negative positional node ID");
        json.number(uint64_t(id));
      } else {
        if (!label(v, text)) return false;
        json.string({text.data(), text.size()});
      }
    }
    json.end();
    return true;
  }

  static string_view decimal(const family_totals& t, decimal_range n) noexcept {
    return {t.digits.data() + n.begin, n.count};
  }

  bool counts() noexcept {
    family_graph graph{memory};
    if (!intake(source, opts.node_ids, memory, work, graph, err)) return false;
    const auto clades = opts.support ? graph.clades : 0;
    family_totals routes{memory}, shapes{memory};
    {
      family_circuit c{memory};
      if (!compile_counts(graph, false, opts.support, memory, work, c, err) ||
          !evaluate(c, clades, opts.max_limbs, memory, work, routes, err))
        return false;
    }
    family_circuit c{memory};
    if (!compile_counts(graph, true, opts.support, memory, work, c, err) ||
        !evaluate(c, clades, opts.max_limbs, memory, work, shapes, err))
      return false;
    const size_t proper = graph.clades - graph.tips.size() - (graph.tips.size() > 1);
    if (opts.support && !artifact("/support.tsv", [&](byte_sink sink) noexcept {
          size_t rows = 0;
          for (size_t i = 0; i < graph.clades; ++i) {
            if (!work.take()) return false;
            const auto t = shapes.support[i], p = routes.support[i];
            if (!t.count && !p.count) continue;
            if (!t.count || !p.count || !work.take(graph.words) || !work.take(t.count + p.count))
              return false;
            ++rows;
            bool leading = true;
            for (size_t k = graph.words; k; --k) {
              const auto word = graph.masks[i * graph.words + k - 1];
              if (leading && !word) continue;
              char text[16];
              for (size_t j = 0; j < 16; ++j) text[15 - j] = hex_digits[(word >> (4 * j)) & 15];
              size_t pos = 0;
              if (leading)
                while (pos < 15 && text[pos] == '0') ++pos;
              if (!sink.write({text + pos, 16 - pos})) return false;
              leading = false;
            }
            if (leading || !sink.write("\t") || !sink.write(decimal(shapes, t)) || !sink.write("\t") ||
                !sink.write(decimal(routes, p)) || !sink.write("\n"))
              return false;
          }
          return rows == proper && sink.flush();
        }))
      return false;

    return artifact("/RESULT.json", [&](byte_sink sink) noexcept {
      json_writer j{sink};
      j.object()
          .field("schema", "larch3.distinct-topologies.v1")
          .field("complete", true)
          .field("source_sha256", pin)
          .field("leaf_identity", opts.node_ids ? "node-id" : "name")
          .field("scope", "input_rooted_unordered_displayed_arities")
          .field("leaves", graph.tips.size())
          .field("nodes", graph.nodes.size())
          .field("edges", graph.children.size())
          .field("distinct_topologies", decimal(shapes, shapes.root))
          .field("routes", decimal(routes, routes.root))
          .field("proper_clades", proper)
          .field("support", opts.support)
          .field("states", c.states)
          .field("products", c.products)
          .field("max_prefix", c.max_prefix)
          .field("max_partition_nodes", c.max_partition_nodes)
          .field("gates", c.gates.size());
      return ranks(j, graph.tips) && j.end().finish_line();
    });
  }

  // Export one physical production per child pair. Expanding each child's
  // alternatives independently is safe only AFTER choosing this production.
  // This is a topology-only protobuf with names and no sequence payloads.
  bool projection(byte_sink sink, const family_dag& dag, const buffer<uint64_t>& tips) noexcept {
    namespace pb = ogi::io::protobuf;
    auto word = [&](uint64_t x) noexcept {
      char text[10];
      size_t n = 0;
      if (!pb::write_varint(x, [&](uint8_t b) noexcept {
            text[n++] = char(b);
            return true;
          }))
        return false;
      return sink.write({text, n});
    };
    const size_t ua = tips.size() + dag.choices.size();
    size_t edge = 0;
    auto slot = [&](size_t parent, size_t side, size_t child) noexcept {
      const auto& node = dag.nodes[child];
      const size_t first = node.count ? tips.size() + node.begin : child;
      const size_t end = first + (node.count ? node.count : 1);
      for (size_t c = first; c < end; ++c, ++edge) {
        const auto size = 5 + pb::varint_size(edge) + pb::varint_size(parent) + pb::varint_size(c);
        if (!work.take(size) || !word(10) || !word(size) || !word(8) || !word(edge) || !word(16) ||
            !word(parent) || !word(24) || !word(side) || !word(32) || !word(c))
          return false;
      }
      return true;
    };
    if (!slot(ua, 0, dag.nodes.size() - 1)) return false;
    for (size_t i = 0; i < dag.choices.size(); ++i) {
      auto pair = dag.choices[i];
      if (!slot(tips.size() + i, 0, pair.left) || !slot(tips.size() + i, 1, pair.right)) return false;
    }
    buffer<char> text{memory, true};
    for (size_t v = 0; v <= ua; ++v) {
      if (!work.take()) return false;
      auto size = 1 + pb::varint_size(v);
      if (v < tips.size()) {
        if (!label(tips[v], text)) return false;
        size += 1 + pb::varint_size(text.size()) + text.size();
      }
      if (!word(18) || !word(size) || !word(8) || !word(v)) return false;
      if (v < tips.size() && (!word(18) || !word(text.size()) || !sink.write({text.data(), text.size()})))
        return false;
    }
    return sink.flush();
  }

  bool optimal() noexcept {
    buffer<uint64_t> tips{memory, true};
    buffer<topology_bound_column> columns{memory, true};
    buffer<topology_bound_deviation> entries{memory, true};
    uint64_t deviations{};
    topology_bound_report basis{};
    if (!topology_intake::collect_leaves(source, false, tips, work, err)) return false;
    if (tips.size() < 2 || tips.size() > 63)
      return fail(err, errc::unsupported, tips.size(), "optimal-topologies needs 2 to 63 named tips");
    if (!topology_intake::check_routes(source, memory, work, nullptr, nullptr, err) ||
        !topology_intake::census(source, tips, columns, deviations, memory, work, basis, err) ||
        !topology_intake::gather_columns(source, tips, columns, deviations, memory, entries, work, err))
      return false;
    const topology_bound_input input{columns.data(), columns.size(), tips.size()};
    uint64_t upper{}, examined{}, winners{};
    buffer<forced_clade> required{memory};
    family_dag dag{memory};
    if (!insertion_upper(input, memory, work, upper, err) ||
        !force(input, upper, memory, work, required, err) ||
        !admit_replay(tips.size(), required, work, err) || !chart(input, required, memory, work, dag, err) ||
        !family::replay(input, required, dag, memory, work, examined, winners, err))
      return false;
    // The independently scored winners witness feasibility, including when
    // the initial insertion bound was loose.
    if (dag.score > upper || dag.nodes.size() <= tips.size())
      return fail(err, errc::invalid_graph, 0, "optimal family missed a feasible upper bound");
    family_circuit c{memory};
    buffer<size_t> ids{memory, true};
    if (!work.take(dag.nodes.size()) || !ids.resize(dag.nodes.size(), err)) return false;
    for (size_t i = tips.size(); i < ids.size(); ++i) {
      const auto& node = dag.nodes[i];
      for (size_t j = 0; j < node.count; ++j) {
        if (!work.take()) return false;
        auto pair = dag.choices[node.begin + j];
        size_t product{};
        if (!c.append(ids[pair.left], ids[pair.right], true, product, err)) return false;
        if (j == 0)
          ids[i] = product;
        else if (!c.append(ids[i], product, false, ids[i], err))
          return false;
      }
    }
    c.root = ids[ids.size() - 1];
    family_totals totals{memory};
    if (!evaluate(c, 0, opts.max_limbs, memory, work, totals, err)) return false;
    const auto count = decimal(totals, totals.root);
    uint64_t checked{};
    if (!ogi::parse_decimal_u64(count, checked) || checked != winners)
      return fail(err, errc::invalid_graph, 0, "exact topology count disagrees with exhaustive verification");
    hash_text reference{}, observations{};
    format_hash(basis.reference_sha256, reference);
    format_hash(basis.observations_sha256, observations);
    auto common = [&](json_writer& j) noexcept {
      j.field("complete", true)
          .field("source_sha256", pin)
          .field("reference_sha256", reference)
          .field("observations_sha256", observations)
          .field("scope", "named_rooted_binary")
          .field("scoring", "unit_free_internal_fixed_reference_ua")
          .field("minimum_changes", dag.score)
          .field("represented_trees", count);
    };
    if (!artifact("/dag.json",
                  [&](byte_sink sink) noexcept {
                    json_writer j{sink};
                    j.object().field("schema", "larch3.optimal-dag.v1");
                    common(j);
                    if (!ranks(j, tips)) return false;
                    j.key("nodes").array();
                    buffer<char> text{memory, true};
                    for (size_t v = 0; v < dag.nodes.size(); ++v) {
                      if (!work.take()) return false;
                      j.object();
                      if (v < tips.size()) {
                        if (!label(tips[v], text)) return false;
                        j.field("taxon", string_view{text.data(), text.size()});
                      } else {
                        const auto& node = dag.nodes[v];
                        j.key("choices").array();
                        if (!work.take(node.count)) return false;
                        for (size_t i = 0; i < node.count; ++i) {
                          const auto pair = dag.choices[node.begin + i];
                          j.array().number(pair.left).number(pair.right).end();
                        }
                        j.end();
                      }
                      j.end();
                    }
                    return j.end().field("root", dag.nodes.size() - 1).end().finish_line();
                  }) ||
        !artifact("/topologies.pb", [&](byte_sink sink) noexcept { return projection(sink, dag, tips); }))
      return false;

    return artifact("/RESULT.json", [&](byte_sink sink) noexcept {
      json_writer j{sink};
      j.object().field("schema", "larch3.optimal-topologies.v1");
      common(j);
      j.field("leaves", tips.size())
          .field("sites", columns.size())
          .field("insertion_upper", upper)
          .field("forced_clades", required.size())
          .field("max_arity", dag.max_arity)
          .field("profiles", dag.profiles)
          .field("joins", dag.joins)
          .field("nodes", dag.nodes.size())
          .field("child_pairs", dag.choices.size())
          .field("examined", examined)
          .field("replay", "all_refinements_sankoff")
          .key("exclusions")
          .array();
      for (auto r : required) {
        j.object()
            .field("mask", r.mask)
            .field("site", r.site)
            .field("weight", r.weight)
            .field("round", r.round)
            .field("omission_floor", r.omission)
            .end();
      }
      return j.end().end().finish_line();
    });
  }
};
}  // namespace

int topology_family_cli(int argc, char** argv, byte_sink output, byte_sink diagnostics) noexcept {
  if (argc == 3 && string_view{argv[2]} == "--help") return output.write(usage) && output.flush() ? 0 : 2;
  options opts{};
  if (argc < 2 || !opts.parse(argc, argv)) {
    (void)diagnostics.write(usage);
    return 2;
  }
  run job{opts};
  const auto started = clock_ns();
  const bool complete = job.start() && (opts.optimal ? job.optimal() : job.counts()) && job.publish();
  const bool limited = job.work.stop != topology_bound_stop::none || job.err.code == errc::resource_limit;
  json_writer j{complete ? output : diagnostics};
  j.object()
      .field("complete", complete)
      .field("operation", argv[1])
      .field("work", job.work.used)
      .field("peak_bytes", job.memory.peak())
      .field("elapsed_ns", clock_ns() - started);
  if (!complete) {
    const auto stop = job.work.stop;
    const auto message = stop == topology_bound_stop::work_limit ? "work limit reached"
                         : stop == topology_bound_stop::deadline ? "time limit reached"
                         : job.err.message && *job.err.message   ? job.err.message
                                                                 : "topology calculation incomplete";
    j.field("error", message).field("offset", job.err.offset);
  }
  if (!j.end().finish_line()) return 2;
  return complete ? 0 : limited ? 3 : 2;
}

}  // namespace matsen::larch3
