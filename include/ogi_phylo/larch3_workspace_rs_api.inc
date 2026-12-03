// Private RS API included inside the workspace class.
  // Direct original raw-observation TREE only, native-multiway policy. Private
  // observations and scratch retire before return; no witness/export claim.
  bool rs_score(object_handle source,rs_limits,resident_rs_score_report&,error&) noexcept;
  // Typed scientific folds share the existing16 named slots and reservations.
  // Graph-only APIs reject them; each successful fold owns all observations.
  bool create_rs_fold(const char* destination,object_handle source,rs_limits,
                      rs_fold_handle&,resident_rs_fold_report&,error&) noexcept;
  bool create_rs_fold(const char* destination,object_handle source,rs_normalization,rs_limits,
                      rs_fold_handle&,resident_rs_fold_report&,error&) noexcept;
  bool lookup_rs_fold(const char*,rs_fold_handle&,error&) const noexcept;
  const rs_fold* rs_fold_view(rs_fold_handle,error&) const noexcept;
  bool drop_rs_fold(rs_fold_handle,error&) noexcept;
  bool inspect_rs_fold(rs_fold_handle,rs_fold_metrics&,error&) const noexcept;
  bool rs_score(rs_fold_handle,rs_limits,resident_rs_score_report&,error&) noexcept;
  // O(1) payload share, with one extra named wrapper and no new private
  // reservation; ordinary slot/budget accounting still runs. A native alias
  // from a borrowed view remains bounded
  // by this workspace's lifetime, including after its named source retires.
  bool share_rs_fold(const char* destination,rs_fold_handle source,rs_fold_handle&,
                     resident_rs_share_report&,error&) noexcept;
  bool share_rs_part_bank_carrier(const char* destination,rs_part_bank_handle,rs_fold_handle&,
      resident_rs_bank_carrier_report&,error&) noexcept;
  bool compatible_rs_folds(rs_fold_handle left,rs_fold_handle right,rs_limits,
                           resident_rs_compat_report&,error&) noexcept;
  // Root partitions merge only when their canonical child clades agree.
  // Unchanged subtrees retain their immutable parent backings; output records
  // and synchronous compatibility scratch have separate private limits.
  bool union_rs_folds(const char* destination,rs_fold_handle left,rs_fold_handle right,
                      rs_union_limits,rs_fold_handle&,resident_rs_union_report&,error&) noexcept;
  bool create_rs_optimized(const char* destination,rs_fold_handle source,rs_joint_limits,
      rs_fold_handle&,resident_rs_optimize_report&,error&) noexcept;
  bool create_rs_spr_swept(const char* destination,rs_fold_handle source,rs_spr_limits,
      rs_fold_handle&,resident_rs_spr_report&,error&) noexcept;
  // Returns true for a published retained checkpoint as well as convergence;
  // report.descent distinguishes incomplete resource stops from completion.
  bool create_rs_spr_descent(const char* destination,rs_fold_handle source,rs_spr_descent_limits,
      rs_fold_handle&,resident_rs_spr_descent_report&,error&) noexcept;
  // One resident full-pattern search. Names and generations are independent
  // of graph slots; retiring the named source does not revoke its owning pin.
  // Limits freeze at begin. Advance yields only after whole cut batches and
  // never refuels cumulative work. Finish consumes and freshly verifies the
  // complete winner, or publishes the verified seed as explicitly incomplete.
  bool begin_rs_spr_session(const char*,rs_fold_handle,rs_spr_limits,
      rs_spr_session_handle&,resident_rs_spr_session_report&,error&) noexcept;
  bool lookup_rs_spr_session(const char*,rs_spr_session_handle&,error&) const noexcept;
  bool advance_rs_spr_session(rs_spr_session_handle,uint64_t,
      resident_rs_spr_session_report&,error&) noexcept;
  bool advance_rs_spr_session_parallel(rs_spr_session_handle,uint64_t,uint32_t workers,
      resident_rs_spr_parallel_report&,error&) noexcept;
  bool inspect_rs_spr_session(rs_spr_session_handle,resident_rs_spr_session_report&,error&) const noexcept;
  bool finish_rs_spr_session(const char*,rs_spr_session_handle,rs_fold_handle&,
      resident_rs_spr_session_report&,error&) noexcept;
  bool drop_rs_spr_session(rs_spr_session_handle,error&) noexcept;
  bool checkpoint_rs_spr_session(rs_spr_session_handle,const char*,rs_spr_persistence_limits,
      resident_rs_spr_persistence_report&,error&) noexcept;
  bool restore_rs_spr_session(const char*,rs_fold_handle,const char*,rs_spr_persistence_limits,
      rs_spr_session_handle&,resident_rs_spr_persistence_report&,error&) noexcept;
  // One lazy resident full-pattern descent controller, mutually exclusive with
  // the single-sweep facade. Two linked output budget holders survive drop
  // while any finished fold alias is live; QUERY belongs only to this owner.
  bool begin_rs_descent_session(const char*,rs_fold_handle,rs_spr_descent_limits,
      rs_descent_session_handle&,resident_rs_descent_session_report&,error&) noexcept;
  bool lookup_rs_descent_session(const char*,rs_descent_session_handle&,error&) const noexcept;
  bool advance_rs_descent_session(rs_descent_session_handle,uint64_t,
      resident_rs_descent_session_report&,error&) noexcept;
  bool advance_rs_descent_session_parallel(rs_descent_session_handle,uint64_t,uint32_t workers,
      resident_rs_descent_parallel_report&,error&) noexcept;
  bool inspect_rs_descent_session(rs_descent_session_handle,resident_rs_descent_session_report&,error&) const noexcept;
  bool finish_rs_descent_session(const char*,rs_descent_session_handle,rs_fold_handle&,
      resident_rs_descent_session_report&,error&) noexcept;
  bool drop_rs_descent_session(rs_descent_session_handle,error&) noexcept;
  bool checkpoint_rs_descent_session(rs_descent_session_handle,const char*,rs_spr_persistence_limits,
      resident_rs_descent_persistence_report&,error&) const noexcept;
  bool restore_rs_descent_session(const char*,rs_fold_handle,const char*,rs_spr_persistence_limits,
      rs_descent_session_handle&,resident_rs_descent_persistence_report&,error&) noexcept;
  // One lazy resident chart owner; distinct domain/query and two persistent
  // output holders. The original bank may retire after immutable pinning.
  bool begin_rs_conditional_chart_builder(const char*,rs_part_bank_handle,
      const rs_conditional_port_spec*,size_t,rs_chart_band,rs_part_family_limits,
      rs_conditional_chart_builder_handle&,resident_rs_conditional_builder_report&,error&) noexcept;
  // A separate local owner. A null SOURCE.owner explicitly selects the paired
  // BANK carrier; a supplied source must have that exact current backing.
  bool begin_rs_local_domain(const char*,rs_conditional_chart_builder_handle,rs_fold_handle,uint64_t seed,
      rs_locus_trajectory_limits,rs_local_domain_allowances,rs_local_domain_handle&,
      resident_rs_local_domain_report&,error&) noexcept;
  // Fresh closed-clade PLAN from a directly loaded original raw TREE, carved
  // before its declared binary normalization. Legacy small and named fresh
  // policies retain their existing geometry and explicit cumulative W/P/J.
  // Construction/normalization/bootstrap/whole checks are charged to new W;
  // no file or persistence work is introduced. No eligible proper part is an
  // honest completed no_ports construction and refuses domain publication.
  // The staged construction and domain own every source observation and the
  // original display/clade binding. The source graph may retire after success.
  // A prior owner stays live until successful atomic replacement; failed
  // staging preserves it and reports actual spent work on the new history.
  bool begin_rs_local_carved_experiment(const char* name,object_handle original,
      rs_normalization,rs_chart_band,uint64_t seed,rs_locus_trajectory_limits policy,
      rs_local_domain_allowances,rs_local_domain_handle&,rs_local_construction_metrics&,
      resident_rs_local_domain_report&,error&) noexcept;
  // A separately admitted moderate experiment, bootstrapped from a fixed PB.
  // PRIMARY is an actual freshly loaded carrier node ID, never a preorder.
  bool begin_rs_local_experiment(const char* name,const char* pb_path,const rs_conditional_port_spec* plan,
      size_t plan_count,rs_chart_band band,uint64_t primary,uint64_t seed,rs_locus_trajectory_limits policy,
      rs_local_domain_allowances,rs_local_domain_handle&,resident_rs_local_domain_report&,error&) noexcept;
  bool begin_rs_local_experiment_preorder(const char* name,const char* pb_path,
      const detail::conditional_preorder_spec* plan,size_t plan_count,rs_chart_band band,uint64_t primary,
      uint64_t seed,rs_locus_trajectory_limits policy,rs_local_domain_allowances,rs_local_domain_handle&,
      resident_rs_local_domain_report&,error&) noexcept;
  // Fresh carrier-only experiment from a named immutable owning fold. All
  // transitive source providers remain leased until the new owner retires.
  // An existing local owner remains live throughout staging; only successful
  // validation replaces it and invalidates its handle. Failure preserves it
  // exactly, while the returned report debits the attempted new experiment.
  // Explicit allowances belong to the new history; no old policy, pruning,
  // RNG, trials, or additional allowance is inferred from the source owner.
  bool begin_rs_local_experiment_from_fold(const char* name,rs_fold_handle source,
      const rs_conditional_port_spec* plan,size_t plan_count,rs_chart_band band,uint64_t primary,
      uint64_t seed,rs_locus_trajectory_limits,rs_local_domain_allowances,rs_local_domain_handle&,
      resident_rs_local_domain_report&,error&) noexcept;
  bool begin_rs_local_experiment_from_fold_preorder(const char* name,rs_fold_handle source,
      const detail::conditional_preorder_spec* plan,size_t plan_count,rs_chart_band band,uint64_t primary,
      uint64_t seed,rs_locus_trajectory_limits,rs_local_domain_allowances,rs_local_domain_handle&,
      resident_rs_local_domain_report&,error&) noexcept;
  // Explicit new-domain scaffold search. Coordinates are native source node
  // IDs; old local-domain protection and search history are not inferred.
  bool begin_rs_local_scaffold_experiment(const char* name,rs_fold_handle source,
      rs_scaffold_nni_spec,const rs_conditional_port_spec* plan,size_t plan_count,rs_chart_band,
      uint64_t primary,uint64_t seed,rs_locus_trajectory_limits,rs_local_domain_allowances,
      rs_scaffold_nni_limits,rs_local_domain_handle&,resident_rs_local_scaffold_report&,error&) noexcept;
  bool begin_rs_local_scaffold_spr_experiment(const char* name,rs_fold_handle source,
      rs_scaffold_spr_spec,const rs_conditional_port_spec* plan,size_t plan_count,rs_chart_band,
      uint64_t primary,uint64_t seed,rs_locus_trajectory_limits,rs_local_domain_allowances,
      rs_scaffold_spr_limits,rs_local_domain_handle&,resident_rs_local_scaffold_report&,error&) noexcept;
  bool inspect_rs_local_domain_policy(rs_local_domain_handle,rs_locus_trajectory_limits&,
      rs_local_experiment_geometry&,error&) const noexcept;
  bool lookup_rs_local_domain(const char*,rs_local_domain_handle&,error&) const noexcept;
  bool inspect_rs_local_domain(rs_local_domain_handle,resident_rs_local_domain_report&,error&) const noexcept;
  bool inspect_rs_local_domain_trials(rs_local_domain_handle,rs_local_trial_accounting&,error&) const noexcept;
  // Current owned language observations: no resident builder alias, allocation
  // or debit. Every failure preserves the caller's output.
  bool inspect_rs_local_domain_language(rs_local_domain_handle,rs_conditional_chart_metrics&,error&) const noexcept;
  bool inspect_rs_local_domain_language_port(rs_local_domain_handle,uint64_t,
      rs_conditional_port_metrics&,error&) const noexcept;
  // Synchronous read-only access to the actual current owned language. After
  // the same availability/currentness checks as the metrics getter, invoke
  // a nonnull callback once. Builder inspect* observers are permitted. A caller
  // may also construct, inspect and destroy a read-only rs_induced_grammar with
  // distinct private budgets and finite diagnostic WORK wholly inside this
  // callback. Its WORK is separately observed outside owner acquisition and
  // grants no adoption/bracket authority. No envelope/display evaluation,
  // workspace query/search/persistence, reentry or concurrent mutation is
  // permitted. The builder, derived grammar, views and pins must all retire
  // before return; no provider/alias/pointer may escape. The wrapper creates
  // no resident-builder alias or owner debit. True means only observation ran,
  // not semantic acceptance; refusals never invoke callback.
  bool inspect_rs_local_domain_language_view(rs_local_domain_handle,void* context,
      void (*inspect)(void*,const rs_conditional_chart_builder&) noexcept,error&) const noexcept;
  // Synchronous read-only ORIGINAL construction view under the same callback
  // lifetime/reentry restrictions as the language observer. Its carrier and
  // bindings describe initial construction, not the possibly adopted current
  // carrier. Use only construction inspect/accessors and carrier structural,
  // name or mask observers; no scoring/query/search/persistence or alias
  // acquisition is permitted. No allocation/debit occurs in this wrapper.
  // Old/noncarved/restored owners return
  // unsupported without invoking the callback; no provenance is invented.
  bool inspect_rs_local_domain_construction_view(rs_local_domain_handle,void* context,
      void (*inspect)(void*,const rs_local_construction&) noexcept,error&) const noexcept;
  rs_local_spr_outcome advance_rs_local_domain(rs_local_domain_handle,uint64_t max_loci,
      resident_rs_local_domain_report&,error&,ogi::stop_token={}) noexcept;
  rs_scaffold_outcome query_rs_local_domain(rs_local_domain_handle,uint64_t expected_revision,
      rs_chart_session_limits,resident_rs_local_query_report&,error&,ogi::stop_token={}) noexcept;
  bool inspect_rs_local_query(rs_local_domain_handle,rs_local_query_summary&,error&) const noexcept;
  // SOURCE is an explicit current whole ordinary carrier. No bridge is
  // inferred from a fold handle; native exact matching/refusals apply.
  bool enrich_rs_local_domain(rs_local_domain_handle,object_handle source,uint64_t expected_revision,uint64_t port,
      rs_local_enrichment_limits,resident_rs_local_enrichment_report&,error&,ogi::stop_token={}) noexcept;
  // Retained preparation owns its exact ordinary source; warm part calls need
  // no graph handle and remain guarded by the current domain revision.
  bool begin_rs_local_enrichment(rs_local_domain_handle,object_handle source,uint64_t expected_revision,
      rs_local_enrichment_limits,resident_rs_local_enrichment_report&,error&,ogi::stop_token={}) noexcept;
  bool enrich_prepared_rs_local_domain(rs_local_domain_handle,uint64_t expected_revision,uint64_t port,
      rs_local_enrichment_limits,resident_rs_local_enrichment_report&,error&,ogi::stop_token={}) noexcept;
  bool end_rs_local_enrichment(rs_local_domain_handle,uint64_t expected_revision,
      resident_rs_local_enrichment_report&,error&) noexcept;
  bool inspect_rs_local_enrichment(rs_local_domain_handle,rs_local_enrichment_summary&,error&) const noexcept;
  rs_scaffold_outcome sweep_rs_local_domain(rs_local_domain_handle,uint64_t expected_revision,
      rs_local_rich_sweep_limits,resident_rs_local_rich_sweep_report&,error&,ogi::stop_token={}) noexcept;
  rs_scaffold_outcome optimize_rs_local_domain_parts(rs_local_domain_handle,uint64_t expected_revision,
      rs_local_part_round_limits,resident_rs_local_part_round_report&,error&,ogi::stop_token={}) noexcept;
  bool diagnose_rs_local_domain_parts(rs_local_domain_handle,uint64_t expected_revision,
      rs_context_limits,resident_rs_local_split_report&,error&,ogi::stop_token={}) noexcept;
  // CSV payload contains sorted unique canonical ranks; empty means epsilon.
  bool induced_rs_local_domain(rs_local_domain_handle,uint64_t expected_revision,
      const char* csv,size_t,rs_induced_limits,resident_rs_local_induced_report&,
      error&,ogi::stop_token={},const rs_local_induced_observer* =nullptr) noexcept;
  // Optimize coherent induced displays against a proper current part's fixed
  // exterior, staging completed endpoints under native publication rules.
  bool optimize_induced_rs_local_domain(rs_local_domain_handle,uint64_t expected_revision,uint64_t port,
      rs_local_induced_optimize_limits,resident_rs_local_induced_optimize_report&,error&,ogi::stop_token={}) noexcept;
  // Capture one native finite policy. Subsequent advances never re-clamp or
  // refill it; status/advance0 only observe, discard removes scheduling only.
  bool begin_rs_local_session(rs_local_domain_handle,uint64_t expected_revision,
      rs_local_session_limits,resident_rs_local_session_report&,error&,ogi::stop_token={}) noexcept;
  rs_scaffold_outcome advance_rs_local_session(rs_local_domain_handle,uint64_t max_steps,
      resident_rs_local_session_report&,error&,ogi::stop_token={}) noexcept;
  bool inspect_rs_local_session(rs_local_domain_handle,resident_rs_local_session_report&,error&) const noexcept;
  bool discard_rs_local_session(rs_local_domain_handle,resident_rs_local_session_report&,error&) noexcept;
  bool continue_rs_local_domain(rs_local_domain_handle,uint64_t expected_revision,uint64_t expected_query,
      uint64_t expected_joint,uint64_t expected_old_ceiling,uint64_t new_joint_ceiling,uint64_t operation_work,
      resident_rs_local_continuation_report&,error&) noexcept;
  bool inspect_rs_local_continuation(rs_local_domain_handle,resident_rs_local_continuation_report&,error&) const noexcept;
  rs_local_refinement_outcome refine_rs_local_domain(rs_local_domain_handle,uint64_t expected_revision,uint64_t root,
      rs_local_refinement_seed,rs_local_refinement_limits,resident_rs_local_refinement_report&,error&,ogi::stop_token={}) noexcept;
  bool inspect_rs_local_refinement(rs_local_domain_handle,rs_local_refinement_summary&,error&) const noexcept;
  bool begin_rs_local_prepared_refinement(rs_local_domain_handle,uint64_t expected_revision,uint64_t root,
      const rs_local_prepared_start*,size_t,rs_local_prepared_limits,resident_rs_local_prepared_report&,
      error&,ogi::stop_token={}) noexcept;
  rs_local_refinement_outcome advance_rs_local_prepared_refinement(rs_local_domain_handle,uint64_t expected_revision,
      uint64_t neighborhoods,rs_context_limits,resident_rs_local_prepared_report&,error&,ogi::stop_token={}) noexcept;
  rs_local_refinement_outcome advance_rs_local_prepared_refinement(rs_local_domain_handle,uint64_t expected_revision,
      rs_local_prepared_quantum,rs_context_limits,resident_rs_local_prepared_report&,error&,ogi::stop_token={}) noexcept;
  rs_local_refinement_outcome publish_rs_local_prepared_refinement(rs_local_domain_handle,uint64_t expected_revision,
      rs_context_limits,resident_rs_local_prepared_report&,error&,ogi::stop_token={}) noexcept;
  bool discard_rs_local_prepared_refinement(rs_local_domain_handle,resident_rs_local_prepared_report&,error&) noexcept;
  bool inspect_rs_local_prepared_refinement(rs_local_domain_handle,resident_rs_local_prepared_report&,error&) const noexcept;
  bool fork_rs_local_domain(const char*,const char*,rs_local_fork_request,rs_chart_persistence_limits,uint64_t&,
      rs_local_domain_handle&,resident_rs_local_fork_report&,error&) noexcept;
  bool inspect_rs_local_domain_locus(rs_local_domain_handle,uint64_t,rs_local_locus_metrics&,error&) const noexcept;
  bool inspect_rs_local_domain_locus_member(rs_local_domain_handle,uint64_t,uint64_t,uint64_t&,error&) const noexcept;
  bool rs_local_domain_changed_member_count(rs_local_domain_handle,uint64_t,uint64_t,uint64_t&,error&) const noexcept;
  bool inspect_rs_local_domain_changed_member(rs_local_domain_handle,uint64_t,uint64_t,uint64_t,uint64_t&,error&) const noexcept;
  bool checkpoint_rs_local_domain(rs_local_domain_handle,const char*,rs_chart_persistence_limits,
      resident_rs_local_persistence_report&,error&) noexcept;
  bool restore_rs_local_domain(const char*,const char*,rs_chart_persistence_limits,uint64_t& extra_persistence_work,
      rs_local_domain_handle&,resident_rs_local_persistence_report&,error&) noexcept;
  bool finish_rs_local_domain(const char*,rs_local_domain_handle,rs_fold_handle&,resident_rs_local_domain_report&,error&) noexcept;
  bool drop_rs_local_domain(rs_local_domain_handle,error&) noexcept;
  // Explicit diagnostics charge the live owner's cumulative P allowance.
  // Returned WORK is actual and remains charged on failure.
  bool inspect_rs_local_domain_retirement(rs_local_domain_handle,rs_context_limits,
      resident_rs_local_retirement_report&,error&) noexcept;
  bool lookup_rs_conditional_chart_builder(const char*,rs_conditional_chart_builder_handle&,error&) const noexcept;
  bool add_rs_conditional_chart_builder(rs_conditional_chart_builder_handle,rs_fold_handle,rs_context_limits,
      resident_rs_conditional_builder_report&,error&) noexcept;
  bool inspect_rs_conditional_chart_builder(rs_conditional_chart_builder_handle,
      rs_conditional_chart_metrics&,error&) const noexcept;
  bool inspect_rs_conditional_chart_builder_port(rs_conditional_chart_builder_handle,uint64_t,
      rs_conditional_port_metrics&,error&) const noexcept;
  bool drop_rs_conditional_chart_builder(rs_conditional_chart_builder_handle,error&) noexcept;
  bool begin_rs_conditional_chart_search(const char*,rs_conditional_chart_builder_handle,rs_chart_session_limits,
      rs_conditional_chart_session_handle&,resident_rs_conditional_session_report&,error&) noexcept;
  bool lookup_rs_conditional_chart_session(const char*,rs_conditional_chart_session_handle&,error&) const noexcept;
  bool inspect_rs_conditional_chart_session(rs_conditional_chart_session_handle,
      resident_rs_conditional_session_report&,error&) const noexcept;
  bool inspect_rs_conditional_chart_assignment(rs_conditional_chart_session_handle,rs_conditional_assignment_set,
      uint64_t,rs_conditional_chart_assignment&,error&) const noexcept;
  bool advance_rs_conditional_chart_session(rs_conditional_chart_session_handle,uint64_t,
      resident_rs_conditional_session_report&,error&) noexcept;
  bool advance_rs_conditional_chart_session_parallel(rs_conditional_chart_session_handle,uint64_t,uint32_t,
      resident_rs_conditional_parallel_report&,error&) noexcept;
  bool finish_rs_conditional_chart_session(const char*,rs_conditional_chart_session_handle,rs_fold_handle&,
      resident_rs_conditional_session_report&,error&) noexcept;
  bool drop_rs_conditional_chart_session(rs_conditional_chart_session_handle,error&) noexcept;
  bool checkpoint_rs_conditional_chart_builder(rs_conditional_chart_builder_handle,const char*,
      rs_chart_persistence_limits,resident_rs_conditional_persistence_report&,error&) const noexcept;
  bool restore_rs_conditional_chart_builder(const char*,rs_part_bank_handle,
      const rs_conditional_port_spec*,size_t,rs_chart_band,const char*,rs_chart_persistence_limits,
      rs_conditional_chart_builder_handle&,resident_rs_conditional_persistence_report&,error&) noexcept;
  bool checkpoint_rs_conditional_chart_session(rs_conditional_chart_session_handle,const char*,
      rs_chart_persistence_limits,resident_rs_conditional_persistence_report&,error&) const noexcept;
  bool restore_rs_conditional_chart_session(const char*,rs_part_bank_handle,
      const rs_conditional_port_spec*,size_t,rs_chart_band,const char*,rs_chart_persistence_limits,
      rs_conditional_chart_session_handle&,resident_rs_conditional_persistence_report&,error&) noexcept;
  bool begin_rs_conditional_chart_accumulation(rs_conditional_chart_builder_handle,uint64_t,uint64_t,
      rs_chart_band,rs_context_limits,resident_rs_conditional_accumulation_report&,error&) noexcept;
  bool continue_rs_conditional_chart_accumulation(rs_conditional_chart_builder_handle,uint64_t,
      resident_rs_conditional_accumulation_report&,error&,ogi::stop_token={},rs_conditional_accumulation_trace* = nullptr) noexcept;
  bool inspect_rs_conditional_chart_accumulation(rs_conditional_chart_builder_handle,
      rs_conditional_accumulation_info&,error&) const noexcept;
  bool checkpoint_rs_conditional_chart_accumulation(rs_conditional_chart_builder_handle,const char*,
      rs_chart_persistence_limits,resident_rs_conditional_accumulation_persistence_report&,error&) const noexcept;
  bool restore_rs_conditional_chart_accumulation(const char*,rs_part_bank_handle,const rs_conditional_port_spec*,size_t,
      rs_chart_band,const char*,rs_chart_persistence_limits,rs_conditional_chart_builder_handle&,
      resident_rs_conditional_accumulation_persistence_report&,error&) noexcept;
  bool begin_rs_chart_session(const char*,rs_part_bank_handle,rs_chart_band,rs_chart_session_limits,
      rs_chart_session_handle&,resident_rs_chart_session_report&,error&) noexcept;
  bool begin_rs_chart_session_parallel(const char*,rs_part_bank_handle,rs_chart_band,rs_chart_session_limits,uint32_t,
      rs_chart_session_handle&,resident_rs_chart_parallel_report&,error&) noexcept;
  bool lookup_rs_chart_session(const char*,rs_chart_session_handle&,error&) const noexcept;
  bool inspect_rs_chart_session(rs_chart_session_handle,resident_rs_chart_session_report&,error&) const noexcept;
  bool advance_rs_chart_session(rs_chart_session_handle,uint64_t,resident_rs_chart_session_report&,error&) noexcept;
  bool advance_rs_chart_session_parallel(rs_chart_session_handle,uint64_t,uint32_t,
      resident_rs_chart_parallel_report&,error&) noexcept;
  bool finish_rs_chart_session(const char*,rs_chart_session_handle,rs_fold_handle&,
      resident_rs_chart_session_report&,error&) noexcept;
  bool drop_rs_chart_session(rs_chart_session_handle,error&) noexcept;
  bool checkpoint_rs_chart_session(rs_chart_session_handle,const char*,rs_chart_persistence_limits,
      resident_rs_chart_persistence_report&,error&) const noexcept;
  bool restore_rs_chart_session(const char*,rs_part_bank_handle,const char*,rs_chart_persistence_limits,
      rs_chart_session_handle&,resident_rs_chart_persistence_report&,error&) noexcept;
  bool begin_rs_chart_builder(const char*,rs_part_bank_handle,rs_chart_band,rs_part_family_limits,
      rs_chart_builder_handle&,resident_rs_chart_builder_report&,error&) noexcept;
  bool lookup_rs_chart_builder(const char*,rs_chart_builder_handle&,error&) const noexcept;
  bool add_rs_chart_builder(rs_chart_builder_handle,rs_fold_handle,rs_context_limits,
      resident_rs_chart_builder_report&,error&) noexcept;
  bool inspect_rs_chart_builder(rs_chart_builder_handle,rs_chart_builder_metrics&,error&) const noexcept;
  bool inspect_rs_chart_builder_port(rs_chart_builder_handle,uint64_t,
      rs_chart_builder_port_metrics&,error&) const noexcept;
  bool drop_rs_chart_builder(rs_chart_builder_handle,error&) noexcept;
  bool begin_rs_chart_builder_search(const char*,rs_chart_builder_handle,rs_chart_session_limits,
      rs_chart_session_handle&,resident_rs_chart_builder_search_report&,error&) noexcept;
  bool checkpoint_rs_chart_builder(rs_chart_builder_handle,const char*,rs_chart_persistence_limits,
      resident_rs_chart_builder_persistence_report&,error&) const noexcept;
  bool restore_rs_chart_builder(const char*,rs_part_bank_handle,const char*,rs_chart_persistence_limits,
      rs_chart_builder_handle&,resident_rs_chart_builder_persistence_report&,error&) noexcept;
  bool create_rs_part_display(const char* destination,rs_fold_handle carrier,uint64_t part_leaves,
      rs_fold_handle source0,rs_fold_handle source1,uint64_t left,uint64_t right,rs_part_family_limits,
      rs_fold_handle&,resident_rs_part_display_report&,error&) noexcept;
  // One exact local-neighborhood sweep within the selected ordered child of
  // the named proper anchor. Trial scoring keeps the fixed outside context;
  // publication owns a whole-verified output, including a retained verified
  // seed on an incomplete stop. This grants no whole-SPR plateau authority.
  rs_local_spr_outcome create_rs_locus_spr(const char*,rs_fold_handle,rs_part_anchor_selector,
      uint64_t slot,rs_local_spr_limits,rs_fold_handle&,resident_rs_locus_spr_report&,error&) noexcept;
  rs_local_spr_outcome create_rs_locus_search(const char*,rs_fold_handle,
      rs_conditional_chart_builder_handle,rs_part_anchor_selector,uint64_t slot,uint64_t seed,
      rs_local_spr_search_limits,rs_fold_handle&,resident_rs_locus_search_report&,error&) noexcept;
  bool begin_rs_local_spr_session(const char*,rs_fold_handle,rs_conditional_chart_builder_handle,
      rs_part_anchor_selector,uint64_t slot,uint64_t seed,rs_local_spr_search_limits,
      rs_local_spr_session_handle&,resident_rs_local_spr_session_report&,error&) noexcept;
  bool lookup_rs_local_spr_session(const char*,rs_local_spr_session_handle&,error&) const noexcept;
  bool advance_rs_local_spr_session(rs_local_spr_session_handle,uint64_t,
      resident_rs_local_spr_session_report&,error&) noexcept;
  bool inspect_rs_local_spr_session(rs_local_spr_session_handle,
      resident_rs_local_spr_session_report&,error&) const noexcept;
  bool finish_rs_local_spr_session(const char*,rs_local_spr_session_handle,rs_fold_handle&,
      resident_rs_local_spr_session_report&,error&) noexcept;
  bool drop_rs_local_spr_session(rs_local_spr_session_handle,error&) noexcept;
  bool checkpoint_rs_local_spr_session(rs_local_spr_session_handle,const char*,rs_spr_persistence_limits,
      resident_rs_local_spr_persistence_report&,error&) noexcept;
  bool restore_rs_local_spr_session(const char*,rs_fold_handle,const char*,rs_spr_persistence_limits,
      rs_local_spr_session_handle&,resident_rs_local_spr_persistence_report&,error&) noexcept;
  rs_local_spr_outcome create_rs_locus_round(const char*,rs_fold_handle,
      rs_conditional_chart_builder_handle,rs_part_anchor_selector,uint64_t slot,uint64_t seed,
      rs_local_spr_search_limits,rs_fold_handle&,resident_rs_locus_round_report&,error&) noexcept;
  rs_local_spr_outcome create_rs_locus_round_protected(const char*,rs_fold_handle,
      rs_conditional_chart_builder_handle,rs_part_anchor_selector,uint64_t slot,uint64_t seed,
      rs_local_spr_search_limits,rs_fold_handle&,resident_rs_locus_round_report&,error&) noexcept;
  // Sampled locus exhaustion is incomplete, never a global SPR plateau.
  rs_local_spr_outcome create_rs_locus_trajectory(const char*,rs_conditional_chart_builder_handle,uint64_t seed,
      rs_locus_trajectory_limits,rs_fold_handle&,resident_rs_locus_trajectory_report&,error&) noexcept;
  // Additive observed entry keeps the original member-function type intact.
  // Both enter the same compiled transaction; observation grants no authority.
  rs_local_spr_outcome create_rs_locus_trajectory_observed(const char*,rs_conditional_chart_builder_handle,uint64_t seed,
      rs_locus_trajectory_limits,rs_fold_handle&,resident_rs_locus_trajectory_report&,error&,
      const rs_locus_trajectory_observer*) noexcept;
  bool create_rs_part_display(const char* destination,rs_fold_handle carrier,rs_part_anchor_selector,
      rs_fold_handle source0,rs_fold_handle source1,uint64_t left,uint64_t right,rs_part_family_limits,
      rs_fold_handle&,resident_rs_part_display_report&,error&) noexcept;
  // cache_right selects the explicit query-local cached BnB path; its checked
  // O(C) rows share existing query/work limits and never fall back on censor.
  // bound_early_cut additionally permits proper tile-prefix pruning at the
  // verified upper bound with a nonnegative remaining-class tail bound of0.
  bool create_rs_part_joint(const char* destination,rs_fold_handle carrier,uint64_t part_leaves,
      rs_fold_handle source0,rs_fold_handle source1,rs_part_family_limits,rs_part_joint_limits,
      rs_fold_handle&,resident_rs_part_joint_report&,error&) noexcept;
  bool create_rs_part_joint(const char* destination,rs_fold_handle carrier,rs_part_anchor_selector,
      rs_fold_handle source0,rs_fold_handle source1,rs_part_family_limits,rs_part_joint_limits,
      rs_fold_handle&,resident_rs_part_joint_report&,error&) noexcept;
  // A call-local ordered slice of exactly two or three donors. Source wrappers
  // may retire after this call; the published fixed output owns its topology.
  bool create_rs_part_joint(const char* destination,rs_fold_handle carrier,uint64_t part_leaves,
      const rs_fold_handle* sources,size_t source_count,rs_part_family_limits,rs_part_joint_limits,
      rs_fold_handle&,resident_rs_part_joint_report&,error&) noexcept;
  bool create_rs_part_joint(const char* destination,rs_fold_handle carrier,rs_part_anchor_selector,
      const rs_fold_handle* sources,size_t source_count,rs_part_family_limits,rs_part_joint_limits,
      rs_fold_handle&,resident_rs_part_joint_report&,error&) noexcept;
  // One persistent frozen-context family, independent of the sixteen named
  // graph/fold slots. Only begin resolves the current name/cardinality locator;
  // all later work uses the pinned carrier and exact native context members.
  // Adds rebuild under one controller limit with old and staged owners live
  // together. Failure or a validated duplicate preserves version and domain.
  // Sources may retire; returned outputs own topology and pin observations.
  bool begin_rs_part_bank(const char*,rs_fold_handle,rs_part_anchor_selector,rs_part_family_limits,
      rs_part_bank_handle&,resident_rs_part_bank_report&,error&) noexcept;
  // Mode is immutable for this bank. The default overload remains strict;
  // partitioned mode admits alternative ordered root partitions in memory.
  bool begin_rs_part_bank(const char*,rs_fold_handle,rs_part_anchor_selector,rs_part_family_limits,rs_part_bank_mode,
      rs_part_bank_handle&,resident_rs_part_bank_report&,error&) noexcept;
  bool lookup_rs_part_bank(const char*,rs_part_bank_handle&,error&) const noexcept;
  bool inspect_rs_part_bank(rs_part_bank_handle,rs_part_bank_stats&,error&) const noexcept;
  // Copy one current family-owned row. Serial inspection grants no borrowed
  // row lifetime or authority across a later add/retire operation.
  bool inspect_rs_part_bank_partition(rs_part_bank_handle,uint64_t,rs_part_partition_metrics&,error&) const noexcept;
  bool add_rs_part_bank(rs_part_bank_handle,rs_fold_handle,rs_context_limits,
      resident_rs_part_bank_report&,error&) noexcept;
  // Retain a compatible whole-new source even when the primary anchor family
  // is unchanged. Preserve every BEFORE common clade in this declared band;
  // other bands/carrier changes need their own proof. Legacy adds stay held.
  bool add_rs_part_bank_chart(rs_part_bank_handle,rs_fold_handle,uint64_t min_leaves,uint64_t max_leaves,
      rs_context_limits,resident_rs_part_bank_chart_add_report&,error&) noexcept;
  // Sample actual scoped SPR donors on the unchanged carrier, retaining every
  // whole-new source that preserves the current common clades in this band.
  // One completed batch publishes atomically. Any failure rolls back all
  // sources; attempted RNG/work remain diagnostic, next_rng_state is available
  // only on completion. The existing primary-anchor cursor is never changed.
  // Materialized donors are unscored; use chart_optimize for a fresh owned UB.
  bool accumulate_rs_part_bank_chart(rs_part_bank_handle,uint64_t seed,uint64_t max_loci,
      uint64_t draws_per_locus,uint64_t min_leaves,uint64_t max_leaves,rs_context_limits,
      resident_rs_part_bank_accumulate_report&,error&,rs_part_bank_accumulate_trace* =nullptr) noexcept;
  // Opt-in law: sample uniformly within the complete clade-preserving legal
  // pair subset. Loci remain uniformly sampled with replacement. Protect all
  // common band clades and the primary anchor (also its children in STRICT).
  // A local no-preserving-pair result is not an empty locus/global domain.
  // Atomic publication, unscored donors and primary cursor follow the old API.
  bool accumulate_rs_part_bank_chart_preserving(rs_part_bank_handle,uint64_t seed,uint64_t max_loci,
      uint64_t draws_per_locus,uint64_t min_leaves,uint64_t max_leaves,rs_context_limits,
      resident_rs_part_bank_preserving_report&,error&,rs_part_bank_preserving_trace* =nullptr) noexcept;
  // Explicitly create/reset a resident preserving stream without sampling.
  // It binds policy/RNG to this exact current bank basis; PRIMARY metadata is
  // unchanged. Default/PRIMARY checkpoints omit this separate value.
  bool begin_rs_part_bank_accumulation_stream(rs_part_bank_handle,uint64_t seed,uint64_t draws_per_locus,
      uint64_t min_leaves,uint64_t max_leaves,rs_context_limits,
      resident_rs_part_bank_accumulation_stream_report&,error&) noexcept;
  // Passive copied observation, including unconfigured/stale streams. No work,
  // cancellation, allocation, RNG or accounting controls run. Invalid handles
  // leave output unchanged; inspecting never resets/rebinds either cursor.
  bool inspect_rs_part_bank_accumulation_stream(rs_part_bank_handle,
      rs_part_bank_accumulation_info&,error&) const noexcept;
  // Reject absent/stale state before even MAX_LOCI==0. One complete held batch
  // commits both sources and next stream boundary; any failure rolls both back.
  // Read-only/duplicate operations leave a current basis valid, while another
  // actual basis publication requires explicit begin/reset before continuing.
  bool continue_rs_part_bank_accumulation_stream(rs_part_bank_handle,uint64_t max_loci,rs_context_limits,
      resident_rs_part_bank_accumulation_stream_report&,error&,rs_part_bank_preserving_trace* =nullptr) noexcept;
  // Retain the ordered whole donor if either the primary or this exact
  // disjoint secondary family grows. The secondary selector is call-local;
  // legacy add remains primary-only. All staged owners share the same cap.
  bool add_rs_part_bank_pair(rs_part_bank_handle,rs_fold_handle,rs_part_anchor_selector,rs_context_limits,
      resident_rs_part_bank_pair_add_report&,error&) noexcept;
  bool create_rs_part_bank_joint(const char*,rs_part_bank_handle,rs_part_joint_limits,
      rs_fold_handle&,resident_rs_part_bank_query_report&,error&) noexcept;
  // Generate proposals at this bank's explicit frozen anchor, accumulate useful
  // donors and probe their collective family. Strict adoption rebuilds current
  // context and retains the previous carrier before atomic bank/result publish.
  // On failure both published bank and destination are unchanged.
  bool create_rs_part_bank_round(const char*,rs_part_bank_handle,uint64_t seed,uint64_t draws,rs_part_joint_limits,
      rs_fold_handle&,resident_rs_part_bank_round_report&,error&) noexcept;
  // Continue only the last successfully published proposal stream at this
  // bank's exact anchor. Cursorless banks require the explicit-seed overload.
  bool create_rs_part_bank_round(const char*,rs_part_bank_handle,uint64_t draws,rs_part_joint_limits,
      rs_fold_handle&,resident_rs_part_bank_round_report&,error&) noexcept;
  // Uniform over current proper loci in the inclusive band whose two child
  // clades each admit nonidentity SPR. A private PARTITIONED bank and the
  // verified witness publish together. Count0 succeeds without either handle.
  bool create_rs_sampled_round(const char*,const char*,rs_fold_handle,uint64_t seed,uint64_t draws,
      uint64_t min_leaves,uint64_t max_leaves,rs_part_joint_limits,rs_part_bank_handle&,rs_fold_handle&,
      resident_rs_sampled_round_report&,error&) noexcept;
  // Query-only maximal closed-clade carve of this bank's CURRENT resolved
  // carrier. Full ordered contributor grammars supply LB; the frontend U is
  // the explicit simultaneous identity tuple, not an optimized selection.
  rs_scaffold_outcome create_rs_scaffold_bounds(const char*,rs_part_bank_handle,uint64_t min_leaves,uint64_t max_leaves,
      rs_context_limits,rs_fold_handle&,resident_rs_scaffold_report&,error&,rs_scaffold_trace* trace=nullptr) noexcept;
  // Coherent optimization of the same current fixed-scaffold language. The
  // mandatory fresh identity is separate from the optional witness allowance;
  // strict gains publish only after owned emission and fresh whole scoring.
  rs_scaffold_outcome create_rs_scaffold_optimize(const char*,rs_part_bank_handle,uint64_t min_leaves,uint64_t max_leaves,
      uint64_t max_extra_witnesses,rs_context_limits,rs_fold_handle&,resident_rs_scaffold_optimize_report&,
      error&,rs_scaffold_trace* trace=nullptr) noexcept;
  // The explicit prefix mode reuses fixed-option responses and bounds complete
  // port prefixes; the original overload remains the exhaustive control.
  rs_scaffold_outcome create_rs_scaffold_optimize(const char*,rs_part_bank_handle,uint64_t min_leaves,uint64_t max_leaves,
      uint64_t max_extra_witnesses,rs_scaffold_search_mode,rs_context_limits,rs_fold_handle&,
      resident_rs_scaffold_optimize_report&,error&,rs_scaffold_trace* trace=nullptr) noexcept;
  // The common-band chart includes nested clades and returns bounds plus a
  // freshly verified identity. It does not optimize nested port choices.
  rs_scaffold_outcome create_rs_chart_bounds(const char*,rs_part_bank_handle,uint64_t min_leaves,uint64_t max_leaves,
      rs_context_limits,rs_fold_handle&,resident_rs_chart_report&,error&,rs_chart_trace* trace=nullptr) noexcept;
  // Prefix LB and the returned fresh GLOBAL identity have distinct scopes.
  // A nonidentity prefix need not contain that point; this performs no search.
  rs_scaffold_outcome create_rs_chart_prefix_bounds(const char*,rs_part_bank_handle,uint64_t min_leaves,uint64_t max_leaves,
      uint64_t prefix_count,uint64_t prefix_ordinal,rs_context_limits,rs_fold_handle&,
      resident_rs_chart_prefix_report&,error&,rs_chart_prefix_trace* trace=nullptr) noexcept;
  // Complete a parent proof, then bound its immediate raw siblings on one
  // chart. Only all siblings authorize a split bound; the point stays GLOBAL.
  rs_scaffold_outcome create_rs_chart_prefix_fanout(const char*,rs_part_bank_handle,uint64_t min_leaves,uint64_t max_leaves,
      uint64_t parent_count,uint64_t parent_ordinal,uint64_t max_children,rs_context_limits,rs_fold_handle&,
      resident_rs_chart_fanout_report&,error&,rs_chart_fanout_trace* trace=nullptr) noexcept;
  // Coherent nested DFS on one immutable finite chart; whole-verified strict
  // improvements alone replace the owned incumbent. No ensemble is persisted.
  rs_scaffold_outcome create_rs_chart_optimize(const char*,rs_part_bank_handle,uint64_t min_leaves,uint64_t max_leaves,
      uint64_t max_prefixes,uint64_t max_extra_witnesses,rs_context_limits,rs_fold_handle&,
      resident_rs_chart_optimize_report&,error&,rs_chart_optimize_trace* trace=nullptr) noexcept;
  // Serial current-locus search. Each local family retires before the next
  // selection. One allowance returns a verified seed/current checkpoint on a
  // resource, cancellation or configured-round stop; only the final fold is
  // public. Invalid requests/failures publish nothing. The full form starts
  // a new lineage, even when its source owns a prior search cursor.
  rs_sampled_search_outcome create_rs_sampled_search(const char*,rs_fold_handle,uint64_t seed,uint64_t max_rounds,
      uint64_t draws,uint64_t min_leaves,uint64_t max_leaves,rs_part_joint_limits,rs_fold_handle&,
      resident_rs_sampled_search_report&,error&) noexcept;
  // Continue an owned completed-boundary cursor without consuming its source.
  // A NEW invocation allowance and fresh whole verification apply. The saved
  // semantic policy/ceilings remain fixed; current/call limits only narrow it.
  rs_sampled_search_outcome create_rs_sampled_search(const char*,rs_fold_handle,uint64_t max_rounds,
      rs_context_limits,rs_fold_handle&,resident_rs_sampled_search_report&,error&) noexcept;
  // Explicit one-PB search envelope. Plain rs_checkpoint remains unchanged.
  bool checkpoint_rs_sampled_search(rs_fold_handle,const char*,rs_checkpoint_limits,
      resident_rs_search_checkpoint_report&,error&) noexcept;
  bool restore_rs_sampled_search(const char*,const char*,rs_checkpoint_limits,
      rs_fold_handle&,resident_rs_search_restore_report&,error&) noexcept;
  // Simultaneous product of this bank and a disjoint second clade
  // on its carrier, using ONLY the bank's retained ordered contributors. The
  // second family is call-local and shares the existing controller ceiling.
  // Optional BnB conditions a private working carrier per A choice; RIGHT
  // caching is local to each B solver, with optional tile-prefix cutoff.
  bool create_rs_part_bank_joint(const char*,rs_part_bank_handle,rs_part_anchor_selector,rs_part_joint_limits,
      rs_fold_handle&,resident_rs_part_bank_pair_report&,error&) noexcept;
  // Three pairwise-disjoint proper anchors on the same original carrier.
  // Only exhaustive search is admitted; secondary families are query-local.
  bool create_rs_part_bank_joint(const char*,rs_part_bank_handle,rs_part_anchor_selector,rs_part_anchor_selector,
      rs_part_joint_limits,rs_fold_handle&,resident_rs_part_bank_triple_report&,error&) noexcept;
  // Uncached C BnB per fixed original A/B prefix; no global UB import. Each C
  // solver freshly verifies its whole seed and every strict incumbent. Final
  // ownership comes from a freshly verified ORIGINAL simultaneous triple.
  bool create_rs_part_bank_triple_bnb(const char*,rs_part_bank_handle,rs_part_anchor_selector,rs_part_anchor_selector,
      rs_part_joint_limits,rs_fold_handle&,resident_rs_part_bank_triple_bnb_report&,error&) noexcept;
  // One source-owned global whole incumbent, complete current-C bounds, and
  // strict ORIGINAL triple whole witnesses. Old local-C entry is unchanged.
  bool create_rs_part_bank_triple_global_bnb(const char*,rs_part_bank_handle,rs_part_anchor_selector,rs_part_anchor_selector,
      rs_context_limits,rs_fold_handle&,resident_rs_part_bank_triple_global_report&,error&) noexcept;
  bool retire_rs_part_bank(rs_part_bank_handle,error&) noexcept;
  // Concrete bank persistence BETWEEN synchronous operations: strict uses
  // version1 and partitioned version2, including an identity-only family. This
  // retains the complete frozen carrier and ordered resident donors; their
  // primary-contributor pins can be a subset after a secondary-aware add. It
  // does not resume an in-flight search. Output publication never replaces a
  // caller file. Restore stages privately, verifies the complete family, and
  // publishes one fresh handle retaining the saved topology mode.
  bool checkpoint_rs_part_bank(rs_part_bank_handle,const char*,rs_checkpoint_limits,
      resident_rs_part_bank_checkpoint_report&,error&) noexcept;
  // Opt-in format3 retains the committed between-round cursor; the overload
  // above retains byte-compatible family-only format1/2 without a cursor.
  // Format4 instead saves the configured/current accumulation boundary and
  // the independent PRIMARY cursor, when present. A begin-only stream is
  // valid. Restore checks every source before installing the declared state;
  // the next call receives a fresh bounded allowance, not in-flight work.
  bool checkpoint_rs_part_bank(rs_part_bank_handle,const char*,rs_part_bank_checkpoint_policy,rs_checkpoint_limits,
      resident_rs_part_bank_checkpoint_report&,error&) noexcept;
  bool restore_rs_part_bank(const char*,const char*,rs_checkpoint_limits,
      rs_part_bank_handle&,resident_rs_part_bank_restore_report&,error&) noexcept;
  bool create_rs_context_optimized(const char* destination,rs_fold_handle carrier,uint64_t cut,
      rs_fold_handle grammar,uint64_t root_partition,uint64_t root_slot,rs_joint_limits,
      rs_fold_handle&,resident_rs_context_optimize_report&,error&) noexcept;
  bool rs_checkpoint(rs_fold_handle source,const char* path,rs_checkpoint_limits,
      resident_rs_checkpoint_report&,error&) noexcept;
  // Full-grammar per-class relaxation over a typed immutable fold. Query rows
  // and scratch retire before return; only a complete aggregate is published.
  // This is neither a feasible witness score nor a joint grammar optimum.
  bool rs_envelopes(rs_fold_handle,rs_envelope_limits,resident_rs_envelopes_report&,error&) noexcept;
  // One canonical local cut in a fixed carrier; real root and leaves are
  // allowed. The temporary owned response and private scratch retire before
  // return. Only complete fixed-carrier/identity aggregates are returned.
  bool rs_context(rs_fold_handle,uint64_t cut,rs_context_limits,resident_rs_context_report&,error&) noexcept;
  // Context preparation and the selected ROOT-slot class relaxation share one
  // work cap. Results contain aggregates only, never an adopted witness.
  bool rs_context_envelopes(rs_fold_handle carrier,uint64_t cut,rs_fold_handle grammar,
      uint64_t root_partition,uint64_t root_slot,rs_envelope_limits,
      resident_rs_context_envelopes_report&,error&) noexcept;
