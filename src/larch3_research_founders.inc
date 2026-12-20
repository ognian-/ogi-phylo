// Extra state and methods of optimizer for the controlled research runs.
  enum class producer { indexed, pairs, current, wide };
  static const char* producer_name(producer kind) noexcept {
    return kind==producer::indexed ? "indexed" : kind==producer::pairs ? "pairs" :
           kind==producer::wide ? "wide" : "current";
  }
  static constexpr producer menu[]{producer::indexed, producer::pairs, producer::current, producer::wide};
  static constexpr unsigned side_paths=2, founders_rounds=6;
  static constexpr unsigned menu_size=sizeof(menu)/sizeof(menu[0]), family_size=1+menu_size+side_paths;
  // One plateau owner, an assignment, its checked SPR literals and a first exchange, then
  // at most two full menus (direct and frozen) and a join per round.
  static constexpr unsigned event_limit=4+plateau::spr_donor_capacity+founders_rounds*(2*menu_size+1);
  using probe_policy = matsen::family::probe_policy;
  struct probe_stats {
    matsen::family::probe_report nominations{};
    uint64_t work{}, paths{}, seeds{}, first_path_site{};
  };
  probe_stats last_guide{};
  struct family {
    unsigned ids[family_size]{}, count{};
  };
  struct founder_event {
    probe_stats guide{};
    const char* kind{};
    const char* stop{"checked"};
    family parents{}, pruned{};
    uint64_t private_partitions[family_size]{};
    char file[128]{};
    unsigned round{};
    uint64_t total{}, ua{}, work{}, publication{}, products{}, quotes{}, members{}, carrier{}, elapsed{};
    uint64_t introduced{}, survived{}, selection_work{}, marginal{};
    uint64_t introduced_partitions{}, survived_partitions{}, marginal_partitions{}, alternatives{};
    unsigned considered{}, canonical{}, direct{};
    int32_t first{}, second{};
    bool verified{}, indexed{}, explored{}, duplicate{}, side{}, interrupted{}, different{};
  };
  struct direct_checkpoint {
    unsigned direct{};
    uint64_t measured{}, elapsed{}, reserve{}, reserved_ns{}, at{}, side_work{};
    const char* disposition{"complete"};
  };
  struct comparison {
    struct path {
      uint64_t work{};
      unsigned start{}, first{}, end{}, calls{};
      bool complete{};
    } literal{}, normalized{};
    struct input {
      unsigned id{};
      uint64_t total{}, ua{}, unique{}, novel{}, overlap{};
      int64_t forecast{};
      bool distinct{};
    } inputs[family_size]{};
    unsigned count{}, initial{}, direct{}, endpoint{}, nominee{}, assignment{};
    uint64_t direct_work{}, horizon_work{}, forecast{}, screen{}, lease{}, allowance{}, direct_novel{};
    bool measured{}, activated{}, screened{};
    plateau::replacement_report replacement{};
    const char* stop{"direct_limit"};
  };
  struct omission {
    unsigned parent{};
    uint64_t elapsed{};
    plateau::exchange_result result{};
    char file[128]{};
  };

  struct split_search {
    struct path {
      uint64_t allowance{}, window{}, continuation_work{}, continuation_ns{}, work{}, elapsed{};
      unsigned start{}, first{}, end{}, calls{};
      bool complete{}, flat{};
    } direct{}, alternate{}, joined{}, reversed{};
    unsigned exchange{}, reverse_exchange{};
    uint64_t screen{};
    bool screened{}, different{};
    const char* stop{"initial_limit"};
  };
  founder_event events[event_limit]{};
  unsigned event_count{}, round{};
  uint64_t cpu_start{}, arm_work{}, audit_work{}, novel{}, productive{}, retained{};
  uint64_t novel_partitions{}, productive_partitions{}, retained_partitions{};
  omission omissions[family_size]{};
  unsigned frozen_exchange{}, attempts{};
  direct_checkpoint checkpoints[founders_rounds]{};
  comparison panel{};
  split_search branches{};
  unsigned checkpoint_count{};
  uint64_t withheld{}, peak_direct{}, peak_direct_ns{};
  uint64_t omitted_work{};
  bool audited{}, capped{};

  bool controlled() const noexcept { return opts.arm!=founder_arm::standard; }
  bool horizon() const noexcept { return opts.arm==founder_arm::horizon; }
  bool split() const noexcept { return opts.arm==founder_arm::split; }
  bool guarded() const noexcept { return opts.arm==founder_arm::guarded; }
  bool live() const noexcept { return opts.arm==founder_arm::live || guarded(); }
  static uint64_t cpu_ns() noexcept { return uint64_t(ogi::now(ogi::clock_id::process_cpu).to_ns()); }
  uint64_t remaining_work() const noexcept {
    // Keep an independent fraction for comparing the observed lineages.
    if (panel.activated) return panel.allowance-arm_work;
    return opts.founder_work-opts.founder_work/5-arm_work-withheld;
  }
  bool charge(uint64_t amount) noexcept {
    if (!controlled()) return true;
    if (amount>remaining_work())
      return fail(err, errc::overflow, amount, "founder arm exceeded its work cap");
    arm_work+=amount;
    return true;
  }

  bool experiment() const noexcept { return opts.founders || controlled(); }

  bool validate_experiment() noexcept {
    const auto& p = opts.base;
    if (opts.probe_guide != probe_policy::off &&
        (!opts.refine || !opts.literal_start || opts.arm != founder_arm::single || p.guide.active()))
      return fail(err, errc::invalid_graph, 0,
                  "probe guidance requires single --refine --literal-start without another guide");
    if (opts.replace_rule && (!horizon() || !opts.refine || p.donor_count!=1))
      return fail(err, errc::invalid_graph, 0, "rule replacement requires warm horizon and one donor");
    if ((opts.leader_seconds || opts.leader_pulses || opts.scout_waves!=2) &&
        (!opts.founders || !opts.leader_pulses || opts.leader_pulses>1000 || opts.scout_waves>8 ||
         (opts.leader_seconds && (opts.leader_seconds<4 || opts.leader_seconds>=p.seconds ||
          (!opts.automatic_spr && opts.leader_seconds>p.spr_seconds)))))
      return fail(err, errc::invalid_graph, 0, "invalid leader or scout schedule");
    if (opts.literal_start && (!opts.refine || (opts.arm!=founder_arm::single && !horizon() && !split())))
      return fail(err, errc::invalid_graph, 0, "literal start requires single, split or horizon --refine");
    if (horizon() && ((!p.donor_count && opts.refine) || !opts.family_work ||
        opts.family_work>=UINT64_MAX-opts.founder_work || !opts.founder_horizon ||
        opts.founder_horizon>menu_size || p.donor_count>plateau_options::donor_capacity))
      return fail(err, errc::invalid_graph, 0, "invalid horizon budget or missing founder");
    if (opts.ablation_work && (!live() || opts.ablation_work==UINT64_MAX))
      return fail(err, errc::invalid_graph, 0, "ablation requires a live arm and finite work");
    if (controlled()) {
      cpu_start=cpu_ns();
      if (opts.refine==opts.founders || (p.donor_count && !horizon()) || opts.tbr_passes ||
          !opts.founder_work || opts.founder_work==UINT64_MAX ||
          !opts.founder_rounds || opts.founder_rounds>founders_rounds)
        return fail(err, errc::invalid_graph, 0, "invalid controlled founder policy or cap");
    }
    if (opts.founders && (opts.refine || p.donor_count))
      return fail(err, errc::invalid_graph, 0, "founder search requires a single source and SPR");
    return true;
  }

  bool accept_input() noexcept {
    if ((opts.founders || controlled()) && !tree)
      return fail(err, errc::invalid_graph, 0, "founder search requires one literal TREE");
    return true;
  }

  bool record_input(unsigned i, const joint_profile& donor) noexcept {
    if (!donor.tree) return fail(err, errc::invalid_graph, i, "horizon requires literal donors");
    panel.inputs[i+1].total=donor.total;
    panel.inputs[i+1].ua=donor.ua;
    return true;
  }

  void experiment_schedule(uint64_t left, uint64_t& reserve, uint64_t& cap, uint64_t& maximum) noexcept {
    // On a large founder, give extra time to leader descent and scouts
    // once the direct repair and family comparison have a full window.
    if (long_search() && deep && opts.founders && reserve > 420)
      reserve = left / 5 > 420 ? left / 5 : 420;
    if (opts.founders) {
      cap = long_search() ? 1200 : 720;
      if (!long_search()) maximum = 900;
    }
    handoff.founders = opts.founders;
    if (opts.leader_pulses) {
      handoff.leader_seconds=opts.leader_seconds;
      handoff.leader_pulses=opts.leader_pulses;
      handoff.scout_waves=opts.scout_waves;
    }
  }

  bool prepare_guide(const graph& basis, memory_budget& memory, buffer<uint32_t>& ranks,
                     plateau_detail::pair_policy& policy, ogi::stop_token cancel) noexcept {
    // Both ranking and repair spend the existing founder allowance. Recompute
    // the repair and publication shares only after paying for the probes.
    topology_bound_meter meter{.limit=remaining_work(), .cancellation=cancel, .deadline_ns=finish_search};
    const bool ready = matsen::family::steer(basis, opts.probe_guide, ranks, last_guide.nominations,
                                             memory, meter, err);
    last_guide.work = meter.used;
    if (!charge(meter.used) || !ready) return false;
    const auto left = indexed_policy(remaining_work());
    if (!left.search_work || !left.publication_work) return false;
    policy.search_work = left.search_work;
    policy.publication_work = left.publication_work;
    if (policy.paths) policy.repair_limit = left.repair_limit;
    policy.guide = {ranks.data(), ranks.size()};
    return true;
  }

  bool repair_founder(const char* from, const char* improved, producer kind,
                      plateau_detail::pair_report& result, ogi::stop_token cancel) noexcept {
    last_guide = {};
    auto policy = indexed_policy(controlled() ? remaining_work() : UINT64_MAX);
    if (!policy.search_work || !policy.publication_work) { capped=true; return limited("founder_work"); }
    if (kind!=producer::indexed) {
      policy.replacement=policy.repair_only=policy.portfolio=kind!=producer::pairs;
      policy.wide=kind==producer::wide;
      policy.repair_limit=20'000'000;
      policy.loss_rows=1;
      policy.paths=false;
    }
    const bool ok=repair_literal(from, improved, policy, result, cancel, controlled() ? &capped : nullptr);
    last_guide.paths = result.guided_paths;
    last_guide.seeds = result.guided_seeds;
    last_guide.first_path_site = result.first_path_site;
    return charge(result.work) && charge(result.publication_work) && ok;
  }

  bool add_to_family(family& f, unsigned id, const char* path) noexcept {
    auto& e = events[id];
    const auto offset = string_view{root}.size()+1;
    if (string_view{path}.size() <= offset)
      return fail(err, errc::invalid_graph, id, "founder escaped the output directory");
    const string_view parts[]{path+offset};
    if (!ogi::try_build_c_string(e.file, sizeof(e.file), parts, 1))
      return fail(err, errc::overflow, id, "founder name too long");
    // Ties are useful. Collapse only identical checked bytes, never a
    // matching score, a clade hash, or a repeated repair signature.
    for (unsigned i=0; i<id && clock_ns()<finish_search; ++i) {
      const auto& old = events[i];
      if (!old.verified || old.duplicate || old.total!=e.total || old.ua!=e.ua) continue;
      char previous[4096];
      if (!join(previous, root, old.file, err)) return false;
      uint8_t x[8192], y[8192];
      bool same{};
      if (io::compare_regular_files(path, previous, {x, sizeof(x)}, {y, sizeof(y)}, 512*mib, same))
        return fail(err, errc::io, id, "could not compare checked founders");
      if (same) { e.duplicate = true; id = i; break; }
    }
    e.canonical=id;
    return include(f, id);
  }

  bool include(family& f, unsigned id) noexcept {
    for (unsigned i=0; i<f.count; ++i) if (f.ids[i]==id) return true;
    if (f.count>=family_size) return fail(err, errc::overflow, id, "founder family too large");
    // Exchange always starts with the strongest literal and also serves
    // as a neutral tie-break when a new realization costs the same.
    if (f.count && events[id].total<events[f.ids[0]].total) {
      f.ids[f.count++] = f.ids[0];
      f.ids[0] = id;
    } else f.ids[f.count++] = id;
    return true;
  }

  bool join_family(family& f, unsigned& winner, ogi::stop_token cancel, unsigned anchor=0,
                   bool assign=false, bool replace=false) noexcept {
    winner = f.ids[0];
    if ((!assign && f.count<2) || clock_ns()>=finish_search || capped) return true;
    const auto start = clock_ns();
    const unsigned id = event_count++;
    auto& e = events[id];
    e.kind = replace ? "replacement" : assign ? "assignment" : "exchange";
    e.side = replace;
    e.round = round;
    e.parents = f;
    e.considered = f.count;
    path names[family_size]{}, combined{};
    const char* inputs[family_size]{};
    uint64_t scores[family_size]{};
    unsigned base{};
    for (unsigned i=0; i<f.count; ++i) {
      if (!join(names[i], root, events[f.ids[i]].file, err)) return false;
      inputs[i] = names[i];
      scores[i] = events[f.ids[i]].total;
      if (f.ids[i]==anchor) base=i;
    }
    if (!numbered(combined, root, "founder-", id, ".pb", err)) return false;
    plateau::exchange_limits limits{.memory_bytes=bytes, .deadline_ns=finish_search,
                                    .cancellation=cancel};
    if (replace) limits.replace_rule=opts.replace_rule;
    if (replace || assign || opts.arm==founder_arm::all || split()) limits.work_limit=remaining_work();
    else if (opts.arm==founder_arm::diverse || live()) {
      plateau::clade_report report{};
      limits.work_limit=remaining_work();
      const bool measured=plateau::measure_clades(inputs, f.count, scores, base, 0, 4, limits, report, err,
                                                   live(), guarded());
      e.selection_work=report.work;
      e.elapsed=clock_ns()-start;
      if (!charge(report.work)) return false;
      if (!measured || !remaining_work()) {
        e.stop="selection_limit";
        capped=true;
        if (err.code==errc::unsupported) err={};
        return limited(e.stop);
      }
      e.parents.count=0;
      for (unsigned i=0; i<f.count; ++i) if (report.pruned&(uint64_t{1}<<i))
        e.pruned.ids[e.pruned.count++]=f.ids[i];
      for (unsigned i=0; i<f.count; ++i) if (report.selected&(uint64_t{1}<<i)) {
        inputs[e.parents.count]=names[i];
        e.private_partitions[e.parents.count]=report.private_partitions[i];
        events[f.ids[i]].marginal=report.marginal[i];
        e.marginal_partitions+=report.marginal_partitions[i];
        e.alternatives+=report.alternatives[i];
        e.parents.ids[e.parents.count++]=f.ids[i];
      }
      if (e.parents.count==1) { e.stop=live() ? "no_new_partitions" : "no_new_clades"; return true; }
      limits.work_limit=remaining_work();
    }
    plateau::exchange_result result{};
    const bool success = plateau::exchange(inputs, e.parents.count, combined, limits, result, err);
    if (replace) panel.replacement=result.replacement;
    e.elapsed = clock_ns()-start;
    e.work = result.work;
    e.stop = result.stop;
    e.products = result.products;
    if (!charge(result.work)) return false;
    if (!success) {
      if (controlled()) capped=true;
      if (replace && err.code==errc::unsupported && result.replacement.alternatives<opts.replace_rule) {
        err={};
        panel.stop="missing_rule";
        return limited(panel.stop);
      }
      if (err.code==errc::unsupported) err = {};
      return limited("founder_exchange_limit");
    }
    if (!result.verified || (!replace && result.total>events[winner].total))
      return fail(err, errc::invalid_graph, id, "founder exchange lost its checked parent");
    e.verified = true;
    e.total = result.total;
    e.ua = result.ua;
    family selected{};
    if (!remember(combined, e.total, e.ua) || !add_to_family(selected, id, combined)) return false;
    winner = selected.ids[0];
    return true;
  }

  bool grow(family& f, unsigned parent, producer kind, bool side, ogi::stop_token cancel) noexcept {
    if (capped) return true;
    auto& origin = events[parent];
    if (kind==producer::indexed && origin.indexed && !guarded() && !horizon() && !split()) return true;
    if (kind==producer::indexed) origin.indexed = true;
    const auto start = clock_ns();
    const unsigned id = event_count++;
    auto& e = events[id];
    e.parents = {{parent},1};
    e.round = round;
    e.side = side;
    e.kind = producer_name(kind);
    path from{}, improved{};
    plateau_detail::pair_report result{};
    if (!join(from, root, origin.file, err) ||
        !numbered(improved, root, "founder-", id, ".pb", err) ||
        !repair_founder(from, improved, kind, result, cancel)) return false;
    e.elapsed = clock_ns()-start;
    e.work = result.work;
    e.guide = last_guide;
    e.selection_work = e.guide.work;
    e.publication = result.publication_work;
    e.quotes = result.repair_quotes;
    for (size_t i=0; i<result.depth_count; ++i) e.quotes += result.depths[i].pair_quotes;
    e.members = result.portfolio_members;
    e.carrier = result.carrier;
    e.first = result.first_original;
    e.second = result.second_original;
    e.stop = result.stop;
    // A shortened sibling allowance may defer local scopes even when
    // the producer returns successfully. Leave those scopes open for
    // a later direct call with the original allowance.
    e.interrupted = capped || (guarded() && side && !result.verified && !result.completed_menu);
    if (!result.verified) return true;
    if (result.incumbent!=origin.total || result.total>=origin.total)
      return fail(err, errc::invalid_graph, id, "founder repair changed its parent score");
    e.verified = true;
    e.total = result.total;
    e.ua = result.ua;
    return add_to_family(f, id, improved);
  }

  // Rank later side continuations by distinct repair coverage. Node numbers
  // are local to each parent, so compare carriers only for siblings.
  unsigned side_parent(unsigned end, unsigned main) const noexcept {
    const auto& owner = events[main];
    const auto complementary = [&](const founder_event& x) noexcept {
      return (x.first && x.first!=owner.first && x.first!=owner.second) ||
             (x.second && x.second!=owner.first && x.second!=owner.second) ||
             (x.parents.count==1 && owner.parents.count==1 && x.parents.ids[0]==owner.parents.ids[0] &&
              x.carrier!=owner.carrier);
    };
    unsigned best_id = end;
    for (unsigned i=0; i<end; ++i) {
      const auto& x = events[i];
      if (!x.verified || x.duplicate || x.indexed || i==main) continue;
      if (best_id==end || x.total<events[best_id].total ||
          (x.total==events[best_id].total && complementary(x) && !complementary(events[best_id])))
        best_id=i;
    }
    return best_id;
  }

  // The direct chain and the frozen family can require exactly the same
  // producer on the same literal. Share the completed job (including a
  // flat result) by byte-canonical event id. Never share by score.
  bool live_repair(family& f, unsigned parent, producer kind, bool side,
                   ogi::stop_token cancel) noexcept {
    for (unsigned i=0; i<event_count; ++i) {
      const auto& e=events[i];
      if (!e.interrupted && e.parents.count==1 && e.parents.ids[0]==parent && string_view{e.kind}==producer_name(kind))
        return !e.verified || include(f, e.canonical);
    }
    return grow(f, parent, kind, side, cancel);
  }

  bool frozen_jobs(unsigned direct, unsigned& branch, ogi::stop_token cancel,
                   direct_checkpoint* checkpoint=nullptr) noexcept {
    const auto anchor=branch;
    family siblings{{direct},1};
    if (!include(siblings, anchor)) return false;
    // Do not start a fresh repair when even its observed publication
    // is unlikely to fit the three-quarter publication allowance.
    uint64_t publication{}, exchange_cost{};
    if (checkpoint) for (unsigned i=0; i<event_count; ++i) {
      const auto& e=events[i];
      if (e.publication>publication) publication=e.publication;
      if (e.verified && (string_view{e.kind}=="assignment" || string_view{e.kind}=="exchange") &&
          e.work+e.selection_work>exchange_cost) exchange_cost=e.work+e.selection_work;
    }
    for (auto k : menu) {
      if (clock_ns()>=finish_search) {
        if (!checkpoint) return limited("founder_window");
        checkpoint->disposition="time_reserve";
        return true;
      }
      if (checkpoint && (remaining_work()<4 || remaining_work()-remaining_work()/4<publication)) {
        checkpoint->disposition="repair_deferred";
        break;
      }
      if (!live_repair(siblings, anchor, k, true, cancel)) return false;
      if (capped) return true;
    }
    if (checkpoint && (!remaining_work() || remaining_work()<exchange_cost ||
                       clock_ns()>=finish_search)) {
      checkpoint->disposition="exchange_deferred";
      return true;
    }
    const auto id=event_count;
    if (!join_family(siblings, branch, cancel, anchor)) return false;
    if (event_count>id) {
      events[id].direct=direct;
      if (events[id].verified && !frozen_exchange) frozen_exchange=id;
    }
    return true;
  }

  bool guarded_jobs(unsigned direct, unsigned& branch, bool advancing,
                    uint64_t started, uint64_t before) noexcept {
    const auto now=clock_ns();
    auto& c=checkpoints[checkpoint_count++];
    c.direct=direct;
    c.at=arm_work;
    c.measured=arm_work-before;
    c.elapsed=now-started;
    if (peak_direct<c.measured) peak_direct=c.measured;
    if (peak_direct_ns<c.elapsed) peak_direct_ns=c.elapsed;
    if (advancing && round<opts.founder_rounds) {
      c.reserve=peak_direct;
      c.reserved_ns=peak_direct_ns;
    }
    if (remaining_work()<=c.reserve || now>=finish_search || finish_search-now<=c.reserved_ns) {
      c.disposition="reserve";
      return true;
    }
    // The branch has its own wall cancellation, as well as work limits
    // on every producer. Always release both holds before resuming direct.
    const auto deadline=finish_search-c.reserved_ns;
    ogi::deadline_stop timer{};
    if (timer.start({int64_t(deadline/second), int32_t(deadline%second)}))
      return fail(err, errc::resource_limit, 0, "could not start sibling deadline");
    const auto saved=finish_search;
    finish_search=deadline;
    withheld=c.reserve;
    const bool success=frozen_jobs(direct, branch, timer.token(), &c);
    withheld=0;
    finish_search=saved;
    c.side_work=arm_work-c.at;
    if (capped) {
      c.disposition="side_limit";
      // Retain bounded status and actual charges. A partial producer
      // cannot serve as evidence of a flat result on the direct chain.
      capped=false;
    }
    return success;
  }

  bool live_founders(unsigned direct, unsigned branch, ogi::stop_token cancel) noexcept {
    while (round<opts.founder_rounds && !capped) {
      ++round;
      const auto origin=direct, anchor=branch;
      const auto started=clock_ns(), before=arm_work;
      // Take gains immediately. A better exchange may win publication,
      // but it must never displace this continuing sequential trajectory.
      for (auto k : menu) {
        if (clock_ns()>=finish_search) return limited("founder_window");
        family next{{direct},1};
        if (!live_repair(next, direct, k, false, cancel)) return false;
        if (capped) return true;
        direct=next.ids[0];
      }
      if (guarded()) {
        if (!guarded_jobs(direct, branch, direct!=origin, started, before)) return false;
      } else if (!frozen_jobs(direct, branch, cancel)) return false;
      if (capped) return true;
      if (clock_ns()>=finish_search) return limited("founder_window");
      if (direct==origin && branch==anchor) return true;
    }
    return capped || limited("founder_limit");
  }

  // Reprice exactly the first selected family minus one literal at a
  // time. No selection, replacement, continuation or promotion is allowed.
  // Diagnostic work is explicit and shares the original wall deadline.
  bool ablate() noexcept {
    if (!opts.ablation_work || !frozen_exchange) return true;
    const auto& e=events[frozen_exchange];
    if (clock_ns()>=finish_search) return limited("ablation_limit");
    ogi::deadline_stop timer{};
    if (timer.start({int64_t(finish_search/second), int32_t(finish_search%second)}))
      return fail(err, errc::resource_limit, 0, "could not start ablation deadline");
    path names[family_size]{};
    for (unsigned i=0; i<e.parents.count; ++i)
      if (!join(names[i], root, events[e.parents.ids[i]].file, err)) return false;
    for (unsigned i=0; i<e.parents.count; ++i) {
      const auto start=clock_ns();
      if (start>=finish_search || omitted_work>=opts.ablation_work) return limited("ablation_limit");
      auto& o=omissions[attempts++];
      o.parent=e.parents.ids[i];
      unsigned count{};
      uint64_t minimum=UINT64_MAX;
      const char* inputs[family_size]{};
      for (unsigned j=0; j<e.parents.count; ++j) if (j!=i) {
        inputs[count++]=names[j];
        const auto total=events[e.parents.ids[j]].total;
        if (total<minimum) minimum=total;
      }
      path output{};
      if (!numbered(output, root, "omit-", o.parent, ".pb", err)) return false;
      const plateau::exchange_limits limits{.memory_bytes=bytes, .work_limit=opts.ablation_work-omitted_work,
          .deadline_ns=finish_search, .cancellation=timer.token()};
      auto& r=o.result;
      const bool ok=plateau::exchange(inputs, count, output, limits, r, err);
      o.elapsed=clock_ns()-start;
      if (r.work>limits.work_limit)
        return fail(err, errc::overflow, i, "ablation exceeded its work cap");
      omitted_work+=r.work;
      if (!ok) {
        if (err.code==errc::unsupported) err={};
        return limited("ablation_limit");
      }
      if (!r.verified || r.total<e.total || r.total>minimum)
        return fail(err, errc::invalid_graph, i, "inconsistent frozen exchange ablation");
      const string_view parts[]{output+string_view{root}.size()+1};
      if (!ogi::try_build_c_string(o.file, sizeof(o.file), parts, 1))
        return fail(err, errc::overflow, i, "ablation name too long");
    }
    return true;
  }

  // The paths pay equal leases and receive no jobs from the direct cache.
  // Even identical input bytes produce two separately charged observations.
  bool paired_path(comparison::path& run, unsigned parent, uint64_t window) noexcept {
    const auto now=clock_ns(), outer=finish_search, before=arm_work;
    if (now>=outer || !window || window>outer-now) return limited("horizon_window");
    ogi::deadline_stop timer{};
    const auto end=now+window;
    if (timer.start({int64_t(end/second), int32_t(end%second)}))
      return fail(err, errc::resource_limit, 0, "could not start horizon deadline");
    finish_search=end;
    panel.allowance=before+panel.lease;
    run.first=event_count;
    run.start=run.end=parent;
    bool ok=true;
    for (unsigned i=0; i<opts.founder_horizon; ++i) {
      if (clock_ns()>=end) { ok=limited("horizon_window"); break; }
      family next{{run.end},1};
      if (!grow(next, run.end, menu[i], true, timer.token())) { ok=false; break; }
      if (capped) break;
      const auto& e=events[event_count-1];
      if (!e.verified && string_view{e.stop}!="completed_declared_menu") {
        ok=limited("horizon_incomplete");
        break;
      }
      // Keep this branch's paid event as the parent even if its output
      // also matches an earlier event on another trajectory byte for byte.
      if (e.verified) run.end=event_count-1;
      ++run.calls;
    }
    run.complete=run.calls==opts.founder_horizon;
    run.work=arm_work-before;
    finish_search=outer;
    capped=false;
    return ok;
  }

  bool select_family(ogi::stop_token cancel) noexcept {
    auto& p=panel;
    p.stop="intake_limit";
    p.count=1;
    p.inputs[0]={p.initial, events[p.initial].total, events[p.initial].ua};
    const auto count=opts.refine ? opts.base.donor_count : handoff.donors+unsigned(handoff.leader_saved);
    if (count>=family_size || handoff.donors>plateau::spr_donor_capacity)
      return fail(err, errc::invalid_graph, count, "invalid founder panel");
    if (!count) { p.stop="no_donors"; return true; }
    // Freeze candidate IDs independently of all direct descendants.
    // A donor can repeat a checked tree, but never changes direct's input.
    for (unsigned i=0; i<count; ++i) {
      const auto now=clock_ns();
      if (now>=finish_search) return limited("family_intake");
      path file{};
      auto& item=p.inputs[p.count];
      const bool leader=!opts.refine && i==handoff.donors;
      if (opts.refine) {
        if (!numbered(file, root, "input-", i, ".pb", err)) return false;
      } else {
        if (leader ? !join(file, root, "search/spr-leader.pb", err) :
            !numbered(file, root, "search/spr-donor-", i, ".pb", err, 6)) return false;
        memory_budget memory{bytes};
        joint_profile donor{memory};
        if (!profile_joint_input(file, source, false, memory, intake, donor, err))
          return limited("family_intake");
        item.total=donor.total;
        item.ua=donor.ua;
      }
      auto& e=events[event_count];
      item.id=event_count++;
      e.kind=opts.refine ? "donor" : leader ? "leader" : "spr";
      e.round=round;
      e.side=e.verified=true;
      e.total=item.total;
      e.ua=item.ua;
      e.elapsed=clock_ns()-now;
      family single{};
      if (!remember(file, e.total, e.ua) || !add_to_family(single, item.id, file)) return false;
      ++p.count;
    }
    generated=count;
    const char* inputs[family_size]{};
    path names[family_size]{};
    uint64_t scores[family_size]{};
    for (unsigned i=0; i<p.count; ++i) {
      const auto& item=p.inputs[i];
      if (!join(names[i], root, events[item.id].file, err)) return false;
      inputs[i]=names[i];
      scores[i]=item.total;
    }
    // On the automatic cold path, condition on the protected direct
    // trajectory. Include its endpoint in the census but never nominate
    // it for another paid restart of the same search.
    unsigned n=p.count, endpoint{};
    if ((long_search() || split()) && p.endpoint!=p.initial) {
      if (n>=family_size) return fail(err, errc::overflow, n, "no room for direct endpoint");
      if (!join(names[n], root, events[p.endpoint].file, err)) return false;
      endpoint=n++;
      inputs[endpoint]=names[endpoint];
      scores[endpoint]=events[p.endpoint].total;
    }
    const auto start=clock_ns();
    const plateau::exchange_limits limits{.memory_bytes=bytes, .work_limit=remaining_work(),
                                         .deadline_ns=finish_search, .cancellation=cancel};
    plateau::clade_report report{};
    p.screened=plateau::measure_clades(inputs, n, scores, 0, endpoint, 0, limits, report, err,
                                       true, true, true);
    p.screen=report.work;
    auto& last=events[event_count-1];
    last.elapsed+=clock_ns()-start;
    last.selection_work=p.screen;
    if (!charge(p.screen)) return false;
    if (!p.screened) {
      p.stop="screen_limit";
      if (err.code==errc::unsupported) err={};
      return limited(p.stop);
    }
    // Retain the warm forecast for comparison. In a two-family panel
    // the private-count difference alone measures tree resolution.
    p.direct_novel=report.introduced_partitions[endpoint];
    const auto direct_gain=scores[0]-events[p.direct].total;
    unsigned chosen{};
    for (unsigned i=0; i<p.count; ++i) {
      auto& item=p.inputs[i];
      item.unique=report.private_partitions[i];
      item.novel=report.introduced_partitions[i];
      item.overlap=report.survived_partitions[i];
      item.distinct=bool(report.different[0]&(uint64_t{1}<<i));
      const auto gain=__int128_t(scores[0])-scores[i];
      const auto value=__int128_t(item.unique)-p.inputs[0].unique+2*gain;
      if (value>INT64_MAX || value<INT64_MIN)
        return fail(err, errc::overflow, i, "unrepresentable family forecast");
      item.forecast=int64_t(value);
      if (!item.distinct || !item.novel) continue;
      if (!long_search() && !split()) {
        if (item.forecast>p.inputs[chosen].forecast) chosen=i;
        continue;
      }
      // Require some unused structural option. Do not spend a matched
      // horizon just to erase a deficit larger than direct's measured gain.
      if (item.novel==item.overlap || (scores[i]>scores[0] && scores[i]-scores[0]>direct_gain)) continue;
      // Among the cheapest eligible trees the paired restart prefers
      // agreement with direct. For exchange prefer unused alternatives.
      const auto& old=p.inputs[chosen];
      const auto a=__uint128_t(item.overlap)*(p.direct_novel+old.novel-old.overlap);
      const auto b=__uint128_t(old.overlap)*(p.direct_novel+item.novel-item.overlap);
      const auto prefer=split() ? item.novel-item.overlap>old.novel-old.overlap : a>b;
      if (!chosen || scores[i]<scores[chosen] || (scores[i]==scores[chosen] && prefer)) chosen=i;
    }
    if (opts.replace_rule) {
      // The order matters here. Keep the protected start's rules even if
      // the donor has a lower total. Save the independently checked result
      // of this intervention even when it loses to both original trees.
      p.stop="replacement_limit";
      if (clock_ns()>=finish_search || !remaining_work()) return limited(p.stop);
      family parents{{p.initial,p.inputs[1].id},2};
      const auto id=event_count;
      unsigned candidate{};
      if (!join_family(parents,candidate,cancel,p.initial,false,true)) return false;
      if (capped) return true;
      if (event_count==id) return limited(p.stop);
      p.nominee=id;
    } else {
      if (!chosen) { p.stop=(long_search() || split()) ? "no_complement" : "no_positive_forecast"; return true; }
      p.nominee=p.inputs[chosen].id;
      if (p.inputs[chosen].forecast>0) p.forecast=uint64_t(p.inputs[chosen].forecast);
    }
    return true;
  }

  bool nominate(ogi::stop_token cancel) noexcept {
    static_assert(2+founders_rounds*menu_size+plateau_options::donor_capacity+1+2*menu_size<=event_limit);
    auto& p=panel;
    p.direct_work=arm_work;
    p.activated=true;
    p.allowance=arm_work+opts.family_work;
    if (!select_family(cancel)) return false;
    if (!p.nominee) return true;
    p.stop="assignment_limit";
    if (clock_ns()>=finish_search || !remaining_work()) return limited(p.stop);
    family selected{{p.nominee},1};
    unsigned assigned{};
    p.assignment=event_count;
    if (!join_family(selected, assigned, cancel, p.nominee, true)) return false;
    if (event_count==p.assignment) { p.assignment=0; return limited(p.stop); }
    events[p.assignment].side=true;
    if (capped) return true;
    if (events[p.assignment].total!=events[p.nominee].total) {
      p.stop="unequal_assignment";
      return true;
    }
    p.lease=remaining_work()/2;
    const auto now=clock_ns();
    p.stop="paired_limit";
    if (!p.lease || now>=finish_search) return limited(p.stop);
    const auto window=(finish_search-now)/2;
    if (!paired_path(p.literal, p.nominee, window) ||
        !paired_path(p.normalized, p.assignment, window)) return false;
    if (p.literal.complete && p.normalized.complete) p.stop="compared";
    return true;
  }

  // The two branches own their calls. Even a byte-identical result must
  // remain a descendant of the producer that paid for it on this path.
  bool split_path(split_search::path& run, unsigned parent, ogi::stop_token cancel,
                  uint64_t hold_work, uint64_t hold_ns, bool reverse=false, bool polish=false) noexcept {
    const auto now=clock_ns(), outer=finish_search, before=arm_work;
    run.start=run.end=parent;
    run.first=event_count;
    if (now>=outer || hold_ns>=outer-now || hold_work>=remaining_work())
      return limited("split_limit");
    const auto end=outer-hold_ns;
    ogi::deadline_stop timer{};
    if (timer.start({int64_t(end/second), int32_t(end%second)}))
      return fail(err, errc::resource_limit, 0, "could not start split deadline");
    run.allowance=remaining_work();
    run.window=outer-now;
    run.continuation_work=run.allowance-hold_work;
    run.continuation_ns=end-now;
    const auto earlier=round;
    const auto descend=[&]() noexcept {
      for (unsigned step=1; step<=(polish ? 1 : opts.founder_rounds); ++step) {
        // A slow first publication should not forfeit the fourth call
        // while time and work are still available. Impose the share only
        // for additional rounds. The outer deadline and meter always bind.
        if (step==2) {
          if (remaining_work()<=hold_work || clock_ns()>=end) return limited("split_reserve");
          finish_search=end;
          withheld=hold_work;
        }
        round=step;
        const auto initial=run.end;
        for (unsigned i=0; i<menu_size; ++i) {
          if (clock_ns()>=finish_search || !remaining_work()) return limited("split_limit");
          family next{{run.end},1};
          const auto kind=menu[reverse ? menu_size-1-i : i];
          if (!grow(next, run.end, kind, reverse, step==1 ? cancel : timer.token())) return false;
          if (capped) return true;
          const auto& job=events[event_count-1];
          if (job.verified) run.end=event_count-1;
          else if (string_view{job.stop}!="completed_declared_menu")
            return limited("split_incomplete");
          ++run.calls;
        }
        if (initial==run.end) { run.flat=true; break; }
      }
      run.complete=true;
      return run.flat || limited("founder_limit");
    };
    const bool success=descend();
    if (round<earlier) round=earlier;
    run.work=arm_work-before;
    run.elapsed=clock_ns()-now;
    withheld=0;
    finish_search=outer;
    capped=false;
    return success;
  }

  bool split_founders(unsigned initial, ogi::stop_token cancel) noexcept {
    // Incumbent and assignment, two full descents, scouts and leader,
    // one exchange and its four-call continuation.
    static_assert(2+2*founders_rounds*menu_size+plateau::spr_donor_capacity+1+1+menu_size<=event_limit);
    auto& b=branches;
    const auto left=[&]() noexcept {
      const auto now=clock_ns();
      return now<finish_search ? finish_search-now : uint64_t{};
    };
    // Reserve three fifths against further direct rounds and a third of
    // the remaining balance against further rounds of the alternate.
    b.stop="direct_limit";
    if (!split_path(b.direct, initial, cancel, remaining_work()/5*3, left()/5*3)) return false;
    if (b.direct.calls<menu_size) return limited(b.stop);
    panel.initial=initial;
    panel.direct=panel.endpoint=b.direct.end;
    if (handoff.donors || handoff.leader_saved) {
      b.stop="scout_limit";
      if (!remaining_work() || !left()) return limited(b.stop);
      if (!select_family(cancel)) return false;
      if (!panel.screened) return limited(b.stop);
    }
    // A cold scout may supply an independent starting topology. Otherwise
    // reverse the order on the original parent, never on a direct child.
    b.stop="alternate_limit";
    if (!split_path(b.alternate, panel.nominee ? panel.nominee : initial, cancel,
                    remaining_work()/3, left()/3, true)) return false;
    if (b.alternate.calls<menu_size) return limited(b.stop);
    b.stop="screen_limit";
    if (!remaining_work() || !left()) return limited(b.stop);
    const auto direct=b.direct.end, alternate=b.alternate.end;
    path first{}, second_path{};
    if (!join(first,root,events[direct].file,err) || !join(second_path,root,events[alternate].file,err))
      return false;
    const char* paths[]{first,second_path};
    const uint64_t prices[]{events[direct].total,events[alternate].total};
    const plateau::exchange_limits limits{.memory_bytes=bytes,.work_limit=remaining_work(),
                                         .deadline_ns=finish_search,.cancellation=cancel};
    plateau::clade_report report{};
    const auto start=clock_ns();
    b.screened=plateau::measure_clades(paths,2,prices,0,1,0,limits,report,err,true,true);
    b.screen=report.work;
    auto& last=events[event_count-1];
    last.elapsed+=clock_ns()-start;
    last.selection_work+=b.screen;
    if (!charge(b.screen)) return false;
    if (!b.screened) {
      if (err.code==errc::unsupported) err={};
      return limited(b.stop);
    }
    b.different=bool(report.different[0]&2);
    if (!b.different) { b.stop="same_partitions"; return true; }
    b.stop="exchange_limit";
    if (!remaining_work() || !left()) return limited(b.stop);
    family inputs{{direct},1};
    if (!include(inputs, alternate)) return false;
    const auto id=event_count;
    unsigned winner{};
    if (!join_family(inputs, winner, cancel)) return false;
    if (event_count==id) return limited(b.stop);
    b.exchange=id;
    events[id].direct=direct;
    if (!events[id].verified) return limited(b.stop);
    b.stop="joined_limit";
    if (!split_path(b.joined,id,cancel,0,0,false,true)) return false;
    if (!b.joined.complete) return true;
    b.stop=b.direct.complete && b.alternate.complete ? "joined" : "partial_join";
    // Ordering tied parents can change the literal chosen at the same
    // exchange price. If a productive join stalls immediately, try the
    // other order with its own full menu, subject to all three caps.
    if (prices[0]!=prices[1] || !b.joined.flat || events[id].total>=prices[0] ||
        event_count+1+menu_size>event_limit || remaining_work()<events[id].work+b.joined.work ||
        left()<events[id].elapsed+b.joined.elapsed) return true;
    family swapped{{alternate,direct},2};
    const auto retry=event_count;
    if (!join_family(swapped,winner,cancel)) return false;
    if (event_count==retry) return true;
    b.reverse_exchange=retry;
    events[retry].direct=direct;
    if (!events[retry].verified) { b.stop="reverse_exchange_limit"; return true; }
    if (!split_path(b.reversed,retry,cancel,0,0,false,true)) return false;
    if (!b.reversed.complete) b.stop="reverse_limit";
    return true;
  }

  bool founders() noexcept {
    if (clock_ns()>=finish_search) return limited("founder_window");
    compact = true;
    ogi::deadline_stop timer{};
    if (timer.start({int64_t(finish_search/second), int32_t(finish_search%second)}))
      return fail(err, errc::resource_limit, 0, "could not start founder deadline");
    const auto cancel = timer.token();
    family seeds{};
    auto& start = events[event_count++];
    start.kind = "incumbent";
    start.total = best.total;
    start.ua = best.ua;
    start.verified = true;
    if (!add_to_family(seeds, 0, best.witness)) return false;
    if (controlled() && (opts.refine || !plateau.checked)) {
      // The supplied internal labels need not be optimal. Reassign them
      // on exactly one topology before the sparse repair recurrence.
      unsigned assigned{};
      if (!join_family(seeds, assigned, cancel, 0, true)) return false;
      if (capped) return true;
      if (opts.literal_start) {
        // This is a matched restart experiment. Pay for the identical
        // chart and readback, changing only which tied input is resumed.
        if (events[assigned].total!=start.total)
          return fail(err, errc::invalid_graph, 0, "literal start requires an optimal assignment on the input tree");
      } else if (assigned) {
        start.indexed=start.explored=true;
        seeds.ids[0]=assigned;
      }
    }
    if (split()) return split_founders(seeds.ids[0], cancel);
    if (opts.arm==founder_arm::single || horizon()) {
      // Sequential control. Every checked improvement becomes the next
      // parent immediately. A complete flat cycle ends the trajectory.
      unsigned owner=seeds.ids[0];
      panel.initial=owner;
      bool flat{};
      bool measured=true;
      while (round<opts.founder_rounds) {
        ++round;
        const auto initial=owner;
        unsigned calls{};
        for (auto k : menu) {
          if (clock_ns()>=finish_search) return limited("founder_window");
          family next{{owner},1};
          if (!grow(next, owner, k, false, cancel)) return false;
          if (capped) return true;
          owner=next.ids[0];
          if (horizon() && round==1 && calls<opts.founder_horizon) {
            const auto& job=events[event_count-1];
            measured &= job.verified || string_view{job.stop}=="completed_declared_menu";
          }
          if (round==1 && ++calls==opts.founder_horizon) {
            panel.direct=owner;
            panel.measured=measured;
            panel.horizon_work=arm_work;
          }
        }
        if (owner==initial) { flat=true; break; }
      }
      if (!flat && !limited("founder_limit")) return false;
      panel.endpoint=owner;
      if (horizon() && !panel.measured) return limited("direct_incomplete");
      return !horizon() || nominate(cancel);
    }
    const auto direct=seeds.ids[0];
    if (handoff.donors>plateau::spr_donor_capacity)
      return fail(err, errc::invalid_graph, 0, "too many SPR donors");
    for (unsigned i=0; i<handoff.donors+unsigned(handoff.leader_saved); ++i) {
      if (clock_ns()>=finish_search) return limited("founder_intake");
      const auto began = clock_ns();
      const bool leader = i==handoff.donors;
      path file{};
      if (leader ? !join(file, root, "search/spr-leader.pb", err) :
          !numbered(file, root, "search/spr-donor-", i, ".pb", err, 6)) return false;
      memory_budget memory{bytes};
      joint_profile donor{memory};
      if (!profile_joint_input(file, source, false, memory, intake, donor, err))
        return limited("founder_intake");
      const unsigned id = event_count++;
      auto& e = events[id];
      e.kind = leader ? "leader" : "spr";
      e.total = donor.total;
      e.ua = donor.ua;
      e.verified = true;
      e.elapsed = clock_ns()-began;
      if (!remember(file, e.total, e.ua) || !add_to_family(seeds, id, file)) return false;
    }
    generated = seeds.count-1;
    unsigned main{};
    if (!join_family(seeds, main, cancel)) return false;
    if (live()) return live_founders(direct, main, cancel);
    // Freeze the common parent for all four independent jobs. Committing
    // each strict win immediately as the next input would lose siblings.
    while (round<opts.founder_rounds && !capped) {
      if (clock_ns()>=finish_search) return limited("founder_window");
      const unsigned end = event_count;
      if (events[main].explored && side_parent(end, main)==end) break;
      ++round;
      family next{{main},1};
      if (!events[main].explored) {
        for (auto k : menu) {
          if (clock_ns()>=finish_search) return limited("founder_window");
          if (!grow(next, main, k, false, cancel)) return false;
        }
        events[main].explored = true;
      }
      for (unsigned i=0; i<side_paths; ++i) {
        const auto side = side_parent(end, main);
        if (side==end) break;
        if (clock_ns()>=finish_search) return limited("founder_window");
        if (!grow(next, side, producer::indexed, true, cancel)) return false;
      }
      if (!join_family(next, main, cancel, main)) return false;
    }
    if (capped) return true;
    if (clock_ns()>=finish_search || !events[main].explored || side_parent(event_count, main)!=event_count)
      return limited("founder_limit");
    return true;
  }

  bool compare_founders() noexcept {
    const auto now=clock_ns(), finish=finish_search;
    if (now>=finish) return limited("founder_window");
    finish_search-=(finish-now)/6;
    const bool success=founders();
    finish_search=finish;
    if (!success || !event_count) return success;
    if (clock_ns()>=finish_search || opts.founder_work<5) return limited("founder_audit_limit");
    // Measure both trajectories against their original parent. Rebuild
    // from the immutable checked files, including unselected siblings.
    static_assert(event_limit<=64);
    path files[event_limit]{};
    const char* inputs[event_limit]{};
    uint64_t scores[event_limit]{};
    unsigned ids[event_limit]{}, n{}, winner{};
    for (unsigned i=0; i<event_count; ++i) if (events[i].verified) {
      if (!join(files[n], root, events[i].file, err)) return false;
      inputs[n]=files[n];
      scores[n]=events[i].total;
      ids[n]=i;
      if (scores[n]<scores[winner]) winner=n;
      ++n;
    }
    ogi::deadline_stop timer{};
    if (timer.start({int64_t(finish_search/second), int32_t(finish_search%second)}))
      return fail(err, errc::resource_limit, 0, "could not start founder audit deadline");
    const plateau::exchange_limits limits{.memory_bytes=bytes, .work_limit=opts.founder_work/5,
                                         .deadline_ns=finish_search, .cancellation=timer.token()};
    plateau::clade_report report{};
    audited=plateau::measure_clades(inputs, n, scores, 0, winner, 0, limits, report, err,
                                    live() || horizon() || split(), guarded());
    audit_work=report.work;
    if (!audited) {
      if (err.code==errc::unsupported) err={};
      return limited("founder_audit_limit");
    }
    novel=report.novel;
    productive=report.productive;
    retained=report.retained;
    novel_partitions=report.novel_partitions;
    productive_partitions=report.productive_partitions;
    retained_partitions=report.retained_partitions;
    for (unsigned i=0; i<n; ++i) {
      if (guarded()) {
        auto& e=events[ids[i]];
        if (e.round && string_view{e.kind}=="exchange")
          for (unsigned k=0; k<i; ++k)
            if (ids[k]==e.direct) e.different=bool(report.different[i]&(uint64_t{1}<<k));
      }
      events[ids[i]].introduced=report.introduced[i];
      events[ids[i]].survived=report.survived[i];
      events[ids[i]].introduced_partitions=report.introduced_partitions[i];
      events[ids[i]].survived_partitions=report.survived_partitions[i];
    }
    return true;
  }

  bool run_experiment() noexcept {
    if (controlled()) return compare_founders() && ablate();
    return founders() && polish();
  }

  void report_experiment(io::json_writer& j) const noexcept {
    if (controlled()) {
      j.key("trajectory").object()
        .field("arm", opts.arm==founder_arm::single ? "single" :
                      opts.arm==founder_arm::diverse ? "diverse" : guarded() ? "protected" :
                      live() ? "live" : horizon() ? "horizon" : split() ? "split" : "all")
        .field("work_limit", opts.founder_work+(horizon() ? opts.family_work : 0))
        .field("work", arm_work).field("audit_work", audit_work)
        .field("process_cpu_ns", cpu_ns()-cpu_start).field("drift_eligible", !opts.refine)
        .field("leader_drift", handoff.leader_drift).field("audited", audited);
      if (opts.literal_start) j.field("literal_start", true);
      if (opts.probe_guide != probe_policy::off) {
        const auto mode = opts.probe_guide;
        j.field("probe_guide", mode == probe_policy::lexical ? "lexical" :
                              mode == probe_policy::marginal ? "marginal" :
                              mode == probe_policy::shadow ? "shadow" : "conditional");
      }
      if (audited) j.field("novel_clades", novel).field("productive_clades", productive)
                    .field("retained_clades", retained);
      if ((live() || horizon() || split()) && audited) j.field("novel_partitions", novel_partitions)
          .field("productive_partitions", productive_partitions).field("retained_partitions", retained_partitions);
      j.end();
    }
    if (split()) {
      const auto& b=branches;
      j.key("split").object().field("stop",b.stop).field("nominee",panel.nominee)
        .field("scout_screen_work",panel.screen).field("screen_work",b.screen)
        .field("screened",b.screened).field("partitions_differ",b.different)
        .field("exchange",b.exchange).field("reverse_exchange",b.reverse_exchange);
      const auto trace=[&](const char* name, const split_search::path& run) {
        j.key(name).object().field("complete",run.complete).field("flat",run.flat)
          .field("calls",run.calls).field("work_limit",run.allowance).field("work",run.work)
          .field("continuation_work_limit",run.continuation_work).field("continuation_window_ns",run.continuation_ns)
          .field("window_ns",run.window).field("wall_ns",run.elapsed);
        if (run.first) j.field("start",run.start).field("first",run.first)
          .field("end",run.end).field("total",events[run.end].total).field("actual_UA",events[run.end].ua);
        j.end();
      };
      trace("direct",b.direct);
      trace("alternate",b.alternate);
      trace("joined",b.joined);
      trace("reversed",b.reversed);
      j.end();
    }
    if (horizon()) {
      const auto& c=panel;
      const auto paid=c.activated ? c.direct_work : arm_work;
      j.key("family").object().field("horizon", opts.founder_horizon).field("stop", c.stop)
        .field("selection", opts.replace_rule ? "replace_rule" : long_search() ? "direct_overlap" : "private_forecast")
        .field("direct_novel", c.direct_novel)
        .field("direct_limit", opts.founder_work-opts.founder_work/5).field("direct_work", paid)
        .field("work_limit", opts.family_work).field("work", arm_work-paid)
        .field("direct_measured", c.measured).field("screened", c.screened)
        .field("screen_work", c.screen).field("nominee", c.nominee).field("forecast", c.forecast)
        .field("assignment", c.assignment).field("lease", c.lease);
      if (c.measured) j.field("direct_start", c.initial).field("direct", c.direct)
        .field("direct_total", events[c.direct].total).field("direct_horizon_work", c.horizon_work);
      if (c.activated) j.field("endpoint", c.endpoint).field("endpoint_total", events[c.endpoint].total);
      if (opts.replace_rule) {
        const auto& r=c.replacement;
        j.key("replacement").object().field("rank",opts.replace_rule)
          .field("alternatives",r.alternatives).field("contracted_changes",r.contracted_changes)
          .field("contracted_change",r.contracted_change).field("leaves",r.leaves)
          .field("cover_hash",r.cover_hash).field("original_arity",r.original_arity)
          .field("donor_arity",r.donor_arity).field("original_contracted",r.original_contracted)
          .field("donor_contracted",r.donor_contracted).end();
      }
      const auto trace=[&](const char* name, const comparison::path& run) {
        j.key(name).object().field("complete", run.complete).field("calls", run.calls).field("work", run.work);
        if (run.first) j.field("start", run.start).field("first", run.first)
          .field("end", run.end).field("total", events[run.end].total).field("actual_UA", events[run.end].ua);
        j.end();
      };
      trace("literal", c.literal);
      trace("normalized", c.normalized);
      j.key("inputs").array();
      for (unsigned i=0; i<c.count; ++i) {
        const auto& f=c.inputs[i];
        j.object().field("id", f.id).field("total", f.total).field("actual_UA", f.ua)
          .field("distinct", f.distinct).field("private_partitions", f.unique)
          .field("novel_partitions", f.novel).field("direct_overlap", f.overlap)
          .field("forecast", f.forecast>0 ? uint64_t(f.forecast) : uint64_t{}).end();
      }
      j.end().end();
    }
    if (guarded()) {
      j.key("protected_rounds").array();
      for (unsigned i=0; i<checkpoint_count; ++i) {
        const auto& c=checkpoints[i];
        j.object().field("round", i+1).field("direct", c.direct).field("work_at", c.at)
          .field("direct_measured_work", c.measured).field("direct_measured_ns", c.elapsed)
          .field("direct_reserve_work", c.reserve).field("direct_reserve_ns", c.reserved_ns)
          .field("side_work", c.side_work).field("disposition", c.disposition).end();
      }
      j.end();
    }
    if (opts.ablation_work) {
      const auto required=frozen_exchange ? events[frozen_exchange].parents.count : 0u;
      const bool complete=required && attempts==required && omissions[attempts-1].result.verified;
      j.key("ablation").object().field("work_limit", opts.ablation_work).field("work", omitted_work)
        .field("exchange", frozen_exchange).field("complete", complete).key("steps").array();
      for (unsigned i=0; i<attempts; ++i) {
        const auto& o=omissions[i];
        const auto& r=o.result;
        j.object().field("omitted", o.parent).field("verified", r.verified).field("stop", r.stop)
          .field("work", r.work).field("wall_ns", o.elapsed);
        if (r.verified) j.field("path", o.file).field("total", r.total).field("actual_UA", r.ua);
        j.end();
      }
      j.end();
      j.end();
    }
    if (opts.founders || controlled()) {
      j.key("founders").object().field("rounds", round).field("round_limit", opts.founder_rounds)
        .field("scouts", handoff.scout_donors).field("tied_scouts", handoff.tied_donors)
        .field("stalled_scouts", handoff.stalled_donors).key("events").array();
      uint64_t cumulative{}, cheapest=UINT64_MAX;
      for (unsigned i=0; i<event_count; ++i) {
        const auto& e = events[i];
        j.object().field("id", i).field("round", e.round).field("kind", e.kind)
          .field("side", e.side).field("stop", e.stop).field("verified", e.verified)
          .field("work", e.work).field("publication_work", e.publication).field("wall_ns", e.elapsed)
          .field("quotes", e.quotes).field("products", e.products).field("portfolio_members", e.members)
          .field("carrier", e.carrier).field("first_site", unsigned(e.first)).field("second_site", unsigned(e.second))
          .key("parents").array();
        for (unsigned p=0; p<e.parents.count; ++p) j.number(e.parents.ids[p]);
        j.end();
        if (controlled()) {
          cumulative+=e.work+e.publication+e.selection_work;
          if (e.verified && e.total<cheapest) cheapest=e.total;
          j.field("selection_work", e.selection_work).field("considered", e.considered)
            .field("marginal_clades", e.marginal).field("work_at", cumulative).field("best_at", cheapest);
          if (opts.probe_guide != probe_policy::off && e.guide.work) {
            const auto& n = e.guide.nominations;
            j.field("probe_candidates", n.candidates).field("probes", n.probes)
              .field("probe_sites", n.sites).field("probe_fingerprint", n.fingerprint)
              .field("guided_paths", e.guide.paths).field("guided_seeds", e.guide.seeds)
              .field("first_path_site", e.guide.first_path_site);
          }
          if (audited && e.verified) j.field("introduced_clades", e.introduced)
                                     .field("surviving_clades", e.survived);
          if (live() || horizon() || split()) {
            j.field("marginal_partitions", e.marginal_partitions)
              .field("alternative_partitions", e.alternatives);
            if (e.round && string_view{e.kind}=="exchange") j.field("direct", e.direct);
            if (guarded() && e.round && (e.side || string_view{e.kind}=="exchange")) {
              const auto& c=checkpoints[e.round-1];
              j.field("direct_measured_work", c.measured).field("direct_reserve_work", c.reserve)
                .field("direct_reserve_ns", c.reserved_ns);
            }
            if (guarded() && string_view{e.kind}=="exchange") {
              j.key("pruned").array();
              for (unsigned p=0; p<e.pruned.count; ++p) j.number(e.pruned.ids[p]);
              j.end().key("private_partitions").array();
              for (unsigned p=0; p<e.parents.count; ++p) j.number(e.private_partitions[p]);
              j.end();
              if (e.round && e.verified) {
                j.field("tied_direct", e.total==events[e.direct].total);
                if (audited) j.field("different_topology", e.different);
              }
            }
            if (audited && e.verified) j.field("introduced_partitions", e.introduced_partitions)
              .field("surviving_partitions", e.survived_partitions);
          }
        }
        if (e.verified) j.field("path", e.file).field("duplicate", e.duplicate)
          .field("total", e.total).field("actual_UA", e.ua);
        j.end();
      }
      j.end().end();
    }
  }
