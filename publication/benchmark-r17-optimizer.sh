#!/usr/bin/env bash
# Offline readback only. No binary, source tree, proof bank or live process is opened.
set -euo pipefail
if [[ $# != 1 || ! -d $1 ]]; then
    echo "usage: $0 R17_ARCHIVE_ROOT" >&2
    exit 2
fi
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
exec perl - "$1" "$here/benchmark-r17-release.tsv" <<'PERL'
use strict;
use warnings;
use JSON::PP qw(decode_json);
use List::Util qw(sum0 min);
my ($root,$pins)=@ARGV;
my @keys=qw(panel case trial phase threads initial
  frontier_search optimizer_seconds optimizer_wall_ns optimizer_stop spr_seconds
  leader_width leader_passes leader_checked leader_tree leader_UA leader_stop leader_pulse_limit
  leader_stagnation_limit leader_drift_started leader_drift leader_escapes leader_pairs
  leader_strict_moves leader_wall_ns spr_workers spr_checked spr_censored spr_stalled
  spr_pulse_capped spr_time_limited spr_strict_workers spr_pairs spr_strict_moves
  spr_full_passes spr_pulses spr_escapes spr_worker_wall_ns spr_width_ns
  spr_best_checked spr_handoff_tree spr_donors spr_donor_work plateau_tree plateau_stop
  tbr_work tbr_handoff_work tbr_passes_logged tbr_unrestricted tbr_continued
  tbr_strict tbr_gain tbr_evaluations tbr_unitemized_work
  horizon_stop trajectory_work audit_work direct_work direct_horizon_work direct_horizon_tree
  direct_end_tree direct_strict_repairs direct_gain family_work screen_work family_strict_repairs family_gain
  literal_work literal_tree normalized_work normalized_tree
  optimizer_tree optimizer_UA solution_tree solution_UA solution_upper solution_lower replay);
sub tab {print join("\t",map {defined $_ ? $_ : '-'} @_),"\n" or die $!}
sub readfile {open my $f,'<:raw',$_[0] or die "$_[0] $!";local $/;return scalar <$f>}
sub json {return -s $_[0] ? decode_json(readfile($_[0])) : undef}
sub stop {
    my ($w)=@_;
    # radius_spr_optimizer_stop::neutral_pulse_limit covers both reasons.
    my @names=qw(none full_plateau pass_limit commit_limit source_limit pair_limit
                 time_limit cancelled resource_limit invalid pulse_cap neutral_pair_limit regional_plateau);
    return 'stagnation' if $w->{stalled};
    return $names[$w->{native_stop}] // die "unknown SPR stop $w->{native_stop}\n";
}
sub workers {
    my ($r,$dir)=@_;
    my $ledger="$dir/search/LEDGER.jsonl";
    return unless -s $ledger;
    open my $f,'<:raw',$ledger or die "$ledger $!";
    my @w;
    while (<$f>) {
        last unless /\n\z/;  # Allow an in-flight tail while a worker is publishing.
        my $j=decode_json($_);
        push @w,$j if $j->{event} eq 'spr-worker';
        $r->{spr_handoff_tree}=$j->{latest_exact_total} if $j->{event} eq 'spr-handoff';
    }
    return unless @w;
    my @lead=grep {$_->{leader}} @w;
    die "$ledger unexpected leader count or width retry\n" if @lead>1 ||
        grep {$_->{requested_width}>4 || $_->{requested_width}!=$_->{width}} @w;
    if (my $l=$lead[0]) {
        @$r{qw(leader_width leader_passes leader_pulse_limit leader_stagnation_limit
               leader_drift_started leader_drift leader_escapes leader_pairs leader_strict_moves leader_wall_ns)}
          =@$l{qw(width full_passes pulse_limit neutral_stagnation drift_started drift_completed
                  neutral_escapes pairs_considered strict_gains wall_ns)};
        $r->{leader_stop}=stop($l);
        $r->{leader_checked}=$l->{checked};
        @$r{qw(leader_tree leader_UA)}=@$l{qw(TOTAL actual_UA)} if $l->{checked};
    }
    my @checked=grep {$_->{checked}} @w;
    $r->{spr_workers}=scalar @w;
    $r->{spr_checked}=scalar @checked;
    $r->{spr_best_checked}=min(map {$_->{TOTAL}} @checked) if @checked;
    $r->{spr_strict_workers}=grep {$_->{TOTAL}<$_->{input_total}} @checked;
    $r->{spr_censored}=grep {$_->{censored}} @w;
    $r->{spr_stalled}=grep {stop($_) eq 'stagnation'} @w;
    $r->{spr_pulse_capped}=grep {stop($_) eq 'pulse_cap'} @w;
    $r->{spr_time_limited}=grep {stop($_) eq 'time_limit'} @w;
    @$r{qw(spr_pairs spr_strict_moves spr_full_passes spr_pulses spr_escapes spr_worker_wall_ns)}
      =map {my $k=$_; sum0(map {$_->{$k}} @w)}
        qw(pairs_considered strict_gains full_passes drift_completed neutral_escapes wall_ns);
    $r->{spr_width_ns}=sum0(map {$_->{width}*$_->{wall_ns}} @w);
}
sub optimize {
    my ($r,$o,$dir)=@_;
    my ($s,$h,$p)=@$o{qw(settings handoff passes)};
    die "$dir inconsistent optimizer result\n" unless $o->{controller} eq 'optimize' &&
        $o->{upper_bound}==$o->{best_checked}{TOTAL} && $o->{actual_UA}==$o->{best_checked}{actual_UA};
    @$r{qw(optimizer_tree optimizer_UA optimizer_wall_ns optimizer_stop plateau_tree plateau_stop tbr_work)}
      =@$o{qw(upper_bound actual_UA wall_ns stop plateau_total plateau_stop tbr_work)};
    @$r{qw(frontier_search optimizer_seconds spr_seconds)}=@$s{qw(frontier_search seconds spr_seconds)};
    if (my $l=$o->{leader}) {
        @$r{qw(leader_tree leader_UA leader_passes leader_drift leader_escapes)}
          =@$l{qw(total actual_UA full_passes drift escapes)} if $l->{saved};
    }
    $r->{spr_donors}=$h->{donors};
    $r->{tbr_handoff_work}=$h->{work} // 0;
    $r->{tbr_passes_logged}=scalar @$p;
    $r->{tbr_unrestricted}=grep {!$_->{positions}} @$p;
    $r->{tbr_continued}=grep {$_->{continued_offer}} @$p;
    $r->{tbr_strict}=($h->{strict} // 0)+scalar grep {$_->{strict}} @$p;
    $r->{tbr_evaluations}=($h->{evaluations} // 0)+sum0(map {$_->{evaluations}} @$p);
    $r->{tbr_unitemized_work}=$o->{tbr_work}-$r->{tbr_handoff_work}-sum0(map {$_->{work}} @$p);
    die "$dir inconsistent TBR charge\n" if $r->{tbr_unitemized_work}<0 || $o->{tbr_work}>$s->{tbr_work};
    $r->{tbr_gain}=$h->{strict} ? $h->{opening}-$h->{checked} : 0;
    my $owner=$o->{opening_total};
    for (@$p) {
        $r->{tbr_gain}+=$owner-$_->{checked} if $_->{strict};
        $owner=$_->{checked};
    }
    my $a=$o->{family} or return;
    @$r{qw(horizon_stop direct_work direct_horizon_work direct_horizon_tree family_work screen_work)}
      =@$a{qw(stop direct_work direct_horizon_work direct_total work screen_work)};
    @$r{qw(trajectory_work audit_work)}=@{$o->{trajectory}}{qw(work audit_work)};
    my $events=$o->{founders}{events};
    my $charge=sum0(map {$_->{work}+$_->{selection_work}+$_->{publication_work}} @$events);
    die "$dir inconsistent founder charge\n" unless $charge==$r->{trajectory_work} &&
        $charge==$a->{direct_work}+$a->{work};
    my @strict=grep {$_->{verified} && $_->{kind}=~/^(indexed|pairs|current|wide)$/} @$events;
    $r->{direct_strict_repairs}=grep {!$_->{side}} @strict;
    $r->{family_strict_repairs}=grep {$_->{side}} @strict;
    my @direct=grep {$_->{verified} && !$_->{side}} @$events;
    if (@direct) {
        $r->{direct_end_tree}=min(map {$_->{total}} @direct);
        $r->{direct_gain}=$direct[0]{total}-$r->{direct_end_tree};
        $r->{family_gain}=$r->{direct_end_tree}-$r->{optimizer_tree} if $r->{family_work};
    }
    for my $mode (qw(literal normalized)) {
        $r->{$mode.'_work'}=$a->{$mode}{work};
        $r->{$mode.'_tree'}=$a->{$mode}{total} if $a->{$mode}{complete};
    }
}
sub summarize {
    my ($r,$pin)=@_;
    my $d="$root/$r->{panel}/$r->{case}";
    my $dir="$d/solution/optimization";
    if (-s "$d/request.tsv") {
        my @v=split /\t/,readfile("$d/request.tsv");
        die "$d request mismatch\n" unless @v==10 && $v[0] eq $r->{case};
        @$r{qw(trial threads)}=@v[1,4];
    }
    my $run=json("$d/solution/RUN.json");
    my $s=json("$d/solution/RESULT.json");
    my $o=json("$dir/RESULT.json");
    my $search=json("$dir/search/RESULT.json");
    $r->{phase}=$run && $run->{closed_early} ? 'closed_early' :
        $run && !$run->{optimized} ? 'no_optimization' : $s && $o ? 'complete' :
        $s ? 'missing_optimizer' : -s "$d/solve.time" ? 'failed' : $o ? 'optimizer_done' :
        -d $d ? 'pending' : 'missing';
    workers($r,$dir);
    if ($search && $search->{handoff}) {
        @$r{qw(spr_donor_work spr_handoff_tree spr_donors)}
          =@{$search->{handoff}}{qw(spr_donor_work latest_exact_total spr_donors)};
        $r->{spr_seconds}=$search->{settings}{spr_seconds};
        $r->{plateau_tree}=$search->{best_checked}{score}{TOTAL};
        $r->{plateau_stop}=$search->{optimizer_stop};
    }
    for my $j (grep {defined} ($o,$s)) {
        die "$d observation mismatch\n" unless $j->{observations_sha256} eq $pin->[8] &&
            $j->{reference_sha256} eq $pin->[9];
    }
    optimize($r,$o,$dir) if $o;
    return unless $s;
    die "$d solution mismatch\n" unless $s->{controller} eq 'solve' && $s->{verified} &&
        $s->{source_sha256} eq $pin->[2];
    @$r{qw(solution_tree solution_UA solution_upper solution_lower)}=@$s{qw(witness_total actual_UA upper_bound lower_bound)};
    if (-s "$d/replay.time") {
        $r->{replay}=readfile("$d/replay.time") =~ /^0\t/ && -s "$d/replay.json" &&
            readfile("$d/replay.json") eq readfile("$d/solution/RESULT.json") ? 'match' : 'failed';
    }
}
open my $f,'<',$pins or die "$pins $!";
scalar <$f>;
my @cases=map {chomp; [split /\t/]} <$f>;
tab(@keys);
for my $panel (qw(cold repeat)) {
    for my $pin (@cases) {
        my %r=(case=>$pin->[0],panel=>$panel);
        summarize(\%r,$pin);
        $r{initial}=$pin->[3] if $r{trial};
        tab(@r{@keys});
    }
}
PERL
