    if (opt.frontier && large_tree && time >= 300) {
      // Allow both descents to reach the last producer. On long runs
      // leave at least six minutes for the projected proof and replay.
      const auto proof_window = time >= 1080 ? (time / 8 > 360 ? time / 8 : 360) : time / 3;
      p.seconds = smaller(time - reserve, time - proof_window);
    }
    if (opt.frontier && large_tree && !p.donor_count && !job.refine && !opt.explicit_tbr && p.seconds >= 300) {
      job.founders = true;
      job.arm = founder_arm::split;
      job.tbr_passes = 0;
      split_founder = true;
    }
