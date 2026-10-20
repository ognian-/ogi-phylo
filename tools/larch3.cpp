#include <ogi_phylo/larch3.hpp>
#include <stdio.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace {
bool number(const char* input, uint64_t& value) {
  if (!input || !*input) return false;
  value = 0;
  for (; *input; ++input) {
    if (*input < '0' || *input > '9' || value > (__UINT64_MAX__ - uint64_t(*input - '0')) / 10) return false;
    value = value * 10 + uint64_t(*input - '0');
  }
  return true;
}
void usage(FILE* out) {
  fprintf(out, "usage: larch3 [--script PATH|-] [options]\n"
    "  --memory-bytes N      owned application budget (default 512 MiB, not RSS)\n"
    "  --parser-bytes N      ckit owned-memory budget (default 16 MiB)\n"
    "  --max-source-bytes N  command-submission cap (default 1 MiB)\n"
    "  --max-input-bytes N   encoded/decoded native file cap (default 1 TiB)\n"
    "  --storage chain|cdra planned graph backing (default chain)\n"
    "  --workers N          loader and refinement workers: 1 or 4\n"
    "commands: load(NAME, \"PATH\"); stats(NAME); help; quit;\n"
    "Without --script, stdin is a resident REPL (prompts only on a terminal).\n"
    "Scripts stop on failure, retaining the explicitly reported committed prefix.\n");
}
}
int main(int argc, char** argv) {
  uint64_t memory_bytes = uint64_t{512} << 20;
  larch3::workspace_options options{}; larch3::frontend_options parser{};
  const char* script{};
  for (int i = 1; i < argc; ++i) {
    if (!strcmp(argv[i], "--help")) { usage(stdout); return 0; }
    if (i + 1 >= argc) { usage(stderr); return 2; }
    const auto* key = argv[i]; const auto* value = argv[++i]; uint64_t numeric{};
    if (!strcmp(key, "--script")) { if (script) { usage(stderr); return 2; } script = value; }
    else if (!strcmp(key, "--storage")) {
      if (!strcmp(value, "chain")) options.storage = storage_backend::chain;
      else if (!strcmp(value, "cdra")) options.storage = storage_backend::cdra;
      else { usage(stderr); return 2; }
    } else {
      if (!number(value, numeric) || !numeric) { usage(stderr); return 2; }
      if (!strcmp(key, "--memory-bytes")) memory_bytes = numeric;
      else if (!strcmp(key, "--parser-bytes")) parser.memory_bytes = numeric;
      else if (!strcmp(key, "--max-source-bytes")) parser.max_source_bytes = numeric;
      else if (!strcmp(key, "--max-input-bytes")) options.input.max_input_bytes = options.input.max_spool_bytes = numeric;
      else if (!strcmp(key, "--workers") && (numeric == 1 || numeric == 4)) options.workers = uint32_t(numeric);
      else { usage(stderr); return 2; }
    }
  }
  FILE* input = stdin;
  if (script && strcmp(script, "-")) {
    input = fopen(script, "rb");
    if (!input) { fprintf(stderr, "larch3: cannot open script: %s\n", script); return 1; }
  }
  memory_budget memory{memory_bytes}; error err{};
  bool okay{}; char message[256]{};
  {
    larch3::workspace workspace{memory, options}; larch3::command_frontend frontend{memory, parser};
    const bool interactive = !script && isatty(fileno(input));
    okay = larch3::run_stream(input, stdout, stderr, interactive, workspace, frontend, options.workers, err);
    // Refinement diagnostics may borrow frontend storage; preserve the final
    // message before that source/graph is retired.
    if (!okay) { snprintf(message, sizeof(message), "%s", err.message); err.message = message; }
  }
  if (input != stdin) fclose(input);
  if (!okay) fprintf(stderr, "larch3: %s (code %u, offset %llu)\n", err.message, unsigned(err.code), (unsigned long long)err.offset);
  if (memory.current()) { fprintf(stderr, "larch3: internal ownership imbalance: %llu bytes\n", (unsigned long long)memory.current()); return 1; }
  return okay ? 0 : 1;
}
