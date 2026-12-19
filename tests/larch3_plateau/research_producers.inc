// Fixed comparison on an already assigned ordinary TREE. Exercise the
// native producer directly without running SPR or changing an owner.
int frozen_repair(int argc, char** argv) {
  const char* scope = argc >= 5 ? argv[4] : "current";
  const char* arm = argc >= 6 ? argv[5] : "portfolio";
  const char* rows = argc >= 7 ? argv[6] : "3";
  const bool chains = !strcmp(scope, "chains");
  const bool wide = chains || !strcmp(scope, "wide");
  const bool paths = !strcmp(scope, "paths");
  const bool portfolio = !strcmp(arm, "portfolio");
  const bool replacement = portfolio || !strcmp(arm, "repair");
  uint64_t guide_site{}, path_work{500'000'000};
  if (argc < 4 || argc > 9 || strcmp(argv[1], "--frozen-repair") || (!wide && !paths && strcmp(scope, "current")) ||
      (paths && !replacement) || (argc >= 8 && (!replacement || !ogi::parse_decimal_u64(argv[7], guide_site))) ||
      (argc >= 9 && (!paths || !ogi::parse_decimal_u64(argv[8], path_work) || !path_work || path_work == none)) ||
      (!replacement && strcmp(arm, "pairs")) || rows[0] < '1' || rows[0] > '3' || rows[1]) {
    fprintf(stderr, "usage: %s --frozen-repair INPUT OUTPUT [current|wide|chains|paths] [pairs|repair|portfolio] [1|2|3]"
                    " [GUIDE_SITE|0] [PATH_WORK]\n"
                    "       paths and GUIDE_SITE require repair or portfolio. PATH_WORK requires paths.\n",
            argv[0]);
    return 2;
  }
  constexpr uint64_t gib = 1024 * mib;
  memory_budget original{gib}, scratch{gib}, staging{gib}, output{gib};
  input_source file;
  graph source, candidate;
  error problem{};
  const auto failure = [&]() {
    fprintf(stderr, "frozen producer failed (%u): %s\n", unsigned(problem.code), problem.message);
    return 2;
  };
  const load_options limits{.memory = &original, .max_nodes = 120000, .max_edges = 240000};
  if (!file.open(argv[2], {.max_input_bytes = gib, .max_spool_bytes = gib}, original, problem) ||
      !load_native(file.view(), limits, source, problem) || !finalize_graph(source, limits, problem) ||
      !validate_semantics(source, limits, problem)) return failure();
  // One manually selected reference coordinate is sufficient to check
  // ordering in isolation. No proof input is required by this test driver.
  buffer<uint32_t> priorities{original, true};
  if (guide_site) {
    if (guide_site > source.reference_sequence.size || guide_site > __INT32_MAX__) {
      fprintf(stderr, "guide site outside original reference\n");
      return 2;
    }
    if (!priorities.resize(size_t(guide_site), problem)) return failure();
    priorities[guide_site - 1] = 1;
  }
  const pair_policy policy{.deep = true, .rung = 3, .search_work = paths ? path_work : 120'000'000u,
    .publication_work = 600'000'000'000, .replacement = replacement, .wide = wide,
    .chains = chains, .repair_only = replacement, .repair_limit = paths ? path_work - path_work / 5 : 20'000'000u,
    .portfolio = portfolio, .loss_rows = uint64_t(rows[0] - '0'), .paths = paths,
    .guide = {priorities.data(), priorities.size()}};
  const fitch_options algorithm{.tile_sites = 64, .max_active_sites = 30000,
    .max_node_site_work = policy.publication_work, .genome_access = fitch_genome_access::stream_bulk,
    .emission = fitch_emission::transition_journal, .max_journal_entries = 10'000'000};
  pair_report r{};
  const auto began = clock_ns();
  const bool ok = produce_pairs(source, candidate, {.memory = &output, .max_nodes = 120000, .max_edges = 240000},
                                scratch, staging, algorithm, policy, r, problem);
  printf("rung=3 scope=%s arm=%s loss_rows=%s stop=%s old=%" PRIu64 " complete=%d verified=%d"
         " search=%" PRIu64 " repair=%" PRIu64 " joint=%" PRIu64 " publication=%" PRIu64
         " repair_scopes=%" PRIu64 " repair_quotes=%" PRIu64 " repair_strict=%" PRIu64 " repair_open=%" PRIu64
         " path_joins=%" PRIu64 " path_nominated=%" PRIu64 " path_seed_rows=%" PRIu64 " inspected=%" PRIu64
         " pair_quotes=%" PRIu64 " tiny_completed=%" PRIu64 " producer_ns=%" PRIu64,
         scope, arm, rows, r.stop, r.incumbent, r.completed_menu, r.verified,
         r.work, r.repair_work, r.portfolio_work, r.publication_work,
         r.repair_scopes, r.repair_quotes, r.repair_strict, r.repair_open,
         r.path_joins, r.path_nominated, r.path_seed_rows, r.depths[0].inspected,
         r.depths[0].pair_quotes, r.depths[0].all_original_scopes_completed, clock_ns() - began);
  if (argc >= 8)
    printf(" guide_site=%" PRIu64 " guided_paths=%" PRIu64 " guided_seeds=%" PRIu64
           " first_path_site=%" PRIu64 " search_limit=%" PRIu64,
           guide_site, r.guided_paths, r.guided_seeds, r.first_path_site, policy.search_work);
  puts("");
  if (!ok) return argc >= 9 && problem.code == errc::resource_limit ? 3 : failure();
  if (!r.verified) return r.completed_menu ? 0 : 3;
  native_save_metrics saved{};
  if (!save_native_bounded_atomic(candidate, argv[3], gib, scratch, problem, saved)) return failure();
  printf("method=%s members=%" PRIu64 " delta=%" PRId64 " TOTAL=%" PRIu64 " actual_UA=%" PRIu64
         " bytes=%" PRIu64 " output=%s\n", r.method, r.portfolio_members, r.delta, r.total, r.ua, saved.bytes_written, argv[3]);
  return 0;
}
