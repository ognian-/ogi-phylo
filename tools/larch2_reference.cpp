// Deliberately independent hosted reference. No ogi-phylo decoder/model is
// included here; this executable runs the existing larch2 loaders unchanged.
#include <larch/load_parsimony.hpp>
#include <larch/load_proto_dag.hpp>
#include <larch/merge.hpp>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <sys/resource.h>
#include <time.h>
#include <unordered_set>
#include <variant>
#include <vector>

namespace {
double seconds() {
  timespec value{};
  if (::clock_gettime(CLOCK_MONOTONIC, &value)) throw std::runtime_error("clock_gettime failed");
  return static_cast<double>(value.tv_sec) + static_cast<double>(value.tv_nsec) * 1e-9;
}

void hex(std::string_view value) {
  constexpr char digits[] = "0123456789abcdef";
  for (unsigned char byte : value) {
    std::putchar(digits[byte >> 4]);
    std::putchar(digits[byte & 15]);
  }
}

std::string reference_sequence(const char* path) {
  std::ifstream input(path);
  if (!input) throw std::runtime_error("cannot open reference sequence");
  std::string result, line;
  bool seen_header = false;
  while (std::getline(input, line)) {
    if (!line.empty() && line[0] == '>') {
      if (seen_header) throw std::runtime_error("reference must contain one FASTA sequence");
      seen_header = true;
      continue;
    }
    for (char c : line)
      if (c != ' ' && c != '\t' && c != '\r' && c != '\n') result.push_back(c);
  }
  if (input.bad()) throw std::runtime_error("reference read failed");
  return result;
}

void dump(larch::phylo_dag& dag) {
  auto ua = dag.get_root_as<larch::node_kind::ua>();
  std::printf("R\t");
  hex(ua.reference_sequence());
  std::putchar('\n');
  for (auto variant : dag.get_all_nodes()) {
    std::visit([](auto node) {
      std::printf("N\t%zu\t", node.index());
      if constexpr (requires { node.reference_sequence(); }) std::printf("ua\t\t");
      else {
        if constexpr (requires { node.sample_id(); }) {
          std::printf("leaf\t"); hex(node.sample_id()); std::putchar('\t');
        } else std::printf("inner\t\t");
        bool first = true;
        for (const auto& [position, base] : node.cg()) {
          if (!first) std::putchar(',');
          first = false;
          std::printf("%zu:%u", position, static_cast<unsigned>(base.raw()));
        }
      }
      std::putchar('\n');
    }, variant);
  }
  for (auto variant : dag.get_all_edges()) {
    std::visit([](auto edge) {
      size_t parent = std::visit([](auto node) { return node.index(); }, edge.get_parent());
      size_t child = std::visit([](auto node) { return node.index(); }, edge.get_child());
      uint32_t bits;
      float weight = edge.edge_weight();
      std::memcpy(&bits, &weight, sizeof(bits));
      std::printf("E\t%zu\t%zu\t%zu\t%08x\t", parent, edge.clade_index(), child, bits);
      bool first = true;
      for (const auto& [position, bases] : edge.mutations()) {
        if (!first) std::putchar(',');
        first = false;
        std::printf("%zu:%u:%u", position, static_cast<unsigned>(bases.first.raw()),
                    static_cast<unsigned>(bases.second.raw()));
      }
      std::putchar('\n');
    }, variant);
  }
}
}  // namespace

int main(int argc, char** argv) {
  try {
    const char* format = nullptr;
    std::vector<const char*> inputs;
    const char* reference = nullptr;
    bool emit_dump = false;
    bool do_merge = false, snapshot_each = false, allow_different_samples = false;
    for (int i = 1; i < argc; ++i) {
      if (!std::strcmp(argv[i], "--format") && i + 1 < argc) format = argv[++i];
      else if (!std::strcmp(argv[i], "--reference") && i + 1 < argc) reference = argv[++i];
      else if (!std::strcmp(argv[i], "--dump")) emit_dump = true;
      else if (!std::strcmp(argv[i], "--merge")) do_merge = true;
      else if (!std::strcmp(argv[i], "--snapshot-each")) snapshot_each = true;
      else if (!std::strcmp(argv[i], "--allow-incompatible-sample-universes")) allow_different_samples = true;
      else if (argv[i][0] != '-') inputs.push_back(argv[i]);
      else throw std::runtime_error("usage: ogi_phylo_larch2_reference --format native|usher [--reference FASTA] [--merge] [--snapshot-each] [--dump] INPUT...");
    }
    if (!format || inputs.empty()) throw std::runtime_error("--format and INPUT are required");
    if (!do_merge && (inputs.size() != 1 || snapshot_each)) throw std::runtime_error("multiple inputs and --snapshot-each require --merge");
    const double start = seconds();
    double load_elapsed = 0, merge_elapsed = 0, snapshot_elapsed = 0;
    std::string external_reference;
    if (!std::strcmp(format, "usher")) {
      if (!reference) throw std::runtime_error("UShER reference requires --reference FASTA");
      external_reference = reference_sequence(reference);
    } else if (std::strcmp(format, "native")) throw std::runtime_error("unknown input format");
    load_elapsed = seconds() - start;  // Include UShER reference-file I/O.
    std::unique_ptr<larch::thread_pool> merge_pool;
    std::unique_ptr<larch::merge> merger;
    larch::phylo_dag single;
    larch::phylo_dag* result = nullptr;
    // These checks define this campaign's compatible-input domain. larch2's
    // actual merger otherwise silently replaces conflicting sample genomes.
    // Keep one owned copy per exact genome, not one inherited CG copy per
    // sample. References into unordered_set nodes survive rehashing and input
    // destruction. Hash collisions are resolved by compact_genome::operator==.
    std::unordered_set<larch::compact_genome> canonical_sample_genomes;
    std::map<std::string, const larch::compact_genome*> sample_genomes;
    std::string merge_reference;
    std::vector<std::string> merge_samples;
    for (const char* input : inputs) {
      const double load_start = seconds();
      auto dag = !std::strcmp(format, "native") ? larch::load_proto_dag(input)
          : larch::load_parsimony_tree(input, external_reference);
      load_elapsed += seconds() - load_start;
      if (!do_merge) { single = std::move(dag); result = &single; break; }
      const double merge_start = seconds();
      auto sequence = std::string{dag.get_root_as<larch::node_kind::ua>().reference_sequence()};
      if (!merger) {
        merge_reference = sequence;
        merge_pool = std::make_unique<larch::thread_pool>(1);
        merger = std::make_unique<larch::merge>(sequence, *merge_pool);
      } else if (sequence != merge_reference) throw std::runtime_error("reference sequences differ");
      std::vector<std::string> samples;
      for (auto variant : dag.get_all_nodes()) {
        std::visit([&](auto node) {
          if constexpr (requires { node.sample_id(); }) {
            samples.emplace_back(node.sample_id());
            auto canonical = canonical_sample_genomes.find(node.cg());
            if (canonical == canonical_sample_genomes.end())
              canonical = canonical_sample_genomes.insert(node.cg()).first;
            auto [entry, inserted] = sample_genomes.emplace(node.sample_id(), &*canonical);
            if (!inserted && *entry->second != *canonical) throw std::runtime_error("conflicting sample genome");
          }
        }, variant);
      }
      std::sort(samples.begin(), samples.end());
      if (merge_samples.empty()) merge_samples = samples;
      else if (!allow_different_samples && samples != merge_samples)
        throw std::runtime_error("complete sample universes differ; fragment/forest merging is unsupported");
      merger->add_dag(std::move(dag));
      (void)merger->result_node_count();  // Drain actual merge work, not only enqueue it.
      merge_elapsed += seconds() - merge_start;
      if (snapshot_each) {
        const double snapshot_start = seconds();
        result = &merger->get_result();
        snapshot_elapsed += seconds() - snapshot_start;
      }
    }
    if (do_merge) {
      const double snapshot_start = seconds();
      result = &merger->get_result();
      snapshot_elapsed += seconds() - snapshot_start;
    }
    const double elapsed = seconds() - start;
    rusage usage{};
    if (::getrusage(RUSAGE_SELF, &usage)) throw std::runtime_error("getrusage failed");
    FILE* report = emit_dump ? stderr : stdout;
    std::fprintf(report, "load_seconds\t%.9f\npeak_rss_kib\t%ld\nnodes\t%zu\nedges\t%zu\n",
                 do_merge ? load_elapsed : elapsed, usage.ru_maxrss, result->node_count(), result->edge_count());
    if (do_merge) std::fprintf(report,
        "merge_seconds\t%.9f\nsnapshot_seconds\t%.9f\ntotal_seconds\t%.9f\ninputs\t%zu\nmerge_workers\t1\n"
        "adapter_unique_sample_genomes\t%zu\nadapter_sample_ids\t%zu\n",
        merge_elapsed, snapshot_elapsed, elapsed, inputs.size(), canonical_sample_genomes.size(), sample_genomes.size());
    if (emit_dump) dump(*result);
    if (std::ferror(stdout)) throw std::runtime_error("output write failed");
    return 0;
  } catch (const std::exception& failure) {
    std::fprintf(stderr, "larch2 reference: %s\n", failure.what());
    return 1;
  }
}
