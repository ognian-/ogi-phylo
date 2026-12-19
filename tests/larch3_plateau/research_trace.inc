// Replay frozen input TREEs in order. The caller checks their hashes and
// compares the emitted stars to the input languages independently.
void replay(int argc, char** argv, bool force_chart) {
  stage="physical-trace-frozen-history";
  memory_budget memory{128*mib}, tape{64*mib};
  joint_trace trace{tape};
  workspace_options settings{.aggregate_bytes=2048*mib, .controller_bytes=512*mib,
      .working_bytes=128*mib, .score_bytes=256*mib, .merge_bytes=256*mib, .output_bytes=128*mib};
  settings.native_chart.limits={.max_work=300000000000, .max_combinations=1000000,
      .max_states=1000000, .max_nodes=120000, .max_edges=240000, .relaxation=false,
      .adaptive_profiles=true};
  workspace space{memory, settings};
  plateau_owner owner{space, {.trace=&trace}};
  error err{};
  object_handle first{};
  checked(space.load("founder", argv[4], first, err), err);
  checked(owner.open(first, err), err);
  checked(owner.settle(0, err), err);
  for (int i=5; i<argc; ++i) {
    plateau_admission offer{};
    const char* path=argv[i];
    if (force_chart) {
      // Borrowed handles cannot become the owner's cached literal. This
      // exercises fresh traceback even when the last input ties the optimum.
      object_handle donor{};
      checked(space.load("input_tree", path, donor, err), err);
      checked(owner.offer(&donor, 1, offer, err), err);
      checked(space.drop_graph(donor, err), err);
    } else checked(owner.offer(&path, 1, offer, err), err);
    NC_CHECK(offer.verified && (offer.accepted || offer.unchanged));
    checked(owner.settle(0, err), err);
  }
  plateau_tree witness{};
  checked(owner.exact_tree(witness, err), err);
  const auto* g = space.graph_view(owner.source(), err);
  NC_CHECK(g && trace.report().settled && !trace.report().dropped);
  NC_CHECK(!force_chart || trace.report().charted==1);
  checked(save_native(*g, argv[2], memory, err), err);
  checked(trace.save(argv[3], err, argv[2]), err);
  printf("%llu\n", static_cast<unsigned long long>(witness.total));
}

bool run_replay(int argc, char** argv) {
  if(argc<5 || (strcmp(argv[1],"--replay") && strcmp(argv[1],"--chart-replay"))) return false;
  replay(argc, argv, !strcmp(argv[1],"--chart-replay"));
  return true;
}
