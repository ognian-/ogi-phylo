// Deliberately independent hosted reference. No ogi-phylo decoder/model is
// included here; this executable runs the existing larch2 loaders unchanged.
#include <larch/load_parsimony.hpp>
#include <larch/load_proto_dag.hpp>

#include <cstdio>
#include <cstring>
#include <fstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <sys/resource.h>
#include <time.h>
#include <variant>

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
    const char* input = nullptr;
    const char* reference = nullptr;
    bool emit_dump = false;
    for (int i = 1; i < argc; ++i) {
      if (!std::strcmp(argv[i], "--format") && i + 1 < argc) format = argv[++i];
      else if (!std::strcmp(argv[i], "--reference") && i + 1 < argc) reference = argv[++i];
      else if (!std::strcmp(argv[i], "--dump")) emit_dump = true;
      else if (!input && argv[i][0] != '-') input = argv[i];
      else throw std::runtime_error("usage: ogi_phylo_larch2_reference --format native|usher [--reference FASTA] [--dump] INPUT");
    }
    if (!format || !input) throw std::runtime_error("--format and INPUT are required");
    const double start = seconds();
    larch::phylo_dag dag;
    if (!std::strcmp(format, "native")) dag = larch::load_proto_dag(input);
    else if (!std::strcmp(format, "usher")) {
      if (!reference) throw std::runtime_error("UShER reference requires --reference FASTA");
      dag = larch::load_parsimony_tree(input, reference_sequence(reference));
    } else throw std::runtime_error("unknown input format");
    const double elapsed = seconds() - start;
    rusage usage{};
    if (::getrusage(RUSAGE_SELF, &usage)) throw std::runtime_error("getrusage failed");
    FILE* report = emit_dump ? stderr : stdout;
    std::fprintf(report, "load_seconds\t%.9f\npeak_rss_kib\t%ld\nnodes\t%zu\nedges\t%zu\n",
                 elapsed, usage.ru_maxrss, dag.node_count(), dag.edge_count());
    if (emit_dump) dump(dag);
    if (std::ferror(stdout)) throw std::runtime_error("output write failed");
    return 0;
  } catch (const std::exception& failure) {
    std::fprintf(stderr, "larch2 reference: %s\n", failure.what());
    return 1;
  }
}
