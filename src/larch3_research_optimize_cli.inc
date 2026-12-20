// Included by the research optimizer in its anonymous namespace.
struct founder_arguments {
  static constexpr char help[]{
    "  --founders        grow an independent donor portfolio from one TREE\n"
    "                    (defaults 2400 s, 16384 MiB, SPR up to 900 s, TBR off)\n"
    "  Optional --founders schedule (any override enables 16 pulses and two waves)\n"
    "  --leader-seconds N  requested leader lease inside SPR including checks (>=4)\n"
    "  --leader-pulses N   neutral pulses before the last descent (1..1000)\n"
    "  --scout-waves N     follow-up waves, 0..8 (zero skips scouts)\n"
    "  --founder-arm single|diverse|all|live|protected|horizon|split  controlled repairs, with\n"
    "                    --refine for a fixed start or --founders for fresh SPR\n"
    "  --founder-work N  repair, selection, exchange and audit cap (30000000000)\n"
    "  --founder-rounds N  controlled repair rounds (1 to 6, default 6)\n"
    "  --ablation-work N  extra first-exchange omission work for live or protected\n"
    "  --literal-start   keep input order on a checked tie (single, split or horizon --refine)\n"
    "  --probe-guide lexical|marginal|conditional|shadow  rank recurrent sites by\n"
    "                    eight clade probes (--refine --literal-start --founder-arm single)\n"
    "                    shadow pays for the conditional ranking and sets all priorities to zero\n"
    "  split runs two independent repair orders and exchanges distinct descendants\n"
    "  under one work limit, with up to N rounds per side and one per exchange\n"
    "  --family-work N   extra screening and paired repairs for horizon (12000000000)\n"
    "  --founder-horizon N  compare the first N producers, 1..4 (default 3)\n"
    "  --replace-rule N  force one shared partition alternative (1-based), horizon\n"
    "                    with --refine and one donor, contracted differences first\n"
    "  horizon uses independent SPR founders, or --refine plus --donor TREE(s)\n"};

  production_optimize_options& opts;
  struct argument { const char* key; uint64_t* value; bool seen{}; };
  argument numbers[9]{
      {"--founder-work", &opts.founder_work}, {"--founder-rounds", &opts.founder_rounds},
      {"--ablation-work", &opts.ablation_work}, {"--family-work", &opts.family_work},
      {"--founder-horizon", &opts.founder_horizon},
      {"--leader-seconds", &opts.leader_seconds}, {"--leader-pulses", &opts.leader_pulses},
      {"--scout-waves", &opts.scout_waves}, {"--replace-rule", &opts.replace_rule}};

  bool consume(string_view key, int argc, char** argv, int& i, bool& handled) noexcept {
    handled = true;
    if (key == "--probe-guide") {
      using policy = matsen::family::probe_policy;
      if (opts.probe_guide != policy::off || ++i == argc) return false;
      const string_view value{argv[i]};
      if (value == "lexical") opts.probe_guide = policy::lexical;
      else if (value == "marginal") opts.probe_guide = policy::marginal;
      else if (value == "conditional") opts.probe_guide = policy::conditional;
      else if (value == "shadow") opts.probe_guide = policy::shadow;
      else return false;
      return true;
    }
    if (key == "--literal-start" || key == "--founders") {
      auto& flag = key == "--literal-start" ? opts.literal_start : opts.founders;
      if (flag) return false;
      flag = true;
      return true;
    }
    if (key == "--founder-arm" && opts.arm==founder_arm::standard) {
      if (++i == argc) return false;
      if (string_view{argv[i]}=="single") opts.arm=founder_arm::single;
      else if (string_view{argv[i]}=="diverse") opts.arm=founder_arm::diverse;
      else if (string_view{argv[i]}=="all") opts.arm=founder_arm::all;
      else if (string_view{argv[i]}=="live") opts.arm=founder_arm::live;
      else if (string_view{argv[i]}=="protected") opts.arm=founder_arm::guarded;
      else if (string_view{argv[i]}=="horizon") opts.arm=founder_arm::horizon;
      else if (string_view{argv[i]}=="split") opts.arm=founder_arm::split;
      else return false;
      return true;
    }
    for (auto& a : numbers) if (key == a.key) {
      if (a.seen || ++i == argc || !ogi::parse_decimal_u64(argv[i], *a.value)) return false;
      a.seen = true;
      return true;
    }
    handled = false;
    return true;
  }

  bool seen(const uint64_t& value) const noexcept {
    for (const auto& a : numbers) if (a.value == &value) return a.seen;
    return false;
  }

  bool finish(bool seconds, bool memory, bool passes) noexcept {
    auto& p = opts.base;
    if (seen(opts.ablation_work) && (!opts.ablation_work ||
        (opts.arm!=founder_arm::live && opts.arm!=founder_arm::guarded))) return false;
    if ((seen(opts.family_work) || seen(opts.founder_horizon)) && opts.arm!=founder_arm::horizon) return false;
    if (seen(opts.replace_rule) && !opts.replace_rule) return false;
    if (seen(opts.leader_seconds) || seen(opts.leader_pulses) || seen(opts.scout_waves)) {
      if (!opts.founders || (seen(opts.leader_seconds) && opts.leader_seconds<4)) return false;
      if (!seen(opts.leader_pulses)) opts.leader_pulses=16;
      if (!opts.leader_pulses) return false;
    }
    if (opts.arm!=founder_arm::standard) {
      if (opts.refine==opts.founders || (p.donor_count && opts.arm!=founder_arm::horizon) ||
          (passes && opts.tbr_passes))
        return false;
      opts.tbr_passes=0;
    } else if (seen(opts.founder_work) || seen(opts.founder_rounds)) return false;
    if (opts.founders) {
      if (opts.refine || p.donor_count) return false;
      if (!seconds) p.seconds = 2400;
      if (!memory) p.memory_mib = 16384;
      if (!passes) opts.tbr_passes = 0;
    }
    return true;
  }
};
