#!/usr/bin/env perl
# Offline-only comparison. Match clause implications in either orientation
# just as index_clauses() does in src/topology_certify_dependencies.cpp.
use strict;
use warnings;
use Digest::SHA;
use JSON::PP qw(decode_json);

@ARGV == 2 or die "usage: $0 RESULTS_ROOT NEW_DIRECTORY\n";
my ($base,$out) = @ARGV;
mkdir $out or die "$out: $!";
my $r18 = "$base/larch3-r18.5ojYkZo9";
my $r12 = "$base/larch3-r12.SDetaCcP";
my $r13 = "$base/larch3-r13.0nYf7N7K";
sub json {
    open my $h, '<', shift or die $!;
    local $/;
    return decode_json(<$h>);
}
sub emit {
    my ($h,@row) = @_;
    print $h join("\t",@row), "\n" or die $!;
}

my (%reference,%prior);
open my $f, '>', "$out/R19-d4-structure.tsv" or die $!;
emit($f,qw(case blocks ranks intrinsic floor clauses matched_clauses unmatched_clauses
    unique_clauses unique_matches clause_uses unmatched_uses structural_cuts shared_cut_masks
    unique_masks unique_mask_matches allocation_score proof_sha256));
for my $spec (['stage6',"$r18/cold/d4/solution/step-6"],['stage3',"$r18/cold/d4/solution/step-3"],
              ['late',"$r12/d4late"],['R12',"$r12/d4combined"],['R13',"$r13/transfer/d4/combined"]) {
    my ($tag,$path) = @$spec;
    my ($digest,$premises) = map { Digest::SHA->new(256) } 1,2;
    my (%h,@clause,@mask,@used);
    open my $file, '<:raw', "$path/proof.txt" or die $!;
    while (<$file>) {
        $digest->add($_);
        if (/^topology_certify S /) {
            %h = /\b(\w+)=([^\s]+)/g;
        } elsif (/^topology_certify_structural_(?:block|rank|site) /) {
            $premises->add($_);
        } elsif (/^topology_certify_structural_clause S ordinal=(\d+) rule=\d+ left=(\d+) right=(\d+) left_debit=(\d+) right_debit=(\d+)/) {
            $clause[$1] = join ',',sort "$2:$4","$3:$5";
        } elsif (/^topology_certify_structural_cut S cut=(\d+) word=(\d+) mask=(\d+)/) {
            $mask[$1][$2] = $3;
        } elsif (/^topology_certify_hybrid S ordinal=\d+ kind=c index=(\d+)/) {
            push @used,$1;
        }
    }
    die "malformed clauses $path\n" unless @clause==$h{structural_clause_rows} && @mask==$h{structural_cut_rows};
    my @cuts = map { join ',', @$_ } @mask;
    if ($tag eq 'stage6') {
        $reference{$_} = 1 for @clause;
        $prior{$_} = 1 for @cuts;
        $prior{premises} = $premises->clone->hexdigest;
    }
    die "different blocks or ranks $path\n" unless $premises->hexdigest eq $prior{premises};
    my $found = grep { $reference{$_} } @clause;
    my $absent = grep { !$reference{$clause[$_]} } @used;
    my $shared = grep { $prior{$_} } @cuts;
    my %clauses = map { $_=>1 } @clause;
    my %masks = map { $_=>1 } @cuts;
    my $matches = grep { $reference{$_} } keys %clauses;
    my $overlap = grep { $prior{$_} } keys %masks;
    emit($f,$tag,@h{qw(structural_rows structural_rank_rows structural_intrinsic structural_lower)},
        scalar(@clause),$found,scalar(@clause)-$found,scalar(keys %clauses),$matches,
        scalar(@used),$absent,scalar(@cuts),$shared,scalar(keys %masks),$overlap,
        $h{structural_allocation_score},$digest->hexdigest);
}
open my $g, '>', "$out/R19-d4-screen.tsv" or die $!;
emit($g,qw(path early_floor early_work early_verify early_ns challenger_floor challenger_work
    challenger_verify screen_work screen_verify screen_ns));
for my $path (qw(cold repeat)) {
    my $dir = "$r18/$path/d4/solution";
    my $run = json("$dir/RUN.json");
    my $a = json("$dir/early/RESULT.json");
    die 'bad screen' unless $a->{verified} && $a->{lower_bound}==$run->{early_floor};
    emit($g,$path,@{$a}{qw(lower_bound work verify_work elapsed_ns)},
        $run->{challenger_floor} || '-', $run->{screen_work}-$a->{work},
        $run->{screen_verify}-$a->{verify_work},@{$run}{qw(screen_work screen_verify screen_ns)});
}
