    else if (certify && key == "--admission" && !q.campaign.admission_set) {
      using topology_receipt_detail::admission_policy;
      const ogi::string_view mode{value};
      if (mode == "first") q.campaign.admission = admission_policy::first;
      else if (mode == "light") q.campaign.admission = admission_policy::light;
      else if (mode == "diverse") q.campaign.admission = admission_policy::diverse;
      else if (mode != "all") return false;
      q.campaign.admission_set = true;
    } else if (certify && key == "--operand-reserve" && !q.campaign.operand_reserve) {
      auto& n = q.campaign.operand_reserve;
      if (!ogi::parse_decimal_u64(value, n) || !n || n > 3) return false;
    } else if (certify && key == "--bundle-slots" && !q.campaign.bundle_slots) {
      auto& n = q.campaign.bundle_slots;
      if (!ogi::parse_decimal_u64(value, n) || !n || n > 4096) return false;
    } else if (certify && key == "--mutation-cursor" && q.campaign.mutation_cursor == UINT64_MAX) {
      auto& n = q.campaign.mutation_cursor;
      if (!ogi::parse_decimal_u64(value, n) || n > UINT32_MAX) return false;
    } else if (certify && key == "--mutation-period" && !q.campaign.mutation_period) {
      auto& n = q.campaign.mutation_period;
      if (!ogi::parse_decimal_u64(value, n) || !n || n > UINT32_MAX) return false;
    } else if (certify && key == "--depth-sweeps" && !q.campaign.depth_sweeps) {
      uint64_t n{};
      if (!ogi::parse_decimal_u64(value, n) || (n != 1 && n != 2 && n != 4)) return false;
      q.campaign.depth_sweeps = uint8_t(n);
    }
