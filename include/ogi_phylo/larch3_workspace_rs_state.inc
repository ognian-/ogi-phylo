// Private RS declarations included inside the workspace class.
  friend struct detail::conditional_plan_access;
  // One concrete budget owner per newly built immutable RS backing. Aliases
  // reuse its budget; holders outlive named slots and are counted once.
  struct rs_budget_holder {
    memory_budget budget;
    rs_budget_holder* next{};
    uint64_t leases{};
    explicit rs_budget_holder(uint64_t bytes,rs_budget_holder* tail) noexcept:budget{bytes},next{tail}{}
  };
  struct rs_part_bank_owner;
  struct rs_locus_round_cache;
  struct rs_locus_round_state;
  memory_budget* rs_fold_backing_budget(const rs_fold&,error&) const noexcept;
  struct rs_spr_session_owner;
  struct rs_local_spr_session_owner;
  struct rs_descent_session_owner;
  struct rs_chart_session_owner;
  struct rs_chart_builder_owner;
  struct rs_conditional_chart_builder_owner;
  struct rs_conditional_chart_session_owner;
  struct rs_local_domain_owner;
  rs_budget_holder* rs_budgets_{};
  rs_part_bank_owner* part_bank_{};
  rs_spr_session_owner* spr_session_{};
  uint64_t spr_session_generation_{1};
  rs_local_spr_session_owner* local_spr_session_{};
  uint64_t local_spr_session_generation_{1};
  rs_descent_session_owner* descent_session_{};
  uint64_t descent_session_generation_{1};
  rs_chart_session_owner* chart_session_{};
  uint64_t chart_session_generation_{1};
  rs_chart_builder_owner* chart_builder_{};
  rs_conditional_chart_builder_owner* conditional_chart_builder_{};
  rs_conditional_chart_session_owner* conditional_chart_session_{};
  rs_local_domain_owner* local_domain_{};
  uint64_t local_domain_generation_{1};
  const char* rs_local_domain_name() const noexcept;
  bool valid_rs_local_domain(rs_local_domain_handle,error&) const noexcept;
  bool rs_local_domain_uses_budget(const memory_budget*) const noexcept;
  void clear_rs_local_domain() noexcept;
  bool allocate_rs_local_domain_owner(const char*,rs_local_domain_owner*&,error&) noexcept;
  bool describe_rs_local_domain(resident_rs_local_domain_report&,error&) const noexcept;
  bool begin_rs_local_experiment_impl(const char*,const char*,const rs_conditional_port_spec*,
      const detail::conditional_preorder_spec*,size_t,rs_chart_band,uint64_t primary,uint64_t seed,
      rs_locus_trajectory_limits,rs_local_domain_allowances,rs_local_domain_handle&,
      resident_rs_local_domain_report&,error&) noexcept;
  bool begin_rs_local_experiment_from_fold_impl(const char*,rs_fold_handle,const rs_conditional_port_spec*,
      const detail::conditional_preorder_spec*,size_t,rs_chart_band,uint64_t primary,uint64_t seed,
      rs_locus_trajectory_limits,rs_local_domain_allowances,rs_local_domain_handle&,
      resident_rs_local_domain_report&,error&,const rs_scaffold_nni_spec* =nullptr,
      const rs_scaffold_nni_limits* =nullptr,rs_local_scaffold_metrics* =nullptr,bool rooted_spr=false) noexcept;
  bool prepare_rs_local_domain_source(rs_conditional_chart_builder_handle,rs_fold_handle,
      const rs_conditional_chart_builder*&,const rs_fold*&,uint64_t& primary_cut,buffer<uint64_t>& protected_cuts,
      memory_budget& query,rs_context_limits& kernel,uint64_t max_operation_work,uint64_t& work,bool& cancelled,error&) const noexcept;
  bool collect_rs_local_retirement_roots(buffer<const rs_fold*>&,memory_budget&,rs_context_limits,
      uint64_t& work,bool& cancelled,error&) const noexcept;
  bool collect_rs_local_conditional_roots(buffer<const rs_fold*>&,memory_budget&,rs_context_limits,
      uint64_t& work,bool& cancelled,error&) const noexcept;
  bool begin_rs_conditional_chart_builder_impl(const char*,rs_part_bank_handle,
      const rs_conditional_port_spec*,const detail::conditional_preorder_spec*,size_t,
      rs_chart_band,rs_part_family_limits,rs_conditional_chart_builder_handle&,
      resident_rs_conditional_builder_report&,error&) noexcept;
  bool restore_rs_conditional_chart_builder_impl(const char*,rs_part_bank_handle,
      const rs_conditional_port_spec*,const detail::conditional_preorder_spec*,size_t,
      rs_chart_band,const char*,rs_chart_persistence_limits,rs_conditional_chart_builder_handle&,
      resident_rs_conditional_persistence_report&,error&,bool accumulation=false,
      rs_conditional_accumulation_info* stream_output=nullptr) noexcept;
  bool restore_rs_conditional_chart_session_impl(const char*,rs_part_bank_handle,
      const rs_conditional_port_spec*,const detail::conditional_preorder_spec*,size_t,
      rs_chart_band,const char*,rs_chart_persistence_limits,rs_conditional_chart_session_handle&,
      resident_rs_conditional_persistence_report&,error&) noexcept;
  uint64_t chart_builder_generation_{1};
  void clear_rs_chart_builder() noexcept;
  const char* rs_chart_builder_name() const noexcept;
  const char* rs_conditional_chart_builder_name() const noexcept;
  const char* rs_conditional_chart_session_name() const noexcept;
  void clear_rs_conditional_chart_builder() noexcept;
  void clear_rs_conditional_chart_session() noexcept;
  bool valid_rs_conditional_chart_builder(rs_conditional_chart_builder_handle,error&) const noexcept;
  bool valid_rs_conditional_chart_session(rs_conditional_chart_session_handle,error&) const noexcept;
  bool describe_rs_conditional_chart_session(resident_rs_conditional_session_report&,error&) const noexcept;
  uint64_t rs_conditional_chart_session_reserved_bytes() const noexcept;
  uint64_t rs_conditional_chart_session_owned_bytes() const noexcept;
  uint64_t rs_conditional_chart_session_peak_bytes() const noexcept;
  bool rs_conditional_chart_session_uses_budget(const memory_budget*) const noexcept;
  bool valid_rs_chart_builder(rs_chart_builder_handle,error&) const noexcept;
  bool copy_rs_chart_builder_sources(rs_part_bank_handle,const rs_fold**,size_t,size_t&,error&) const noexcept;
  bool clamp_rs_chart_builder_source_limits(rs_part_bank_handle,rs_part_family_limits&,error&) const noexcept;
  bool begin_rs_chart_builder_search_impl(const char*,const rs_chart_builder&,rs_part_bank_handle,
      rs_chart_band,rs_chart_session_limits,rs_chart_session_handle&,
      resident_rs_chart_session_report&,rs_chart_builder_search_metrics&,error&) noexcept;
  void clear_rs_chart_session() noexcept;
  const char* rs_chart_session_name() const noexcept;
  uint64_t rs_chart_session_reserved_bytes() const noexcept;
  uint64_t rs_chart_session_owned_bytes() const noexcept;
  uint64_t rs_chart_session_peak_bytes() const noexcept;
  bool rs_chart_session_uses_budget(const memory_budget*) const noexcept;
  bool valid_rs_chart_session(rs_chart_session_handle,error&) const noexcept;
  bool describe_rs_chart_session(resident_rs_chart_session_report&,error&) const noexcept;
  bool begin_rs_chart_session_impl(const char*,rs_part_bank_handle,rs_chart_band,rs_chart_session_limits,
      rs_chart_session_handle&,resident_rs_chart_session_report&,error&,sampling_executor*,
      uint32_t,rs_chart_execution_metrics*,uint64_t) noexcept;
  void clear_rs_descent_session() noexcept;
  const char* rs_descent_session_name() const noexcept;
  uint64_t rs_descent_session_reserved_bytes() const noexcept;
  uint64_t rs_descent_session_owned_bytes() const noexcept;
  uint64_t rs_descent_session_peak_bytes() const noexcept;
  bool valid_rs_descent_session(rs_descent_session_handle,error&) const noexcept;
  bool describe_rs_descent_session(resident_rs_descent_session_report&,error&) const noexcept;
  void clear_rs_spr_session() noexcept;
  const char* rs_spr_session_name() const noexcept;
  uint64_t rs_spr_session_reserved_bytes() const noexcept;
  uint64_t rs_spr_session_owned_bytes() const noexcept;
  uint64_t rs_spr_session_peak_bytes() const noexcept;
  bool valid_rs_spr_session(rs_spr_session_handle,error&) const noexcept;
  bool describe_rs_spr_session(resident_rs_spr_session_report&,error&) const noexcept;
  void clear_rs_local_spr_session() noexcept;
  const char* rs_local_spr_session_name() const noexcept;
  bool rs_local_spr_session_uses_budget(const memory_budget*) const noexcept;
  bool valid_rs_local_spr_session(rs_local_spr_session_handle,error&) const noexcept;
  bool describe_rs_local_spr_session(resident_rs_local_spr_session_report&,error&) const noexcept;
  bool initialize_rs_local_spr_session(const char*,const rs_local_spr&,uint64_t,
      rs_local_spr_search_limits,rs_local_spr_session_handle&,
      resident_rs_local_spr_session_report&,error&) noexcept;
  uint64_t part_bank_generation_{1};
  void clear_rs_part_bank() noexcept;
  const char* rs_part_bank_name() const noexcept;
  uint64_t rs_part_bank_reserved_bytes() const noexcept;
  uint64_t rs_part_bank_owned_bytes() const noexcept;
  uint64_t rs_part_bank_peak_bytes() const noexcept;
  void reclaim_rs_budgets() noexcept;
  struct conditional_accumulation_batch;
  bool describe_conditional_accumulation_bank(rs_part_bank_handle,detail::conditional_bank_binding&,error&) const noexcept;
  bool accumulate_rs_part_bank_chart_selected(rs_part_bank_handle,uint64_t,uint64_t,uint64_t,uint64_t,uint64_t,
      rs_context_limits,resident_rs_part_bank_accumulate_report&,error&,rs_part_bank_accumulate_trace*,
      resident_rs_part_bank_preserving_report*,rs_part_bank_preserving_trace*,conditional_accumulation_batch* = nullptr) noexcept;
  bool create_rs_part_display_selected(const char*,rs_fold_handle,uint64_t,const byte_view*,
      rs_fold_handle,rs_fold_handle,uint64_t,uint64_t,rs_part_family_limits,
      rs_fold_handle&,resident_rs_part_display_report&,error&) noexcept;
  bool create_rs_part_joint_selected(const char*,rs_fold_handle,uint64_t,const byte_view*,
      const rs_fold_handle*,size_t,rs_part_family_limits,rs_part_joint_limits,
      rs_fold_handle&,resident_rs_part_joint_report&,error&) noexcept;
  bool create_rs_part_bank_pair_bnb(const char*,rs_part_bank_handle,rs_part_anchor_selector,rs_part_joint_limits,
      rs_fold_handle&,resident_rs_part_bank_pair_report&,error&) noexcept;
  bool prepare_rs_part_bank_owner(const char*,const rs_fold&,uint64_t,rs_part_family_limits,rs_part_bank_mode,
      memory_budget&,rs_context_limits,rs_part_bank_owner*&,resident_rs_part_bank_report&,error&) noexcept;
  struct rs_sampled_prepared {rs_part_bank_owner* bank{};rs_fold* fold{};memory_budget* output{};};
  // Search-frame-only authority. The borrowed pin stays live during the
  // child call; metrics are owned values, never a pointer into its report.
  struct rs_search_seed_witness {
    const rs_fold* source{};rs_score_metrics verification{};
    rs_round_seed_authority origin{rs_round_seed_authority::fresh};
  };
  rs_sampled_search_outcome create_rs_sampled_search_selected(const char*,rs_fold_handle,uint64_t,uint64_t,
      uint64_t,uint64_t,uint64_t,rs_part_joint_limits,const rs_sampled_search_cursor*,rs_fold_handle&,
      resident_rs_sampled_search_report&,error&) noexcept;
  rs_local_spr_outcome create_rs_locus_search_selected(const char*,rs_fold_handle,
      rs_conditional_chart_builder_handle,rs_part_anchor_selector,uint64_t,uint64_t,
      rs_local_spr_search_limits,rs_fold_handle&,resident_rs_locus_search_report&,
      resident_rs_locus_round_report*,error&,bool protected_mode=false) noexcept;
  rs_local_spr_outcome execute_rs_locus_round(rs_locus_round_state&,uint64_t,uint64_t,uint64_t,
      rs_local_spr_search_limits,resident_rs_locus_search_report&,resident_rs_locus_round_report*,error&,
      bool protected_mode) noexcept;
  bool prepare_rs_sampled_round(const char*,const rs_fold&,uint64_t,uint64_t,uint64_t,uint64_t,
      rs_part_joint_limits,rs_sampled_prepared&,resident_rs_sampled_round_report&,error&,
      const rs_search_seed_witness* seed_witness=nullptr) noexcept;
  bool create_rs_part_bank_round_selected(const char*,rs_part_bank_owner&,rs_part_bank_handle,uint64_t,uint64_t,
      rs_part_joint_limits,rs_fold_handle&,resident_rs_part_bank_round_report&,bool install_bank,bool continued,error&,
      rs_sampled_prepared* detached=nullptr,const rs_search_seed_witness* seed_witness=nullptr) noexcept;
