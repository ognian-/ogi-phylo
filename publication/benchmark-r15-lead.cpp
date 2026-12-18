// Replay just the native incidence separator with a frozen opening.
// This executable never reads a later batch or invokes LP pricing.
#include "../src/larch3_certificate_cli.hpp"
#include "../src/topology_certify_verify_internal.hpp"
#include "../src/topology_certify_discovery_state.hpp"
#include "../src/topology_certify_widen.hpp"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

using namespace matsen;
using namespace matsen::larch3;
using namespace matsen::larch3::topology_receipt_detail;
using U = unsigned long long;
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"lead replay failed at line %d: %s\n", __LINE__, #x); exit(1); } } while (0)

int main(int argc, char** argv) {
  CHECK(argc==4 || argc==5);
  const bool produce=argc==5 && !strcmp(argv[4],"produce");
  const bool cursors=argc==5 && !strcmp(argv[4],"cursors");
  CHECK(argc==4 || produce || cursors);
  memory_budget memory{4ULL << 30};
  topology_bound_meter work{200'000'000'000};
  error err{};
  verified_opening v{memory};
  discovery_state data{memory};
  bool witness{}, plan{};
  CHECK(open_refit_input(argv[1], v, witness, plan, memory, work, err));
  char path[4096]{};
  CHECK(snprintf(path,sizeof(path),"%s/discovery.bin",argv[1])<int(sizeof(path)));
  CHECK(load_discovery(path,v.expected,v.input,v.structure,v.weights,data,memory,work,err,nullptr,true));
  const auto& rows=data.rows;
  const auto n=rows.primitives.size();
  CHECK(v.input.sites==3221 && data.bank.columns==12951 && n==48722);
  buffer<double> live{memory,true};
  buffer<hybrid_primitive> active{memory,true};
  CHECK(live.resize(data.bank.columns,err));
  auto seed = [&](size_t i) {
    CHECK(i<n);
    const auto& p=rows.primitives[i];
    if (p.kind==hybrid_kind::incidence) CHECK(active.push(p,err));
  };
  auto* in=fopen(argv[2],"r");
  CHECK(in);
  size_t used{}, paid{}, operands{};
  char line[256];
  while (fgets(line,sizeof(line),in)) {
    U id{}, bits{}, den{};
    char kind{};
    if (sscanf(line,"D 0 0 %llu %llu",&id,&bits)==2) {
      CHECK(id==used++ && id<live.size());
      memcpy(&live[id],&bits,sizeof(bits));
    } else {
      CHECK(sscanf(line,"M 0 0 %c%llu %llu %llu",&kind,&id,&bits,&den)==4 && bits && den);
      ++paid;
      if (kind=='p') seed(id);
      else {
        CHECK(kind=='g' && id<rows.cuts.size());
        const auto& cut=rows.cuts[id];
        for (size_t j=0;j<cut.count;++j) {
          const auto& z=rows.inputs[cut.first+j];
          if (z.multiplier) {seed(z.row); ++operands;}
        }
      }
    }
  }
  CHECK(!ferror(in) && used==live.size() && paid && !active.empty());
  fclose(in);
  fprintf(stderr,"opening work %llu payments %zu cut_operands %zu incidence %zu pass %llu\n",
          U(work.used),paid,operands,active.size(),U(data.progress.pass));
  auto* log=fopen(argv[3],"w");
  CHECK(log);
  fputs("policy\toffset\tpass\tstage\tparents\tcursor\tgroups\tseeds\tsingles\tjoins\tdoubles\tpairs\twide\twidest\trows\twork\tlimited\n",log);
  puts("policy\toffset\tindex\tdebit\tlabels");
  auto run = [&](const char* policy, size_t offset, widen_frontier& frontier) {
    topology_bound_meter lease{900'000'000};
    widen_batch batch{memory};
    frontier.bootstrap=true;
    const auto pass=data.progress.pass+(cursors?0:offset);
    CHECK(discover_widen(v.input,v.structure,live.data(),live.size(),active.data(),active.size(),
                         rows.labels.data(),rows.labels.size(),{16,12000,1500,true,pass,true},
                         memory,lease,batch,err,&frontier));
    fprintf(log,"%s\t%zu\t%llu\t%llu\t%zu\t%zu\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%zu\t%llu\t%d\n",
            policy,offset,U(pass),U(frontier.initial_stage+frontier.generation),frontier.parents.size(),
            frontier.cursor,U(batch.groups),U(batch.seeds),U(batch.extensions),U(batch.glues),U(batch.doubles),
            U(batch.pairs),U(batch.wide_groups),U(batch.widest),batch.rows.size(),U(lease.used),batch.truncated);
    fflush(log);
    size_t i{};
    for (const auto& p:batch.rows) {
      CHECK(p.kind==hybrid_kind::incidence);
      printf("%s\t%zu\t%zu\t%llu\t",policy,offset,i++,U(p.index));
      for (size_t j=0;j<p.count;++j) {
        const auto& l=batch.labels[p.first+j];
        printf("%s%llu:%llu",j?",":"",U(l.block),U(l.tip));
      }
      putchar('\n');
    }
    fflush(stdout);
  };
  widen_frontier carry{memory};
  run("opening",0,carry);
  if (cursors) {
    // At fixed pass, freeze all cursor fields except the chosen one.
    // Reuse the opening's unique, ordered set of paid parent supports.
    auto variant = [&](const char* policy, size_t offset, unsigned field) {
      widen_frontier copy{memory};
      for (auto v:carry.index) CHECK(copy.index.push(v,err));
      for (auto p:carry.parents) {
        p.seen=0;
        p.single=field==1?p.single:field==4?offset:0;
        p.pair=field==2?p.pair:0;
        p.partner=field==3?p.partner:0;
        CHECK(copy.parents.push(p,err));
      }
      run(policy,offset,copy);
    };
    variant("reset",0,0);
    for (size_t cursor:{64u,72u,80u,88u}) variant("stride",cursor,4);
    run("fixed",1,carry);
    run("fixed",2,carry);
    variant("single",3,1);
    variant("pair",3,2);
    variant("partner",3,3);
    run("fixed",3,carry);
    CHECK(!ferror(stdout) && !fclose(log));
    return 0;
  }
  for (size_t turn=1;turn<=(produce?3u:4u);++turn) {
    run("carry",turn,carry);
    if (produce) continue;
    widen_frontier fresh{memory};
    run("pass",turn,fresh);
    if (carry.initial_stage<4) {
      widen_frontier phase{memory};
      phase.initial_stage=carry.initial_stage;
      phase.generation=turn;
      run("phase",turn,phase);
    }
  }
  CHECK(!ferror(stdout) && !fclose(log));
  return 0;
}
