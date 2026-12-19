#!/usr/bin/env perl
# Reconcile the four common-prefix comparisons. Search and independent
# solution verification are performed by the two depth drivers.
use strict;
use warnings;
use Digest::SHA;
use FindBin qw($Bin);
use JSON::PP qw(decode_json);
use List::Util qw(sum);

sub load {
    my ($path) = @_;
    open my $h, '<:raw', $path or die "$path: $!";
    local $/;
    return <$h>;
}
sub digest {
    my ($path) = @_;
    open my $h, '<:raw', $path or die "$path: $!";
    return Digest::SHA->new(256)->addfile($h)->hexdigest;
}
sub table {
    my ($path) = @_;
    my ($header, @lines) = split /\n/, load($path);
    my @keys = split /\t/, $header;
    return map {
        my @values = split /\t/, $_, -1;
        die "bad row in $path\n" unless @values == @keys;
        my %r;
        @r{@keys} = @values;
        \%r;
    } @lines;
}
sub emit {
    my ($file, @row) = @_;
    print $file join("\t", map { defined $_ ? $_ : '-' } @row), "\n" or die $!;
}
sub same {
    my ($actual, $expected, $what) = @_;
    die "$what mismatch\n" unless defined $actual && defined $expected && $actual eq $expected;
}

@ARGV == 3 or die "usage: $0 R17_ARCHIVE DEPTH_DIRECTORY NEW_REPORT_DIRECTORY\n";
my ($base, $depth, $out) = @ARGV;
mkdir $out or die "$out: $!";
open my $paths, '>', "$out/R18-depth.tsv" or die $!;
open my $calls, '>', "$out/R18-depth-calls.tsv" or die $!;
emit($paths, qw(case budget version trial resume_step prefix_work prefix_verify lower_before
    producer_limit verify_limit prior_recheck_work calls work verify_work lower tree
    literal_sha256 parent_state_sha256 stall_state_sha256 proof_sha256));
emit($calls, qw(case budget version stage policy result selected cap work verify_work
    total_work total_verify lower pack_n pack_d restored rows passes solves refit_rounds
    restore_limited restore_work startup_work receipt_ns call_ns load_ns replay_ns
    proof_sha256 state_sha256 manual proof_match state_match));

my %pins = map { $_->{case} => $_ } table("$Bin/benchmark-r18-release.tsv");
my @cold = table("$Bin/R17-cold-stages.tsv");
my ($cross) = grep { $_->{panel} eq 'cold' } table("$Bin/R17-d4-recovery.tsv");

for my $arm (qw(d1-original d3-original d4-original d4-crossing)) {
    my ($id, $budget) = split /-/, $arm;
    my $pin = $pins{$id};
    my $orig = "$base/cold/$id/solution";
    my $dir = "$depth/$arm";
    my %manual = (1 => "switch-$id");
    @manual{2,3} = ('depth-tail-d4', 'depth-more-d4') if $arm eq 'd4-crossing';
    my ($limit) = table("$dir/limits.tsv");
    my $old = decode_json(load("$orig/RUN.json"));
    my $new = decode_json(load("$dir/run/RUN.json"));
    my $literal = digest("$orig/witness.pb");
    my @prefix = grep { $_->{case} eq $id } @cold;
    my ($stall) = grep { $_->{stage} > 0 && $_->{saved} eq 'true' && $_->{gain} eq '0' } @prefix;
    my $step = $stall->{stage} - 1;
    my $parent = "$orig/step-$step";
    my $proof = digest("$parent/proof.txt");
    my $state = digest("$parent/discovery.bin");
    my $cap = $budget eq 'crossing' ? $cross->{production_work} : $old->{work_limit};
    my ($work, $verify, $lower) = @{$prefix[$step]}{qw(cumulative_work cumulative_verify_work lower)};
    same($limit->{trial}, $stall->{trial}, 'trial');
    same($limit->{step}, $step, 'resume step');
    same($limit->{prefix}, $work, 'prefix work');
    same($limit->{prefix_verify}, $verify, 'prefix verification');
    same($limit->{budget}, $cap, 'cap');
    same($new->{work_limit} + $work, $cap, 'remaining work');
    same($new->{verify_work_limit} + $verify, $old->{verify_work_limit}, 'remaining verification');
    same($new->{memory_mib}, $old->{memory_mib}, 'memory');
    same($new->{seconds}, $old->{seconds}, 'seconds');
    die "$arm: unexpected controller\n" unless $new->{resume} && !$new->{optimized}
        && $new->{profile} eq 'frontier' && !$new->{retained_prior};
    same(digest("$dir/run/evidence/proof.txt"), $proof, 'initial proof');
    same(digest("$dir/run/evidence/discovery.bin"), $state, 'initial bank');
    same(digest("$dir/run/evidence/source.pb"), $literal, 'initial literal');
    same(digest("$dir/run/witness.pb"), $literal, 'resumed literal');
    same(digest("$dir/run/source.pb"), $pin->{source_sha256}, 'founder');
    same(load("$dir/checked.json"), load("$dir/run/RESULT.json"), 'standalone replay');
    my $checked = decode_json(load("$dir/checked.json"));
    die "$arm: missing independent endpoint\n" unless $checked->{verified};
    same($checked->{$_}, $pin->{$_}, $_) for qw(source_sha256 observations_sha256 reference_sha256);
    same($checked->{witness_sha256}, $literal, 'replayed tree');
    same($checked->{witness_total}, $pin->{tree}, 'replayed tree cost');

    my ($old_stall, $old_proof);
    for my $version (qw(R17 R18)) {
        my $resume = $version eq 'R18';
        my $control = !$resume && $budget eq 'crossing';
        my $root = $resume ? "$dir/run" : $orig;
        my $log = $resume ? $new : $old;
        my $chosen = $log->{winner};
        my @stages = grep { $resume || $_->{stage} > $step } @{$log->{campaign}};
        my ($total, $checks) = ($log->{work}, $log->{verify_work});
        # Only the last three grants change on the high-budget R17 path.
        if ($control) {
            my @tail = table("$depth/control/stages.tsv");
            @stages = ((grep { $_->{stage} <= 4 } @stages), @tail);
            $chosen = $tail[-1]{stage};
            ($total, $checks) = @{$tail[-1]}{qw(cumulative cumulative_verify)};
        }
        my $recheck = 0;
        if ($resume) {
            $recheck = $checks - sum(map { $_->{verify_work} } @stages);
            die "$arm: missing prior replay\n" unless $recheck > 0;
            $total += $work;
            $checks += $verify;
        }
        my ($w, $v, $previous, $lb) = ($work, $verify + $recheck, $proof, $lower);
        my ($stall_pin, $final_proof, $final_lower);
        for my $s (@stages) {
            my $i = $s->{stage};
            my $selected = $i == $chosen;
            my $path = $control && $i > 4 ? "$depth/control/step-$i"
                : $selected ? "$root/certificate" : "$root/step-$i";
            $w += $s->{work};
            $v += $s->{verify_work};
            die "$arm: cap exceeded\n" if $s->{work} > $s->{cap} || $w > $cap || $v > $old->{verify_work_limit};
            my @cols = ($id, $budget, $version, $i, $s->{policy});
            my @cost = (@{$s}{qw(cap work verify_work)}, $w, $v);
            # A failed transaction leaves no RESULT.json or trustworthy
            # partial counters. Keep the two debits and controller duration.
            unless (-e "$path/RESULT.json") {
                die "$path: missing stage\n" unless $resume && !$selected && $s->{limited}
                    && !$s->{lower} && !$s->{saved} && $s->{work} == $s->{cap};
                emit($calls, @cols, 'failed', 0, @cost, ('-') x 7, $s->{refit_rounds},
                    ('-') x 4, $s->{elapsed_ns}, ('-') x 7);
                next;
            }
            my $r = decode_json(load("$path/RESULT.json"));
            my $d = $r->{discovery};
            die "$path: invalid interval\n" unless $r->{verified} && $r->{lower_bound} >= $lb;
            same($r->{$_}, $pin->{$_}, $_) for qw(observations_sha256 reference_sha256);
            same($r->{upper_bound}, $pin->{tree}, 'tree');
            same($r->{source_sha256}, $literal, 'receipt source');
            same(digest("$path/source.pb"), $literal, 'literal');
            same($r->{prior_proof_sha256}, $previous, 'parent proof');
            same($r->{$_}, $s->{$_}, $_) for qw(work verify_work);
            same($d->{"last_$_"}, $s->{$_}, $_) for qw(pack_n pack_d);
            $lb = $r->{lower_bound};
            same($lb, $s->{lower}, 'lower');
            $previous = digest("$path/proof.txt");
            same($previous, $r->{proof_sha256}, 'proof');
            my $bank = $d->{checkpointed} ? digest("$path/discovery.bin") : '-';
            if (!defined $stall_pin) {
                same($lb, $lower, 'integer stall');
                die "$arm: stall lost bank\n" if $bank eq '-';
                $stall_pin = $bank;
                if ($resume) {
                    same($stall_pin, $old_stall, 'stall bank');
                    same($previous, $old_proof, 'stall proof');
                } else {
                    ($old_stall, $old_proof) = ($stall_pin, $previous);
                }
            }
            if ($selected) { ($final_proof, $final_lower) = ($previous, $lb); }
            my ($comparison, $proof_match, $state_match);
            if ($resume && exists $manual{$i}) {
                $comparison = $manual{$i};
                my $m = "$base/$comparison";
                my $check = decode_json(load("$m/checked.json"));
                same($check->{$_}, $pin->{$_}, $_) for qw(observations_sha256 reference_sha256);
                same($check->{source_sha256}, $literal, 'manual source');
                same(digest("$m/run/source.pb"), $literal, 'manual literal');
                same(digest("$m/run/proof.txt"), $check->{proof_sha256}, 'manual receipt');
                $proof_match = $check->{proof_sha256} eq $previous ? 1 : 0;
                $state_match = digest("$m/run/discovery.bin") eq $bank ? 1 : 0;
            }
            emit($calls, @cols, 'checked', $selected ? 1 : 0, @cost, $lb,
                @{$s}{qw(pack_n pack_d)}, $d->{restored} ? 1 : 0, @{$d}{qw(state_rows passes solves)},
                $s->{refit_rounds}, $resume ? ($s->{restore_limited} ? 1 : 0) : undef,
                $s->{restore_work}, $d->{startup_work}, $r->{elapsed_ns},
                @{$s}{qw(elapsed_ns load_ns replay_ns)}, $previous, $bank,
                $comparison, $proof_match, $state_match);
        }
        same($w, $total, 'cumulative work');
        same($v, $checks, 'cumulative verification');
        my $replay = $resume ? $checked : decode_json(load("$base/cold/$id/replay.json"));
        same($final_proof, $replay->{proof_sha256}, 'final proof');
        same($final_lower, $replay->{lower_bound}, 'final lower');
        emit($paths, $id, $budget, $version, $limit->{trial}, $step, $work, $verify, $lower,
            $cap, $old->{verify_work_limit}, $recheck, scalar @stages, $w, $v, $final_lower,
            $pin->{tree}, $literal, $state, $stall_pin, $final_proof);
    }
}
