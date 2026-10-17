// Optional hosted evidence adapter. The scientific source is larch2's actual
// MAT loader; no ogi-phylo decoder/model is included in this executable.
#include <larch/load_parsimony.hpp>
#include <larch/save_proto_dag.hpp>

#include <algorithm>
#include <array>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <sys/resource.h>
#include <time.h>
#include <unistd.h>
#include <variant>
#include <vector>

namespace {
constexpr uint64_t absent = std::numeric_limits<uint64_t>::max();
double seconds() {
  timespec value{};
  if (::clock_gettime(CLOCK_MONOTONIC, &value)) throw std::runtime_error("clock_gettime failed");
  return double(value.tv_sec) + double(value.tv_nsec) * 1e-9;
}
uint64_t number(const char* text) {
  if (!text || !*text) throw std::runtime_error("missing unsigned number");
  uint64_t result{};
  for (; *text; ++text) {
    if (*text < '0' || *text > '9' || result > (absent - uint64_t(*text - '0')) / 10)
      throw std::runtime_error("invalid unsigned number");
    result = result * 10 + uint64_t(*text - '0');
  }
  return result;
}
void exclusive_reserve(const char* path) {
  int descriptor = ::open(path, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
  if (descriptor < 0) throw std::runtime_error(std::string{"cannot exclusively create "} + path + ": " + std::strerror(errno));
  if (::close(descriptor)) throw std::runtime_error("output reservation close failed");
}
std::string reference_sequence(const char* path) {
  std::ifstream file(path, std::ios::binary);
  if (!file) throw std::runtime_error("cannot open raw reference");
  std::string result, line;
  bool header{};
  while (std::getline(file, line)) {
    if (!line.empty() && line.front() == '>') {
      if (header || !result.empty()) throw std::runtime_error("reference must contain one sequence");
      header = true;
      continue;
    }
    for (unsigned char byte : line) {
      if (byte == ' ' || byte == '\t' || byte == '\r') continue;
      if (byte != 'A' && byte != 'C' && byte != 'G' && byte != 'T')
        throw std::runtime_error("converter requires explicit uppercase A/C/G/T reference");
      result.push_back(char(byte));
      if (result.size() > 10'000'000) throw std::runtime_error("reference length cap exceeded");
    }
  }
  if (file.bad() || result.empty()) throw std::runtime_error("empty/failed reference read");
  return result;
}
template<class Variant> size_t index_of(Variant node) {
  return std::visit([](auto value) { return value.index(); }, node);
}
bool is_leaf(larch::phylo_dag::node_variant_type node) {
  return std::visit([](auto value) { return requires { value.sample_id(); }; }, node);
}
std::vector<size_t> descendants(larch::phylo_dag& dag, size_t root) {
  std::vector<size_t> result{root};
  for (size_t i = 0; i < result.size(); ++i)
    std::visit([&](auto node) {
      for (auto variant : node.get_children()) std::visit([&](auto edge) {
        result.push_back(index_of(edge.get_child()));
      }, variant);
    }, dag.get_node(result[i]));
  return result;
}
struct selected_tree {
  larch::phylo_dag dag;
  std::vector<uint64_t> original_nodes;
  std::vector<uint64_t> original_edges;
  uint64_t source_root{absent}, leaves{};
};
selected_tree subtree(larch::phylo_dag& source, size_t maximum_leaves) {
  const auto source_ua = index_of(source.get_root());
  auto order = descendants(source, source_ua);
  if (order.size() != source.node_count()) throw std::runtime_error("MAT is not a complete tree");
  std::vector<uint64_t> counts(source.node_high_mark());
  size_t selected = larch::no_idx;
  for (size_t i = order.size(); i-- > 0;) {
    const auto id = order[i];
    if (is_leaf(source.get_node(id))) counts[id] = 1;
    else std::visit([&](auto node) {
      for (auto variant : node.get_children()) std::visit([&](auto edge) {
        counts[id] += counts[index_of(edge.get_child())];
      }, variant);
    }, source.get_node(id));
    if (id != source_ua && counts[id] >= 2 && counts[id] <= maximum_leaves &&
        (selected == larch::no_idx || counts[id] > counts[selected] ||
         (counts[id] == counts[selected] && id < selected))) selected = id;
  }
  if (selected == larch::no_idx) throw std::runtime_error("no complete multi-leaf source clade fits the requested cap");
  selected_tree result;
  result.source_root = selected;
  result.leaves = counts[selected];
  auto ua = result.dag.append_node<larch::node_kind::ua>();
  ua.reference_sequence() = source.get_root_as<larch::node_kind::ua>().reference_sequence();
  result.dag.set_root(ua);
  result.original_nodes.push_back(absent);
  std::vector<size_t> remap(source.node_high_mark(), larch::no_idx);
  auto included = descendants(source, selected);
  for (auto id : included) std::visit([&](auto node) {
    if constexpr (requires { node.sample_id(); }) {
      auto copy = result.dag.append_node<larch::node_kind::leaf>();
      copy.cg() = node.cg(); copy.sample_id() = node.sample_id(); remap[id] = copy.index();
    } else if constexpr (requires { node.cg(); }) {
      auto copy = result.dag.append_node<larch::node_kind::inner>();
      copy.cg() = node.cg(); remap[id] = copy.index();
    } else throw std::runtime_error("UA inside selected clade");
    result.original_nodes.push_back(id);
  }, source.get_node(id));
  auto anchor = ua.append_child<larch::edge_kind::clade>();
  anchor.clade_index() = 0;
  std::visit([&](auto child) { anchor.set_child(child); }, result.dag.get_node(remap[selected]));
  std::visit([&](auto node) {
    if constexpr (requires { node.cg(); })
      anchor.mutations() = larch::compact_genome::to_edge_mutations(ua.reference_sequence(), {}, node.cg());
    for (auto parent : node.get_parents()) {
      std::visit([&](auto edge) { anchor.edge_weight() = edge.edge_weight(); }, parent);
      break;
    }
  }, source.get_node(selected));
  result.original_edges.push_back(absent);
  for (auto variant : source.get_all_edges()) std::visit([&](auto edge) {
    auto parent = index_of(edge.get_parent()), child = index_of(edge.get_child());
    if (remap[parent] == larch::no_idx || remap[child] == larch::no_idx) return;
    auto copy = result.dag.append_edge<larch::edge_kind::clade>();
    copy.clade_index() = edge.clade_index(); copy.edge_weight() = edge.edge_weight(); copy.mutations() = edge.mutations();
    std::visit([&](auto value) { copy.set_parent(value); }, result.dag.get_node(remap[parent]));
    std::visit([&](auto value) { copy.set_child(value); }, result.dag.get_node(remap[child]));
    result.original_edges.push_back(edge.index());
  }, variant);
  larch::build_clade_offsets(result.dag);
  return result;
}
class inventory_writer {
  FILE* file_{};
  std::array<unsigned char, 65536> buffer_{};
  size_t used_{};
 public:
  explicit inventory_writer(const char* path) : file_{std::fopen(path, "wb")} {
    if (!file_) throw std::runtime_error("cannot open reserved inventory");
  }
  ~inventory_writer() { if (file_) std::fclose(file_); }
  void flush() {
    if (used_ && std::fwrite(buffer_.data(), 1, used_, file_) != used_) throw std::runtime_error("inventory write failed");
    used_ = 0;
  }
  void bytes(const void* data, uint64_t count) {
    auto* input = static_cast<const unsigned char*>(data);
    while (count) {
      auto n = std::min<uint64_t>(count, buffer_.size() - used_);
      std::memcpy(buffer_.data() + used_, input, size_t(n)); used_ += size_t(n); input += n; count -= n;
      if (used_ == buffer_.size()) flush();
    }
  }
  void u32(uint32_t value) {
    unsigned char data[4];
    for (unsigned i = 0; i < 4; ++i) data[i] = static_cast<unsigned char>(value >> (i * 8));
    bytes(data, sizeof(data));
  }
  void u64(uint64_t value) {
    unsigned char data[8];
    for (unsigned i = 0; i < 8; ++i) data[i] = static_cast<unsigned char>(value >> (i * 8));
    bytes(data, sizeof(data));
  }
  void close() {
    flush();
    auto* file = file_; file_ = nullptr;
    if (std::fclose(file)) throw std::runtime_error("inventory close failed");
  }
};
struct inventory_counts { uint64_t leaves{}, genomes{}, mutations{}; };
inventory_counts inventory(larch::phylo_dag& dag, const char* path,
                           const selected_tree* selection) {
  inventory_writer file{path};
  auto ua = dag.get_root_as<larch::node_kind::ua>();
  file.bytes("OGISCI01", 8); file.u64(dag.node_count()); file.u64(dag.edge_count());
  file.u64(ua.reference_sequence().size()); file.bytes(ua.reference_sequence().data(), ua.reference_sequence().size());
  std::vector<uint64_t> native_ids(dag.node_high_mark(), absent);
  native_ids[ua.index()] = 0;
  uint64_t next = 1;
  for (auto node : dag.get_all_nodes()) if (index_of(node) != ua.index()) native_ids[index_of(node)] = next++;
  if (next != dag.node_count()) throw std::runtime_error("node mapping count mismatch");
  inventory_counts counts;
  auto write_node = [&](auto node) {
    const auto id = native_ids[node.index()];
    file.u64(id);
    file.u64(selection ? selection->original_nodes.at(node.index()) : uint64_t(node.index()));
    if constexpr (requires { node.reference_sequence(); }) {
      file.u32(0); file.u64(0); file.u64(0);
    } else {
      if constexpr (requires { node.sample_id(); }) {
        file.u32(2); file.u64(node.sample_id().size()); file.bytes(node.sample_id().data(), node.sample_id().size()); ++counts.leaves;
      } else { file.u32(1); file.u64(0); }
      file.u64(std::distance(node.cg().begin(), node.cg().end()));
      for (const auto& [position, base] : node.cg()) {
        file.u32(uint32_t(position)); file.u32(uint32_t(base.raw())); ++counts.genomes;
      }
    }
  };
  write_node(ua);
  for (auto variant : dag.get_all_nodes()) if (index_of(variant) != ua.index()) std::visit(write_node, variant);
  uint64_t edge_id{};
  for (auto variant : dag.get_all_edges()) std::visit([&](auto edge) {
    file.u64(edge_id++); file.u64(selection ? selection->original_edges.at(edge.index()) : uint64_t(edge.index()));
    file.u64(native_ids[index_of(edge.get_parent())]); file.u64(native_ids[index_of(edge.get_child())]);
    file.u64(edge.clade_index()); uint32_t bits{}; auto weight = edge.edge_weight(); std::memcpy(&bits, &weight, sizeof(bits)); file.u32(bits);
    file.u64(std::distance(edge.mutations().begin(), edge.mutations().end()));
    for (const auto& [position, bases] : edge.mutations()) {
      file.u32(uint32_t(position)); file.u32(uint32_t(bases.first.raw())); file.u32(uint32_t(bases.second.raw())); ++counts.mutations;
    }
  }, variant);
  file.bytes("OGIEND01", 8); file.u64(counts.genomes); file.u64(counts.mutations); file.close();
  return counts;
}
}  // namespace

int main(int argc, char** argv) {
  try {
    const char *input = nullptr, *reference = nullptr, *output = nullptr, *scientific = nullptr;
    uint64_t maximum_leaves{}, address_space = uint64_t{8} << 30;
    for (int i = 1; i < argc; ++i) {
      if (!std::strcmp(argv[i], "--reference") && i + 1 < argc) reference = argv[++i];
      else if (!std::strcmp(argv[i], "--output") && i + 1 < argc) output = argv[++i];
      else if (!std::strcmp(argv[i], "--inventory") && i + 1 < argc) scientific = argv[++i];
      else if (!std::strcmp(argv[i], "--subtree-leaves") && i + 1 < argc) maximum_leaves = number(argv[++i]);
      else if (!std::strcmp(argv[i], "--address-space-bytes") && i + 1 < argc) address_space = number(argv[++i]);
      else if (argv[i][0] != '-' && !input) input = argv[i];
      else throw std::runtime_error("usage: ogi_phylo_convert_reference --reference RAW --output native.pb --inventory source.bin [--subtree-leaves N] [--address-space-bytes N] MAT.pb[.gz]");
    }
    if (!input || !reference || !output || !scientific || (maximum_leaves && maximum_leaves < 2) || !address_space)
      throw std::runtime_error("required paths/caps missing or invalid");
    if (!std::strcmp(output, scientific)) throw std::runtime_error("output and inventory paths must differ");
    if (std::string_view{output}.ends_with(".gz")) throw std::runtime_error("conversion output must be plain native protobuf, not gzip");
    rlimit cap{rlim_t(address_space), rlim_t(address_space)};
    if (::setrlimit(RLIMIT_AS, &cap)) throw std::runtime_error("cannot apply address-space cap");
    exclusive_reserve(output); exclusive_reserve(scientific);
    auto start = seconds(); auto ref = reference_sequence(reference);
    auto source = larch::load_parsimony_tree(input, ref);
    const auto loaded = seconds();
    selected_tree selection;
    larch::phylo_dag* dag = &source;
    if (maximum_leaves) { selection = subtree(source, size_t(maximum_leaves)); dag = &selection.dag; }
    const auto selected = seconds();
    larch::save_proto_dag(*dag, output);
    const auto encoded = seconds();
    const auto counts = inventory(*dag, scientific, maximum_leaves ? &selection : nullptr);
    const auto finished = seconds();
    rusage usage{}; if (::getrusage(RUSAGE_SELF, &usage)) throw std::runtime_error("getrusage failed");
    std::printf("source_nodes\t%zu\nsource_edges\t%zu\nnodes\t%zu\nedges\t%zu\nleaves\t%llu\n"
        "genome_entries\t%llu\nmutations\t%llu\nsubtree_source_root\t%llu\n"
        "load_seconds\t%.9f\nselection_seconds\t%.9f\nencode_seconds\t%.9f\ninventory_seconds\t%.9f\ntotal_seconds\t%.9f\npeak_rss_kib\t%ld\n",
        source.node_count(), source.edge_count(), dag->node_count(), dag->edge_count(),
        static_cast<unsigned long long>(counts.leaves), static_cast<unsigned long long>(counts.genomes),
        static_cast<unsigned long long>(counts.mutations), static_cast<unsigned long long>(selection.source_root),
        loaded-start, selected-loaded, encoded-selected, finished-encoded, finished-start, usage.ru_maxrss);
    return std::ferror(stdout) ? 1 : 0;
  } catch (const std::exception& failure) {
    std::fprintf(stderr, "reference conversion: %s; exclusively created outputs may be incomplete\n", failure.what());
    return 1;
  }
}
