// Include neutral resolutions in the founder comparison. Steering still
// uses the contracted profile. Neither key proves equality.
struct scout_profile {
  buffer<uint64_t> clades{};
  bool enabled{}, scout{}, tied{}, stalled{};

  bool begin(memory_budget& memory, size_t count, error& err) noexcept {
    if (!enabled) return true;
    clades=buffer<uint64_t>{memory};
    return clades.reserve(count,err);
  }

  bool observe(const graph& tree, auto& nodes, uint64_t id, error& err) noexcept {
    if (!enabled) return true;
    auto& row=nodes[size_t(id)];
    if (row.children>1 && !clades.push(row.cover,err)) return false;
    if (id!=tree.root) {
      const auto parent=tree.edges[tree.incoming[tree.nodes[id].incoming_begin]].parent;
      nodes[size_t(parent)].cover^=row.cover;
    }
    return true;
  }

  void finish(uint64_t& work) noexcept {
    if (!enabled) return;
    (void)ogi::fallible_sort_u64(clades.data(),clades.size(),
      [](void*,uint64_t a,uint64_t b,int& order) noexcept {order=a<b?-1:a>b?1:0;return true;},nullptr);
    work+=clades.size();
  }

  bool copy(const scout_profile& source, memory_budget& cache, error& err) noexcept {
    if (!source.enabled) return true;
    clades=buffer<uint64_t>{cache};
    if (!clades.resize(source.clades.size(),err)) return false;
    if (source.clades.size())
      ogi::span<uint64_t>{clades.data(),clades.size()}.copy_from(
          ogi::span<const uint64_t>{source.clades.data(),source.clades.size()});
    enabled=true;
    return true;
  }

  void mark(bool leader, bool improved, bool stopped) noexcept {
    scout=enabled&&!leader;
    tied=scout&&!improved;
    stalled=scout&&stopped;
  }

  // Keep one close parent, then favor unused coverage among checked scouts.
  static bool choose(const auto& entries, const uint64_t* nearest, size_t n, size_t i, size_t& pick) noexcept {
    if (pick==no_slot) return false;
    const auto& trial=entries[i].profile.trial;
    if (trial.scout!=entries[pick].profile.trial.scout) {
      if (trial.scout) pick=i;
      return true;
    }
    if (n && nearest[i]!=nearest[pick]) {
      if (nearest[i]>nearest[pick]) pick=i;
      return true;
    }
    return false;
  }

  void count(plateau_spr_report& report) const noexcept {
    report.scout_donors+=scout;
    report.tied_donors+=tied;
    report.stalled_donors+=stalled;
  }

  void log(ogi::io::json_writer& record) const noexcept {
    if (enabled) record.field("scout",scout).field("tied",tied)
        .field("stalled",stalled).field("raw_clades",clades.size());
  }
};
