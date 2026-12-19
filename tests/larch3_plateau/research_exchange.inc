// Two three-tip clades. Each admits three different cherry choices.
fixture twin(size_t left, size_t right) {
  fixture f{"cover", "A", 12};
  add(f, 0, 1, 0);
  const char* names[]{"A","B","C","D","E","F"};
  for (size_t side=0; side<2; ++side) {
    const auto offset=6+3*side;
    const auto tip=side ? right : left;
    add(f, 1, 2+side, side);
    add(f, 2+side, 4+side, 0);
    add(f, 2+side, offset+tip, 1);
    add(f, 4+side, offset+(tip+1)%3, 0);
    add(f, 4+side, offset+(tip+2)%3, 1);
    for (size_t i=0; i<3; ++i) {
      f.names[offset+i]=names[side*3+i];
      f.states[offset+i]=i ? "C" : "A";
    }
  }
  return f;
}

int driver(int argc, char** argv) {
  if (argc < 4 || strcmp(argv[1], "--out")) {
    fprintf(stderr, "usage: %s --out NEW.pb TREE.pb [TREE_OR_DAG.pb ...]\n", argv[0]);
    return 2;
  }
  exchange_result report{};
  error err{};
  const auto started = clock_ns();
  const bool ok = exchange(argv + 3, size_t(argc - 3), argv[2], {}, report, err);
  printf("stop=%s verified=%d TOTAL=%" PRIu64 " actual_UA=%" PRIu64 " work=%" PRIu64
         " products=%" PRIu64 " rows=%" PRIu64 " width=%" PRIu64 " peak_bytes=%" PRIu64
         " elapsed_ns=%" PRIu64 "\n", report.stop, report.verified, report.total, report.ua,
         report.work, report.products, report.rows, report.width, report.peak_bytes, clock_ns() - started);
  if (!ok) fprintf(stderr, "exchange failed (%u): %s\n", unsigned(err.code), err.message);
  return ok ? 0 : 1;
}

void test_partitions(char (&paths)[4][128]) {
  stage = "reverse-delete-partitions";
  {
    write_fixture(twin(0,0), paths[0]);
    write_fixture(twin(1,1), paths[1]);
    write_fixture(twin(1,2), paths[2]);
    write_fixture(twin(2,1), paths[3]);
    const char* cover[]{paths[0],paths[1],paths[2],paths[3],paths[0]};
    const uint64_t scores[]{4,4,4,4,4};
    error issue{};
    clade_report plain{}, kept{}, audit{};
    NC_CHECK(measure_clades(cover,5,scores,0,0,4,{},plain,issue,true));
    NC_CHECK(plain.selected==15);
    NC_CHECK(measure_clades(cover,5,scores,0,0,4,{},kept,issue,true,true));
    NC_CHECK(kept.selected==13 && kept.pruned==2 && kept.work>plain.work);
    NC_CHECK(!kept.private_partitions[1] && !kept.marginal_partitions[1]);
    for (unsigned i=0; i<4; ++i) if (i!=1) NC_CHECK(kept.private_partitions[i]==4);
    NC_CHECK(kept.marginal_partitions[2]==4 && kept.marginal_partitions[3]==4);
    NC_CHECK(!measure_clades(cover,5,scores,0,0,4,{.work_limit=kept.work-1},audit,issue,true,true));
    NC_CHECK(audit.work<kept.work);
    NC_CHECK(measure_clades(cover,5,scores,0,0,0,{},audit,issue,true,true));
    NC_CHECK(audit.different[0]==14 && audit.different[4]==14 && audit.different[1]==29);
    // At nomination time all four families still count. Repeating the
    // first input must not make any of its four private rules shared.
    NC_CHECK(measure_clades(cover,5,scores,0,0,0,{},audit,issue,true,true,true));
    NC_CHECK(audit.private_partitions[0]==4 && audit.private_partitions[4]==4);
    NC_CHECK(audit.private_partitions[1]==0 && audit.private_partitions[2]==2 &&
             audit.private_partitions[3]==2);
    NC_CHECK(!measure_clades(cover,5,scores,0,0,4,{},audit,issue,true,true,true));
    for (const auto& file : paths) NC_CHECK(!unlink(file));
  }
}

void test_intervention(char (&paths)[4][128], const char* const* inputs, exchange_result& report,
                       error& err, const auto& reject) {
  // The inputs disagree at the ABC and ABCDEF covers. Depending on which
  // rule we force, the result must keep both cherries or lose both. It
  // must never use the unrestricted union to rescue a losing intervention.
  stage = "one-shared-partition";
  const auto neither=example(false,false);
  NC_CHECK(exhaustive(neither).minimum==5);
  bool seen[2]{};
  for (uint64_t rank=1;rank<=2;++rank) {
    NC_CHECK(exchange(inputs,2,paths[2],{.replace_rule=rank},report,err));
    const auto& rule=report.replacement;
    NC_CHECK(report.verified && rule.alternatives==2 && (rule.leaves==3 || rule.leaves==6));
    const bool abc=rule.leaves==3;
    NC_CHECK(!seen[abc] && report.total==(abc ? 3u : 5u));
    NC_CHECK(rule.original_arity==3 && rule.donor_arity==(abc ? 2u : 4u));
    NC_CHECK(rule.contracted_change==(rank<=rule.contracted_changes));
    seen[abc]=true;
    const auto limit=report.work;
    NC_CHECK(!unlink(paths[2]));
    reject({.work_limit=limit-1,.replace_rule=rank});
  }
  reject({.replace_rule=3});
  NC_CHECK(report.replacement.alternatives==2 && err.code==errc::unsupported);
  NC_CHECK(!exchange(inputs,1,paths[2],{.replace_rule=1},report,err) && !report.verified);
}
