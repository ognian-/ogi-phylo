#include "../native_dag_chart/fixture_graph.hpp"
#include <ogi_phylo/dag_fitch_chart.hpp>
#include <sys/stat.h>

// Public-format adapter only: no outside formula or independent score oracle.
namespace {
using namespace native_chart_test;

constexpr uint64_t input_limit = 64 * mib;
constexpr uint64_t case_limit = 20000;
constexpr dag_fitch_chart_limits chart_limits{
    .max_work = 50000000,
    .max_combinations = 100000,
    .max_states = 100000,
    .max_patterns = 64,
    .max_nodes = max_nodes,
    .max_edges = max_edges};

bool whitespace(int c) {
  return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\v' || c == '\f';
}

struct token_reader {
  FILE* input{};
  uint64_t bytes{}, tokens{}, case_id{};
  char token[64]{};
  size_t length{};
  bool failed{};

  bool refuse(const char* message) {
    if (!failed)
      fprintf(stderr,
              "grammar_native_chart_probe_original: case=%llu byte=%llu token=%llu: %s\n",
              static_cast<unsigned long long>(case_id),
              static_cast<unsigned long long>(bytes),
              static_cast<unsigned long long>(tokens), message);
    failed = true;
    return false;
  }

  int read_byte() {
    if (failed) return EOF;
    const int c = fgetc(input);
    if (c == EOF) {
      if (ferror(input)) refuse("input read failed");
      return EOF;
    }
    if (bytes == input_limit) {
      refuse("input exceeds 64 MiB");
      return EOF;
    }
    ++bytes;
    return c;
  }

  bool next() {
    length = 0;
    int c = read_byte();
    while (c != EOF && whitespace(c)) c = read_byte();
    if (failed) return false;
    if (c == EOF) return refuse("unexpected end of input");
    ++tokens;
    do {
      if (c < 33 || c > 126) return refuse("non-ASCII format byte");
      if (length + 1 >= sizeof token) return refuse("token is too long");
      token[length++] = char(c);
      c = read_byte();
    } while (c != EOF && !whitespace(c));
    token[length] = '\0';
    return !failed;
  }

  bool expect(const char* expected) {
    return next() && (strcmp(token, expected) == 0 || refuse("unexpected format token"));
  }

  bool number(uint64_t& value) {
    if (!next()) return false;
    value = 0;
    for (size_t i = 0; i < length; ++i) {
      if (token[i] < '0' || token[i] > '9') return refuse("expected unsigned decimal integer");
      const uint64_t digit = uint64_t(token[i] - '0');
      if (value > (UINT64_MAX - digit) / 10) return refuse("unsigned integer overflow");
      value = value * 10 + digit;
    }
    return true;
  }

  bool finish() {
    int c = read_byte();
    while (c != EOF && whitespace(c)) c = read_byte();
    if (failed) return false;
    return c == EOF || refuse("extra input after DONE");
  }
};

struct input_case {
  fixture data{};
  char reference[max_sites + 1]{};
  char names[max_nodes][32]{};
  char states[max_nodes][max_sites + 1]{};
  char kinds[max_nodes]{};
};

bool read_dna(token_reader& reader, char* destination, size_t sites) {
  if (!reader.next()) return false;
  if (reader.length != sites) return reader.refuse("DNA length differs from column count");
  for (size_t i = 0; i < sites; ++i)
    if (reader.token[i] != 'A' && reader.token[i] != 'C' &&
        reader.token[i] != 'G' && reader.token[i] != 'T')
      return reader.refuse("DNA must contain only concrete A/C/G/T bases");
  memcpy(destination, reader.token, sites + 1);
  return true;
}

bool read_case(token_reader& reader, uint64_t expected_id, input_case& parsed) {
  reader.case_id = expected_id;
  uint64_t id{}, nodes{}, edges{}, sites{};
  if (!reader.expect("CASE") || !reader.number(id) || !reader.number(nodes) ||
      !reader.number(edges) || !reader.number(sites)) return false;
  if (id != expected_id) return reader.refuse("case IDs must be sequential");
  if (nodes < 2 || nodes > max_nodes || edges < 1 || edges > max_edges ||
      sites < 1 || sites > max_sites) return reader.refuse("case dimensions are outside the bridge domain");

  auto& f = parsed.data;
  f.name = "grammar-native-exactness-input";
  f.reference = parsed.reference;
  f.node_count = size_t(nodes);
  f.edge_count = size_t(edges);
  if (!reader.expect("REF") || !read_dna(reader, parsed.reference, size_t(sites))) return false;

  for (size_t n = 0; n < f.node_count; ++n) {
    if (!reader.expect("NODE") || !reader.number(id)) return false;
    if (id != n) return reader.refuse("node IDs must be sequential");
    if (!reader.next()) return false;
    if (reader.length != 1 ||
        (reader.token[0] != 'U' && reader.token[0] != 'I' && reader.token[0] != 'L'))
      return reader.refuse("invalid node kind");
    const char kind = reader.token[0];
    if ((n == 0) != (kind == 'U')) return reader.refuse("exactly node zero must be reference-UA");
    parsed.kinds[n] = kind;
    if (kind != 'L') {
      if (!reader.expect("-") || !reader.expect("-")) return false;
      // Internal stored genomes equal REF; their objective states remain free.
      f.states[n] = nullptr;
      continue;
    }
    if (!reader.next()) return false;
    if (reader.length < 1 || reader.length > 31) return reader.refuse("leaf name length must be 1..31");
    for (size_t i = 0; i < reader.length; ++i) {
      const char c = reader.token[i];
      if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
            (c >= '0' && c <= '9') || c == '_')) return reader.refuse("invalid ASCII leaf name");
    }
    for (size_t previous = 0; previous < n; ++previous)
      if (parsed.kinds[previous] == 'L' && strcmp(parsed.names[previous], reader.token) == 0)
        return reader.refuse("duplicate leaf name");
    memcpy(parsed.names[n], reader.token, reader.length + 1);
    f.names[n] = parsed.names[n];
    if (!read_dna(reader, parsed.states[n], size_t(sites))) return false;
    f.states[n] = parsed.states[n];
  }

  size_t outgoing[max_nodes]{};
  for (size_t e = 0; e < f.edge_count; ++e) {
    uint64_t parent{}, child{}, group{};
    if (!reader.expect("EDGE") || !reader.number(parent) || !reader.number(child) ||
        !reader.number(group)) return false;
    // All three numbers are checked before indexing or narrowing to an arc.
    if (parent >= nodes || child >= nodes || group >= max_edges)
      return reader.refuse("edge endpoint or group is outside the bridge domain");
    if (child == 0 || parsed.kinds[parent] == 'L')
      return reader.refuse("UA cannot be a child and leaves cannot have outgoing edges");
    for (size_t previous = 0; previous < e; ++previous) {
      const auto old = f.edges[previous];
      if (old.parent == parent && old.child == child && old.clade == group)
        return reader.refuse("duplicate edge triple");
    }
    f.edges[e] = {uint8_t(parent), uint8_t(child), uint8_t(group)};
    ++outgoing[parent];
  }
  for (size_t n = 0; n < f.node_count; ++n)
    if ((parsed.kinds[n] == 'L') != (outgoing[n] == 0))
      return reader.refuse("declared node kind disagrees with actual outdegree");
  return reader.expect("END");
}

struct case_result {
  uint64_t score{}, patterns{};
  bool complete{}, optimal{}, source_unchanged{}, scratch_retired{}, owners_retired{};
};

bool native_refusal(uint64_t id, const char* message, const error* err = nullptr) {
  fprintf(stderr, "grammar_native_chart_probe_original: case=%llu: %s",
          static_cast<unsigned long long>(id), message);
  if (err)
    fprintf(stderr, " error=%u offset=%llu message=%s", unsigned(err->code),
            static_cast<unsigned long long>(err->offset), err->message);
  fputc('\n', stderr);
  return false;
}

bool solve_case(const input_case& parsed, uint64_t id, case_result& result) {
  const auto& f = parsed.data;
  memory_budget source_memory{64 * mib}, owner_memory{64 * mib}, scratch_memory{64 * mib};
  error err{};
  dag_fitch_chart_metrics metrics{};
  bool unchanged{};
  stage = "grammar-native-exactness-ordinary-chart";
  {
    graph source;
    build_fixture(f, source_memory, source, err);
    if (source.root != 0 || source.nodes.size() != f.node_count)
      return native_refusal(id, "finalized source does not preserve the declared root/nodes");
    for (size_t n = 0; n < f.node_count; ++n) {
      const auto expected = parsed.kinds[n] == 'U' ? node_kind::ua :
                            parsed.kinds[n] == 'I' ? node_kind::inner : node_kind::leaf;
      if (source.nodes[n].kind != expected)
        return native_refusal(id, "finalized node kind differs from declared node kind");
    }
    exact_leaf_observations(f, source, err);
    const auto before = fingerprint(source);
    const auto source_bytes = source_memory.current();
    const auto source_allocations = source_memory.allocation_count();
    {
      dag_fitch_chart chart;
      if (!chart.initialize(source, source, owner_memory, scratch_memory, chart_limits, metrics, err))
        return native_refusal(id, "ordinary chart initialization failed", &err);
      if (!metrics.initialized)
        return native_refusal(id, "ordinary chart initialization exhausted a declared cap");
      if (!chart.solve(scratch_memory, metrics, err))
        return native_refusal(id, "ordinary chart solve failed", &err);
      if (!metrics.completed || !metrics.optimal || !metrics.witness_available || metrics.cancelled ||
          metrics.status != dag_fitch_chart_status::optimal || metrics.stop != dag_fitch_chart_stop::none ||
          metrics.objective != dag_fitch_chart_objective::reference_ua)
        return native_refusal(id, "ordinary chart did not complete with an optimal reference-UA witness");
      // BEST_SCORE is the ordinary whole-tree value, including its reference-UA edge.
      // It grants no separate actual-UA receipt, so none is reported here.
      exact_leaf_observations(f, source, err);
      unchanged = fingerprint(source) == before && source_memory.current() == source_bytes &&
                  source_memory.allocation_count() == source_allocations;
      if (!unchanged) return native_refusal(id, "source changed while borrowed by the chart");
      chart.reset();
    }
    if (owner_memory.current() || scratch_memory.current())
      return native_refusal(id, "chart owner or scratch allocations survived chart retirement");
  }
  if (source_memory.current() || owner_memory.current() || scratch_memory.current())
    return native_refusal(id, "provider allocations survived owner retirement");
  result = {metrics.best_score, metrics.patterns, true, true, unchanged, true, true};
  return true;
}
}  // namespace

int main(int argc, char** argv) {
  if (argc != 2) {
    fprintf(stderr, "usage: grammar_native_chart_probe_original INPUT\n");
    return 2;
  }
  FILE* input = fopen(argv[1], "rb");
  if (!input) {
    perror("grammar_native_chart_probe_original: open input");
    return 2;
  }
  struct stat details{};
  if (fstat(fileno(input), &details) != 0) {
    perror("grammar_native_chart_probe_original: stat input");
    fclose(input);
    return 2;
  }
  if (details.st_size > 0 && static_cast<uint64_t>(details.st_size) > input_limit) {
    fprintf(stderr, "grammar_native_chart_probe_original: input exceeds 64 MiB\n");
    fclose(input);
    return 2;
  }
  token_reader reader{input};
  uint64_t cases{};
  if (!reader.expect("LARCH3_GRAMMAR_EXACTNESS_V1") || !reader.expect("CASES") ||
      !reader.number(cases)) {
    fclose(input);
    return 2;
  }
  if (cases < 1 || cases > case_limit) {
    reader.refuse("case count must be 1..20000");
    fclose(input);
    return 2;
  }
  for (uint64_t id = 0; id < cases; ++id) {
    input_case parsed{};
    case_result result{};
    if (!read_case(reader, id, parsed) || !solve_case(parsed, id, result)) {
      fclose(input);
      return 1;
    }
    // solve_case returns only after graph/chart owners and providers retire.
    if (printf("{\"case\":%llu,\"score\":%llu,\"patterns\":%llu,\"complete\":%s,"
               "\"optimal\":%s,\"source_unchanged\":%s,\"scratch_retired\":%s,\"owners_retired\":%s}\n",
               static_cast<unsigned long long>(id), static_cast<unsigned long long>(result.score),
               static_cast<unsigned long long>(result.patterns), result.complete ? "true" : "false",
               result.optimal ? "true" : "false", result.source_unchanged ? "true" : "false",
               result.scratch_retired ? "true" : "false", result.owners_retired ? "true" : "false") < 0) {
      fprintf(stderr, "grammar_native_chart_probe_original: output write failed\n");
      fclose(input);
      return 1;
    }
  }
  if (!reader.expect("DONE") || !reader.finish()) {
    fclose(input);
    return 2;
  }
  if (fclose(input) != 0) {
    perror("grammar_native_chart_probe_original: close input");
    return 2;
  }
  if (printf("{\"complete\":true,\"cases\":%llu}\n", static_cast<unsigned long long>(cases)) < 0 ||
      fflush(stdout) != 0) {
    fprintf(stderr, "grammar_native_chart_probe_original: output write failed\n");
    return 1;
  }
  return 0;
}
