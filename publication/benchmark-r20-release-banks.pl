#!/usr/bin/env perl
# Audit complete R20 trial directories. This needs the original search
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
        length($bytes) > (192 << 20) || $bytes !~ /^L3DISC0[12]/;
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
sub check_index {
    my ($i, $limit, $what) = @_;
    die "$what: invalid stage reference\n" unless defined($i) && !ref($i) &&
        $i =~ /\A(?:0|[1-9][0-9]*)\z/ && $i < $limit;
}
sub emit { print join("\t", map { defined($_) ? $_ : '-' } @_), "\n" or die $! }

@ARGV or die "usage: $0 PANEL/CASE ...\n";
emit(qw(panel case trial stage policy lower winner checkpoint parent productive
        saved restored restore_limited repeated_from restore_percent restore_limit
        start_pass passes rows cursor_set cursor bundle_slots bundle_rounds bundle_peak
        bundle_paid_peak bundle_overfull bundle_work load_ns other_ns replay_ns
        prior_proof_sha256 proof_sha256 state_payload_sha256 saved_pass
        donor donor_proof_sha256 parent_lower donor_lower gain_vs_parent));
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
    die "$root: external resume or prior\n" if $run->{resume} || $run->{prior} || $run->{retained_prior};
    my @steps = @{$run->{campaign}};
    same(scalar @steps, $run->{proof_stages}, "$root stage count");
    my (%seen, @proofs, @starters);
    # A failed first producer can fall back to a terminal certificate
    # outside the campaign. It has no successful stage to promote.
    my $fallback = @steps == 1 && $steps[0]{limited} && !$steps[0]{lower} &&
                   !$steps[0]{saved} && !-s "$dir/step-0/RESULT.json";
    check_index($run->{winner}, scalar @steps, "$root winner") if @steps;
    if (defined(my $j = $run->{checkpoint})) {
        check_index($j, scalar @steps, "$root checkpoint");
        die "$root: unproductive checkpoint\n" unless $steps[$j]{productive};
    }
    for my $i (0 .. $#steps) {
        my $s = $steps[$i];
        my $won = !$fallback && $run->{winner} == $i;
        my $path = $won ? "$dir/certificate" : "$dir/step-$i";
        same($s->{stage}, $i, "$path index");
        my ($parent, $donor) = @{$s}{qw(parent donor)};
        # A screened challenger may be followed by a fresh classic fit.
        # The controller calls that fit "harvest" when its probe is active.
        # Only stage one can start a second independent lineage.
        my $reopen = $s->{policy} eq 'reopen';
        my $classic = $i && $s->{policy} =~ /\A(?:classic|harvest)\z/;
        die "$path: invalid restart\n" if $reopen && ($i != 1 || $steps[0]{productive});
        die "$path: invalid second opening\n" if $classic &&
            ($i != 1 || !$steps[0]{productive} || ($starters[0] // '') ne 'challenger' ||
             !$run->{early_floor} || $run->{challenger_floor} <= $run->{early_floor});
        my $new = !$i || $reopen || $classic;
        die "$path: missing or unexpected primary parent\n" if defined($parent) == $new;
        for my $j (grep { defined } ($parent, $donor)) {
            check_index($j, $i, "$path parent");
            die "$path: missing parent receipt\n" unless defined($proofs[$j]);
        }
        die "$path: invalid merge donor\n" if defined($donor) &&
            (!defined($parent) || $parent == $donor || !$steps[$donor]{productive});
        die "$path: missing merge donor\n" if $s->{policy} eq 'merge' && !defined($donor);
        my $primary = defined($parent) ? $steps[$parent]{lower} : undef;
        my $secondary = defined($donor) ? $steps[$donor]{lower} : undef;
        # A failed producer has no receipt. The stage table retains its charge.
        if (!-s "$path/RESULT.json") {
            die "$path: missing receipt\n" if $won || !$s->{limited} || $s->{saved} ||
                $s->{productive} || $s->{lower} || $s->{work} != $s->{cap};
            next;
        }
        my $r = decode_json(read_file("$path/RESULT.json"));
        my $d = $r->{discovery};
        die "$path: unchecked stage\n" unless $r->{verified} && $r->{lower_available};
        $starters[$i] = $r->{starter_policy};
        same($starters[$i], 'classic', "$path second starter") if $classic;
        same($r->{source_sha256}, $solution->{witness_sha256}, "$path witness");
        same(proof_digest("$path/source.pb"), $r->{source_sha256}, "$path source");
        same($r->{prior_proof_sha256}, defined($parent) ? $proofs[$parent] : undef,
             "$path parent proof");
        same($r->{donor_proof_sha256}, defined($donor) ? $proofs[$donor] : undef,
             "$path donor proof");
        $proofs[$i] = proof_digest("$path/proof.txt");
        same($proofs[$i], $r->{proof_sha256}, "$path proof");
        same($proofs[$i], $solution->{proof_sha256}, "$path winner") if $won;
        for (qw(work verify_work)) { same($r->{$_}, $s->{$_}, "$path $_") }
        same($r->{lower_bound}, $s->{lower}, "$path lower");
        die "$path: weaker than parent\n" if defined($primary) && $s->{lower} < $primary;
        die "$path: stronger than winner\n" if $s->{lower} > $steps[$run->{winner}]{lower};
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
        }
        my $other = $s->{elapsed_ns} - $s->{load_ns} - $s->{replay_ns};
        die "$path: negative residual time\n" if $other < 0;
        emit($panel, $case, $trial{trial}, $i, $s->{policy}, $s->{lower}, 0+$won,
             $run->{checkpoint}, @{$s}{qw(parent productive saved restored restore_limited repeated_from)},
             @{$d}{qw(restore_percent restore_limit start_pass passes state_rows)},
             @{$d->{widths}}{qw(cursor_set cursor bundle_slots bundle_rounds bundle_peak
                               bundle_paid_peak bundle_overfull bundle_work)},
             $s->{load_ns}, $other, $s->{replay_ns}, $r->{prior_proof_sha256}, $proofs[$i], $key, $pass,
             $donor, $r->{donor_proof_sha256}, $primary, $secondary,
             defined($primary) ? $s->{lower} - $primary : undef);
    }
}
