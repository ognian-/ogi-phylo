    else if (certify && key == "--probe" && q.campaign.probe == topology_receipt_detail::probe_policy::off) {
      using topology_receipt_detail::probe_policy;
      const ogi::string_view mode{value};
      if (mode == "observe") q.campaign.probe = probe_policy::observe;
      else if (mode == "harvest") q.campaign.probe = probe_policy::harvest;
      else if (mode == "refit") q.campaign.probe = probe_policy::refit;
      else if (mode == "deferred") q.campaign.probe = probe_policy::deferred;
      else if (mode == "temporal") q.campaign.probe = probe_policy::temporal;
      else return false;
    } else if (certify && key == "--completion-restart" && !q.completion_restart) {
      const ogi::string_view mode{value};
      if (mode != "keep" && mode != "restart") return false;
      q.completion_restart = true;
      q.keep_incumbent = mode == "keep";
    } else if (certify && key == "--prefix" && !q.campaign.prefix_set) {
      using topology_receipt_detail::prefix_policy;
      const ogi::string_view mode{value};
      if (mode == "standard") q.campaign.prefix = prefix_policy::standard;
      else if (mode == "large") q.campaign.prefix = prefix_policy::large;
      else if (mode == "compact") q.campaign.prefix = prefix_policy::compact;
      else return false;
      q.campaign.prefix_set = true;
    } else if (certify && key == "--activation" &&
               q.campaign.activation == topology_receipt_detail::activation_policy::off) {
      using topology_receipt_detail::activation_policy;
      const ogi::string_view mode{value};
      if (mode == "none") q.campaign.activation = activation_policy::none;
      else if (mode == "same") q.campaign.activation = activation_policy::same;
      else if (mode == "frozen") q.campaign.activation = activation_policy::frozen;
      else if (mode == "refit") q.campaign.activation = activation_policy::refit;
      else if (mode == "integer") q.campaign.activation = activation_policy::integer;
      else return false;
    } else if (certify && key == "--basis-reuse" && !q.campaign.profile_basis) {
      const ogi::string_view mode{value};
      if (mode != "measure" && mode != "siblings" && mode != "both" && mode != "paired") return false;
      q.campaign.paired_basis = mode == "paired";
      q.campaign.profile_basis = true;
      q.campaign.reuse_basis = mode != "measure";
      q.campaign.reuse_growth = mode == "both";
    } else if (certify && key == "--starter" && q.starter == topology_starter::automatic) {
      const ogi::string_view mode{value};
      if (mode == "classic") q.starter = topology_starter::classic;
      else if (mode == "early") q.starter = topology_starter::early;
      else if (mode == "challenger") q.starter = topology_starter::challenger;
      else return false;
    } else if (certify && key == "--donor" && !q.campaign.donor) {
      q.campaign.donor = value;
    } else if (certify && key == "--donor-batch" && q.campaign.donor_batch == UINT64_MAX) {
      if (ogi::string_view{value} == "adaptive") q.campaign.donor_batch = 0;
      else if (!ogi::parse_decimal_u64(value, q.campaign.donor_batch) ||
               (q.campaign.donor_batch != 32 && q.campaign.donor_batch != 128 && q.campaign.donor_batch != 512))
        return false;
    } else if (certify && key == "--compose" &&
               q.campaign.composition == topology_receipt_detail::composition_policy::off) {
      using topology_receipt_detail::composition_policy;
      if (ogi::string_view{value} == "unions") q.campaign.composition = composition_policy::unions;
      else if (ogi::string_view{value} == "anchor") q.campaign.composition = composition_policy::anchor;
      else return false;
    } else if (certify && key == "--restore" && !q.campaign.restore_set) {
      using topology_receipt_detail::restore_policy;
      const ogi::string_view mode{value};
      if (mode == "proof") q.campaign.restore = restore_policy::proof;
      else if (mode == "rows") q.campaign.restore = restore_policy::rows;
      else if (mode == "basis") q.campaign.restore = restore_policy::basis;
      else if (mode == "full") q.campaign.restore = restore_policy::full;
      else return false;
      q.campaign.restore_set = true;
    } else if (certify && key == "--restore-percent" && !q.campaign.restore_percent) {
      if (!ogi::parse_decimal_u64(value, q.campaign.restore_percent) ||
          !q.campaign.restore_percent || q.campaign.restore_percent > 100) return false;
    } else if (certify && key == "--pilot-rounds") {
      if (!number(q.campaign.pilot_rounds, seen_rounds) || q.campaign.pilot_rounds > 64) return false;
    } else if (certify && key == "--split-work") {
      if (!number(q.campaign.split_work, seen_split_work)) return false;
    } else if (certify && key == "--branch-scale") {
      if (!number(q.campaign.branch_scale, seen_scale) || q.campaign.branch_scale > 64) return false;
    } else if (certify && key == "--branch-bank" &&
               q.campaign.branch_bank == topology_receipt_detail::branch_bank_policy::adaptive) {
      using topology_receipt_detail::branch_bank_policy;
      const ogi::string_view mode{value};
      if (mode == "full") q.campaign.branch_bank = branch_bank_policy::full;
      else if (mode == "compact") q.campaign.branch_bank = branch_bank_policy::compact;
      else return false;
    } else if (certify && key == "--starter-work") {
      if (!number(q.starter_work, seen_starter)) return false;
    } else if (certify && key == "--starter-seconds") {
      if (!number(q.starter_seconds, seen_time)) return false;
    } else if (certify && key == "--branch-percent") {
      if (seen_branch || !ogi::parse_decimal_u64(value, q.branch_percent) || q.branch_percent > 100)
        return false;
      seen_branch = true;
    }
