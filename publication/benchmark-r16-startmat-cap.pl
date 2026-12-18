#!/usr/bin/env perl
# Replay the pair producer's admission arithmetic on the censored reports.
# Counts are conditional on the same quoted candidate and journal layout.
use strict;
use warnings;
use JSON::PP qw(decode_json);
@ARGV==1 || @ARGV==2 && $ARGV[1] =~ /^(late|frontier)$/ or die "usage: $0 OUT_ROOT [late|frontier]\n";
my ($d,$group)=@ARGV;
$group //= 'late';
my $donor=$group eq 'late' ? 'late-wide' : 'frontier-2';
sub result {
    open my $in,'<',"$d/$_[0]/run/RESULT.json" or die $!;
    local $/;
    return decode_json(<$in>);
}
sub tab { print join("\t",@_),"\n" }
# The pinned native writer emits length-prefixed edges and named nodes.
# Recount the two independently replayed winners as a cross-check on the
# fitted cell count. Specific to this archive's .pb encoding.
sub shape {
    my ($mode)=@_;
    open my $in,'<:raw',"$d/$donor-$mode/run/founder-4.pb" or die $!;
    local $/;
    my $bytes=<$in>;
    my ($i,$nodes,$edges)=(0,0,0);
    my %sites;
    my $varint=sub {
        my $x=0;
        for my $j (0..8) {
            die 'truncated' if $i>=length($bytes);
            my $b=ord(substr($bytes,$i++,1));
            $x|=($b&127)<<(7*$j);
            return $x if $b<128;
        }
        die 'varint';
    };
    while ($i<length($bytes)) {
        my $field=$varint->();
        die 'record' unless $field==10 || $field==18 || $field==34;
        my $n=$varint->();
        my $end=$i+$n;
        die 'extent' if $end>length($bytes);
        ++$nodes if $field==18;
        if ($field!=10) { $i=$end; next }
        ++$edges;
        while ($i<$end) {
            my $tag=$varint->();
            if ($tag%8==0) { $varint->() }
            elsif ($tag%8==5) { $i+=4 }
            elsif ($tag==42) {
                my $size=$varint->();
                my $stop=$i+$size;
                die 'mutation' unless $varint->()==8;
                ++$sites{$varint->()};
                die 'extent' if $i>$stop;
                $i=$stop;
            } else { die 'unexpected field' }
        }
        die 'edge' unless $i==$end;
    }
    die 'not a tree' unless $edges+1==$nodes;
    return ($nodes,scalar keys %sites);
}
my $pilot=result("$group-horizon");
my $p=$pilot->{family};
my $e=$pilot->{founders}{events};
die 'different native case' unless $p->{stop} eq 'paired_limit' && $p->{work_limit}==12000000000;
my $fixed=$p->{work_limit}-2*$p->{lease};
my $startup=$p->{screen_work}+$e->[$p->{assignment}]{work};
die 'lease formula' if $fixed<$startup || $fixed>$startup+1;
tab(qw(mode paid_before remaining publish_cap layout standalone_publish nodes sites cells fit_limit fit_journal fit_13B family_minimum));
for my $mode (qw(literal normalized)) {
    my $b=$p->{$mode};
    die 'unexpected progress' unless $b->{calls}==2 && !$b->{complete};
    my $x=$e->[$b->{first}+2];
    my $y=result("$donor-$mode")->{founders}{events}[4];
    die 'different search' unless $x->{kind} eq 'current' && $x->{stop} eq 'verification_resource_cap' &&
        $y->{verified} && $x->{work}==$y->{work};
    my $paid=$b->{work}-$x->{work}-$x->{publication_work};
    my $left=$p->{lease}-$paid;
    # At these budgets min(floor(left/4), options.path_work) = 500M.
    die 'quarter correction' if $left<2000000000;
    my $publish=$left-500000000;
    my $layout=$x->{publication_work};
    my $full=$y->{publication_work};
    my ($nodes,$sites)=shape($mode);
    my $cells=$nodes*$sites;
    my $quota=int(($publish-$layout)/3);
    my $journal=int(($publish-$layout)/2);
    my $extra=int(($publish-$layout+500000000)/3);
    die 'preflight invariant' unless 2*$cells+$layout==$full && $quota<$cells && $journal>=$cells && $extra>=$cells;
    my $needed=$layout+3*$cells+500000000;
    die 'inconsistent budget' unless $needed>2000000000;
    tab($mode,$paid,$left,$publish,$layout,$full,$nodes,$sites,$cells,$quota,$journal,$extra,$startup+2*($paid+$needed));
}
