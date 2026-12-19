#!/usr/bin/env perl
# Audit complete R18 trial directories. This needs the original search
# records including discarded states, unlike standalone solution replay.
use strict;
use warnings;
use Digest::SHA qw(sha256);
use JSON::PP qw(decode_json);

sub read_file {
    my ($path) = @_;
    open my $h, '<:raw', $path or die "$path: $!";
    local $/;
    return scalar <$h>;
}
sub proof_digest {
    my ($file) = @_;
    open my $h, '<:raw', $file or die "$file: $!";
    return Digest::SHA->new(256)->addfile($h)->hexdigest;
}
sub state_info {
    my ($path) = @_;
    my $bytes = read_file($path);
    die "$path: invalid state header\n" if length($bytes) < 8 + 4*32 + 24*8 ||
        length($bytes) > (64 << 20) || $bytes !~ /^L3DISC0[12]/;
    my $footer = substr($bytes, -32, 32, '');
    die "$path: invalid state digest\n" unless sha256($bytes) eq $footer;
    # Both discovery formats put the pass after three digests and five
    # little-endian 64-bit fields. An interrupted round may have no snapshot.
    my $pass = unpack('Q<', substr($bytes, 8 + 3*32 + 5*8, 8));
    return (unpack('H*', $footer), $pass);
}
sub same {
    my ($got, $expected, $what) = @_;
    return if !defined($got) && !defined($expected);
    die "$what mismatch\n" unless defined($got) && defined($expected) && $got eq $expected;
}
sub emit { print join("\t", map { defined($_) ? $_ : '-' } @_), "\n" or die $! }

@ARGV or die "usage: $0 PANEL/CASE ...\n";
emit(qw(panel case trial stage policy lower winner checkpoint parent productive
        saved restored restore_limited repeated_from restore_percent restore_limit
        start_pass passes rows cursor_set cursor bundle_slots bundle_rounds bundle_peak
        bundle_paid_peak bundle_overfull bundle_work load_ns other_ns replay_ns
        prior_proof_sha256 proof_sha256 state_payload_sha256 saved_pass));
for my $root (@ARGV) {
    $root =~ m{(?:^|/)(cold|repeat)/([^/]+)/?$} or die "bad trial path: $root\n";
    my ($panel, $case) = ($1, $2);
    my ($header, $line) = split /\n/, read_file("$root/run.tsv");
    my %trial;
    @trial{split /\t/, $header} = split /\t/, $line;
    same($trial{case}, $case, "$root case");
    next unless $trial{status} =~ /^(bounded|optimal)$/;
    my $dir = "$root/solution";
    my $run = decode_json(read_file("$dir/RUN.json"));
    my $solution = decode_json(read_file("$dir/RESULT.json"));
    die "$root: external resume\n" if $run->{resume};
    my @steps = @{$run->{campaign}};
    same(scalar @steps, $run->{proof_stages}, "$root stage count");
    my (%seen, @proofs, $parent, $checkpoint);
    for my $i (0 .. $#steps) {
        my $s = $steps[$i];
        my $won = $run->{winner} == $i;
        my $path = $won ? "$dir/certificate" : "$dir/step-$i";
        same($s->{stage}, $i, "$path index");
        same($s->{parent}, $s->{policy} eq 'reopen' ? undef : $parent, "$path parent");
        # A failed producer has no receipt. The stage table retains its charge.
        if (!-s "$path/RESULT.json") {
            die "$path: missing receipt\n" if $won || !$s->{limited} || $s->{saved} ||
                $s->{productive} || $s->{lower} || $s->{work} != $s->{cap};
            next;
        }
        my $r = decode_json(read_file("$path/RESULT.json"));
        my $d = $r->{discovery};
        die "$path: unchecked stage\n" unless $r->{verified} && $r->{lower_available};
        same($r->{source_sha256}, $solution->{witness_sha256}, "$path witness");
        same($r->{prior_proof_sha256}, defined($s->{parent}) ? $proofs[$s->{parent}] : undef,
             "$path parent proof");
        $proofs[$i] = proof_digest("$path/proof.txt");
        same($proofs[$i], $r->{proof_sha256}, "$path proof");
        same($proofs[$i], $solution->{proof_sha256}, "$path winner") if $won;
        for (qw(work verify_work)) { same($r->{$_}, $s->{$_}, "$path $_") }
        same($r->{lower_bound}, $s->{lower}, "$path lower");
        for (qw(restore_work restore_limited restored startup_work)) {
            same($d->{$_}, $s->{$_}, "$path $_");
        }
        same($d->{state_rows}, $s->{rows}, "$path rows");
        same($d->{restore_ns}, $s->{load_ns}, "$path load time");
        same($d->{checkpointed}, $s->{saved}, "$path saved flag");
        my ($key, $pass, $repeat);
        if ($s->{saved}) {
            ($key, $pass) = state_info("$path/discovery.bin");
            $repeat = $seen{$key};
            $seen{$key} //= $i;
        }
        same(0 + $s->{repeated}, defined($repeat) ? 1 : 0, "$path repeated flag");
        same($s->{repeated_from}, $repeat, "$path repeated state");
        if ($s->{productive}) {
            die "$path: unusable checkpoint\n" if !$s->{saved} || defined($repeat) ||
                ($s->{restore_limited} && !$s->{restored});
            $checkpoint = $i;
        }
        $parent = $i if $s->{productive} || $won || !defined($parent);
        my $other = $s->{elapsed_ns} - $s->{load_ns} - $s->{replay_ns};
        die "$path: negative residual time\n" if $other < 0;
        emit($panel, $case, $trial{trial}, $i, $s->{policy}, $s->{lower}, 0+$won,
             $run->{checkpoint}, @{$s}{qw(parent productive saved restored restore_limited repeated_from)},
             @{$d}{qw(restore_percent restore_limit start_pass passes state_rows)},
             @{$d->{widths}}{qw(cursor_set cursor bundle_slots bundle_rounds bundle_peak
                               bundle_paid_peak bundle_overfull bundle_work)},
             $s->{load_ns}, $other, $s->{replay_ns}, $r->{prior_proof_sha256}, $proofs[$i], $key, $pass);
    }
    same($run->{checkpoint}, $checkpoint, "$root selected bank");
}
