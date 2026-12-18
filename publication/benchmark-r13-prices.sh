#!/usr/bin/env bash
# Reprice three consecutive d3 banks independently, preserving
# the actual discovery slates as the labels. Reuse an existing priced bundle
# with --analyze. No later bank participates in earlier pricing or scoring.
set -euo pipefail
export LC_ALL=C
die() { echo "benchmark-r13-prices: $*" >&2; exit 1; }
(( $# >= 2 && $# <= 4 )) || die 'usage: benchmark-r13-prices.sh R13_DIR OUT_DIR [CPU [--analyze]]'
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
s=$(realpath -e -- "$1")
bin=$s/single/larch3
cpu=${3:-6}
[[ $cpu =~ ^[0-9]+$ && ( $# -lt 4 || $4 == --analyze ) ]] || die 'invalid CPU or option'
taskset -cp "$cpu" $$ >/dev/null
if (( $# < 4 )); then mkdir -- "$2"; fi
out=$(realpath -e -- "$2")
src=("$s/panel/d3/a" "$s/fast/growth/d3step/fast/run" "$s/fast/follow/1/run" "$s/fast/follow/2/run")
pin=(33c71163dcb7f9b34fa15e9bc81541b95ba605c9ac500967bfa9bb9bf13b7c0c
     8f2788d09975733cab8b56784f5e22e88b28eddfd886be10b9282c8fa168e9d1
     7a9c1f2ff839078cb08f41ae4b3e7000cbdb79d93a13d39a81d6e00fe5b433c8
     be9e7af14516cd0691200a9f1c4cc8f3d4cfde8b97f6db2ad8e15628c421c3ba)
fields() { awk -v keys="$2" -f "$here/bench-json.awk" "$1"; }
digest() { sha256sum | cut -d' ' -f1; }
tab() { local IFS=$'\t'; printf '%s\n' "$*"; }
[[ $(digest < "$bin") == 10eb2e9b6d749d9c5e74fbf57e7de4598461aef618f2120c4423aaa50b01f7d8 ]] ||
    die 'unexpected archived repricer'
if (( $# < 4 )); then
    date -u +%s > "$out/start.utc"
    sha256sum "$bin" > "$out/inputs.sha256"
fi
for i in 1 2 3; do
    original=${src[i]}
    [[ $(cd "$original" && sha256sum source.pb proof.txt discovery.bin | digest) == "${pin[i]}" ]] ||
        die "unexpected frozen bank $i"
    if (( $# == 4 )); then continue; fi
    sha256sum "$original"/{source.pb,proof.txt,discovery.bin,RESULT.json} >> "$out/inputs.sha256"
    cmd=(taskset -c "$cpu" env PATH=/nonexistent "$bin" refit --resume "$original" --fast --history
         --work 200000000000 --verify-work 120000000000 --memory-mib 4096 --seconds 1200 --out "$out/$i")
    { printf '%q ' "${cmd[@]}"; echo; } > "$out/$i.cmd"
    "${cmd[@]}" > "$out/$i.json" 2> "$out/$i.err"
done
sha256sum --quiet -c "$out/inputs.sha256"
if (( $# < 4 )); then date -u +%s > "$out/complete.utc"; fi
cd -- "$out"
tab step rows original_n original_d original_lb original_paid refit_n refit_d refit_lb refit_paid \
    work verify_work history_work elapsed_ns opening_sha256 refit_sha256 > fits.tsv
keys='numerator denominator lower_bound paid'
for i in 0 1 2 3; do
    original=${src[i]}
    priced=$i
    if (( !i )); then priced=$original; else cmp "$i.json" "$priced/RESULT.json"; fi
    proof=$(digest < "$original/proof.txt")
    [[ $(awk -F '\t' '$1=="P" {print $3}' "$priced/HISTORY.tsv") == "$proof" ]] || die "input receipt $i"
    [[ $(fields "$priced/RESULT.json" 'verified history fast converged limited history_frames rounds') == "$(tab true true true true false 1 0)" &&
       $(fields "$priced/RESULT.json" history_sha256) == "$(digest < "$priced/HISTORY.tsv")" ]] || die "invalid refit $i"
    if (( !i )); then
        [[ $proof == "${pin[0]}" &&
           $(fields "$priced/RESULT.json" history_sha256) == 4007a8276d3b6cc25bfb7f5c979a3a60ff6e0f230c93fd17b33a731022c4251b ]] ||
            die 'unexpected pre-step'
    else
        cmp "$original/source.pb" "$priced/source.pb"
        [[ $(fields "$original/../replay.json" 'verified lower_bound upper_bound proof_sha256') == \
           "$(tab true "$(fields "$original/RESULT.json" lower_bound)" 9364 "$proof")" ]] || die "discovery replay $i"
    fi
    tab "$i" "$(fields "$original/RESULT.json" "final_rows $keys")" \
        "$(fields "$priced/RESULT.json" "$keys work verify_work history_work elapsed_ns")" \
        "$proof" "$(digest < "$priced/proof.txt")" >> fits.tsv
done

# Reuse the R13 one-frame reader. Check signed loads and both slates again
# as integers, including any rational reconstruction by the fresh solve.
cat > analysis.cpp <<'CPP'
#include "benchmark-r13-forecast-data.hpp"
#include <iomanip>
using namespace partner;
using namespace std;
using I = int64_t;
struct Fit {
  I n, d, lb, paid;
};

void charges(const string &path, const Bank &bank, int step, I base, ofstream &audit) {
  string line;
  ifstream fits("fits.tsv");
  for(int j=0;j<=step+1;++j) check(bool(getline(fits,line)), "missing result");
  auto r=split(line,'\t');
  check(r.size()==16 && num(r[0])==step && num<size_t>(r[1])==bank.rows.size(),"result extent");
  auto unpack=[&](int i){return Fit{num<I>(r[i]),num<I>(r[i+1]),num<I>(r[i+2]),num<I>(r[i+3])};};
  const Fit f[]{unpack(2),unpack(6)};
  using Big=__int128_t;
  vector<Big> loads[2];
  vector<I> mass[2];
  Big sum[2]{};
  I count[2]{};
  for(int j=0;j<2;++j) {
    check(f[j].d>0 && f[j].lb==(f[j].n+f[j].d-1)/f[j].d, "rounding");
    loads[j].resize(bank.columns); mass[j].resize(bank.rows.size()); sum[j]=base*f[j].d;
  }
  ifstream in(path);
  while(getline(in,line)){
    if(line[0]!='M' && line[0]!='F' && line[0]!='D') continue;
    auto t=split(line,'\t');
    if(t[0]=="F"){
      check(num<I>(t[7])==f[1].n && num<I>(t[8])==f[1].d && num<I>(t[9])==f[1].lb,
            "refit charge metadata");
    } else if(t[0]=="M"){
      int k=t[1]=="-1"?0:1, i=bank.row(t[3]);
      auto &row=bank.rows[i];
      Big u=Big(num<I>(t[4]))*f[k].d;
      I d=num<I>(t[5]);
      check(d>0 && u>0 && u%d==0 && u/d<=INT64_MAX && (u/d)%row.div==0,"mass scale");
      mass[k][i]=u/d;
      ++count[k];
      auto z=(u/d)/row.div;
      sum[k]+=z*row.rhs;
      for(auto [j,c]:row.cells) loads[k][j]+=z*c;
    } else {
      int j=num(t[3]);
      check(loads[1].at(j)+num<I>(t[5])==(j<bank.sites?f[1].d:0),"signed residual");
    }
  }
  for(int k=0;k<2;++k){
    check(sum[k]==f[k].n && count[k]==f[k].paid,"reported charge or slate size");
    for(int j=0;j<bank.columns;++j)
      check(loads[k][j]<=(j<bank.sites?f[k].d:0),"excess load");
  }
  int changed=0,entered=0,exited=0;
  long double worst=0,l1=0;
  for(size_t i=0;i<bank.rows.size();++i){
    Big delta=Big(mass[1][i])*f[0].d-Big(mass[0][i])*f[1].d;
    long double shift=abs((long double)delta/f[0].d/f[1].d);
    worst=max(worst,shift); l1+=shift;
    changed+=delta!=0;
    entered+=!mass[0][i]&&mass[1][i];
    exited+=mass[0][i]&&!mass[1][i];
  }
  auto diff=(long double)(Big(f[1].n)*f[0].d-Big(f[0].n)*f[1].d)/f[0].d/f[1].d;
  audit<<step<<'\t'<<changed<<'\t'<<entered<<'\t'<<exited<<'\t'<<worst<<'\t'<<l1<<'\t'<<diff<<'\n';
}

// Features accept only the two snapshots available at decision time.
// All prices for a region are indexed by the same frozen site/block keys.
struct Example {
  int i;
  double oldMass, oldSlack, slack, cancelled, width;
  bool paid{};
};
vector<Example> features(const Bank& prev,const Bank& now){
  vector<Example> v;
  for(size_t i=0;i<prev.rows.size();++i){
    int id=prev.later(i,now);
    if(now.initial[id]>0) continue;
    const auto &r=prev.rows[i];
    double a=-double(r.rhs),b=a,total=0,width=0;
    for(auto [j,c]:r.cells){
      a+=c*prev.dual[j]; b+=c*now.dual[j];
      total+=abs(c*(now.dual[j]-prev.dual[j]));
      width+=abs(c);
    }
    check(width>0, "empty inequality");
    v.push_back({id,prev.initial[i],a/r.div,b/r.div,
      max(0.,total-abs(a-b))/(2*r.div),width/r.div});
  }
  return v;
}

using Score=array<I,4>;
I q(double x){return llround(x*1e7);}
template<class Key> void rank_rows(ofstream &out,int step,const string &group,
                             const vector<Example> &all,const string &method,Key key){
  map<Score,pair<int,int>,greater<Score>> ties;
  int p=0;
  for(const auto& row:all) {
    auto &[n,y]=ties[key(row)];
    ++n; y+=row.paid; p+=row.paid;
  }
  int neg=int(all.size())-p, seen=0;
  double wins=0;
  double hits[3]{};
  const int ks[]{50,200,500};
  for(auto [s,t]:ties) {
    auto [n,y]=t;
    neg-=n-y;
    wins+=y*(neg+.5*(n-y));
    for(int k=0;k<3;++k) hits[k]+=double(y)*clamp(ks[k]-seen,0,n)/n;
    seen+=n;
  }
  out<<step<<'\t'<<group<<'\t'<<method<<'\t'<<seen<<'\t'<<p<<'\t';
  if(!p||seen==p) out<<"NA"; else out<<wins/p/(seen-p);
  for(auto k:hits) out<<'\t'<<k;
  out<<'\n';
}
void metrics(ofstream& out,int step,const string &name,const vector<Example>& rows){
  auto score=[&](const string &method,auto key){rank_rows(out,step,name,rows,method,key);};
  score("latest",[](auto x){return Score{-q(x.slack),0};});
  score("older_mass",[](auto x){return Score{q(x.oldMass),0};});
  score("closing",[](auto x){return Score{q(x.oldSlack-x.slack),0};});
  score("linear",[](auto x){return Score{q(x.oldSlack-2*x.slack),0};});
  score("width",[](auto x){return Score{q(x.width),0};});
  score("cancelled",[](auto x){return Score{q(x.cancelled/x.width),0};});
  score("latest_mass",[](auto x){return Score{-q(x.slack),q(x.oldMass)};});
  score("latest_closing",[](auto x){return Score{-q(x.slack),q(x.oldSlack-x.slack)};});
  score("latest_cancelled",[](auto x){return Score{-q(x.slack),q(x.cancelled/x.width)};});
  score("latest_width",[](auto x){return Score{-q(x.slack),q(x.width)};});
  score("mass_latest_width",[](auto x){return Score{q(x.oldMass),-q(x.slack),q(x.width)};});
  score("mass_latest_width_cancelled",[](auto x){return Score{q(x.oldMass),-q(x.slack),q(x.width),q(x.cancelled/x.width)};});
}

// Exact matched comparisons inside the current zero slack bin. Average
// over all eligible pairs and over comparable positive rows separately.
template<class Key> void matched(ofstream& out, int step, const string& cohort,
                   const Bank& bank,const vector<Example>& rows,const string& method,Key score){
  I pairs=0, positive=0, comparable=0;
  double wins=0, mean=0;
  for(auto &x:rows) if(x.paid) {
    ++positive;
    I n=0;
    double w=0;
    for(auto &y:rows) if(!y.paid && bank.rows[x.i].kind==bank.rows[y.i].kind &&
                            q(x.width)==q(y.width)) {
      ++n;
      auto u=score(x),v=score(y);
      w+=u>v?1.:u==v?.5:0.;
    }
    if(n){++comparable; pairs+=n; wins+=w; mean+=w/n;}
  }
  check(comparable>0,"empty matched cohort");
  out<<step<<'\t'<<cohort<<'\t'<<method<<'\t'<<positive<<'\t'<<comparable<<'\t'<<pairs
     <<'\t'<<wins/pairs<<'\t'<<mean/comparable<<'\n';
}
int main(int argc,char** argv) try {
  check(argc==5,"expected four price files");
  ofstream audit("charges.tsv"), scores("scores.tsv"), rows("candidates.tsv"), support("transitions.tsv");
  ofstream controls("matched.tsv");
  for(auto *f:{&audit,&scores,&rows,&support,&controls}) {
    f->exceptions(ios::badbit|ios::failbit);
    *f<<setprecision(12);
  }
  audit<<"step\tchanged_masses\tentered\texited\tmax_abs_delta\tl1_delta\tcharge_delta\n";
  scores<<"origin\tcohort\trule\trows\tpositive\tauc\thits50\thits200\thits500\n";
  rows<<"origin\trow\tfamily\twidth\tolder_mass\tolder_slack\tslack\tcancelled\tnext_mass\n";
  support<<"origin\tnext_paid\tpersist\tscored\ttoo_recent\tnew\n";
  controls<<"origin\tcohort\trule\tpositives\tmatched_positives\tpairs\tpair_auc\tpositive_auc\n";
  vector<Record> history;
  for(int t=0;t<4;++t){
    history.emplace_back(argv[t+1]);
    const auto &h=history.back();
    check(h.mode=="full" && h.converged,"not a full converged frame");
    charges(argv[t+1],h.side[0],t,h.base,audit);
    if(t) {
      history[t-1].same_data(h);
      history[t-1].side[0].match(h.side[0],false);
    }
  }
  for(int t=1;t<=2;++t) {
    auto &prev=history[t-1].side[0], &now=history[t].side[0];
    auto examples=features(prev,now);
    // Attach the original next discovery's payments only after scoring inputs
    // are frozen. Never use a future row key or its prices as a predictor.
    auto &next=history[t+1].side[0];
    vector<Example> inactive,tight,tightInactive,incidence;
    int hits=0, paid=0,persist=0,recent=0,admitted=0;
    for(auto &x:examples) {
      double value=next.initial[now.later(x.i,next)];
      x.paid=value>0;
      hits+=x.paid;
      if(x.oldMass==0) inactive.push_back(x);
      if(q(x.slack)==0){
        tight.push_back(x);
        if(x.oldMass==0) tightInactive.push_back(x);
      }
      const auto& row=now.rows[x.i];
      if(row.kind==3) incidence.push_back(x);
      rows<<t<<'\t'<<now.id(x.i)<<'\t'<<row.family(now.sites)<<'\t'<<x.width<<'\t'<<x.oldMass
          <<'\t'<<x.oldSlack<<'\t'<<x.slack<<'\t'<<x.cancelled<<'\t'<<value<<'\n';
    }
    for(size_t i=0;i<next.rows.size();++i) if(next.initial[i]>0) {
      ++paid;
      const auto offset=i<size_t(next.np)?i:i-next.np;
      auto exists=[&](const Bank& b){return offset<(i<size_t(next.np)?size_t(b.np):b.rows.size()-b.np);};
      if(!exists(now)) ++admitted;
      else if(now.initial[i<size_t(next.np)?i:offset+now.np]>0) ++persist;
      else if(!exists(prev)) ++recent;
    }
    check(paid==persist+hits+recent+admitted,"unaccounted payment");
    support<<t<<'\t'<<paid<<'\t'<<persist<<'\t'<<hits<<'\t'<<recent<<'\t'<<admitted<<'\n';
    metrics(scores,t,"all",examples);
    metrics(scores,t,"inactive_both",inactive);
    metrics(scores,t,"tight",tight);
    metrics(scores,t,"tight_inactive_both",tightInactive);
    metrics(scores,t,"incidence",incidence);
    auto compare=[&](const string& name,const vector<Example>& cohort){
      matched(controls,t,name,now,cohort,"closing",[](auto x){return q(x.oldSlack-x.slack);});
      matched(controls,t,name,now,cohort,"cancelled",[](auto x){return q(x.cancelled/x.width);});
    };
    compare("tight_inactive_both",tightInactive);
    erase_if(tightInactive,[&](auto &x){return now.rows[x.i].kind!=3;});
    compare("tight_inactive_incidence",tightInactive);
  }
  audit.close(); scores.close(); support.close(); rows.close(); controls.close();
} catch(const exception& e){ cerr<<e.what()<<'\n'; return 1; }
CPP
"${CXX:-g++}" -std=c++20 -Wall -Wextra -O2 -I"$here" analysis.cpp -o analysis
./analysis "${src[0]}/HISTORY.tsv" {1,2,3}/HISTORY.tsv
sha256sum "$here"/benchmark-r13-{prices.sh,forecast-data.hpp} "${src[0]}"/{RESULT.json,HISTORY.tsv} > analysis-inputs.sha256
find . -type f ! -path ./SHA256SUMS -print0 | sort -z | xargs -0 sha256sum > SHA256SUMS
cat charges.tsv transitions.tsv
awk -F '\t' 'NR==1 || $2=="all"' scores.tsv
