#!/usr/bin/env perl
# Pass primitive, cut, mass, activity and basis records to the support audit.
# Never infer a payment from an active bit or a basis slot.
use strict;
use warnings;
use Digest::SHA qw(sha256 sha256_hex);
use FindBin qw($Bin);
use JSON::PP qw(decode_json);

sub read_file {
    my ($path) = @_;
    open my $h,'<:raw',$path or die "$path: $!";
    local $/;
    return <$h>;
}

my ($history,@arms)=@ARGV;
die "usage: $0 R15_HISTORY.tsv NAME=RUN ...\n" unless @arms;
die "history mismatch" unless sha256_hex(read_file($history)) eq
    '5928742a5de3d4abcbf39f594b78c8dc71ca98bb09411069557b2408ebd79784';
print join("\t",qw(trial support action catalog active basic bank_paid proof_paid)),"\n";
for my $arm (@arms) {
    my ($name,$path)=split /=/,$arm,2;
    my $j=decode_json(read_file($name eq 'r15-complements' ? "$path/../replay.json" : "$path/RESULT.json"));
    my $proof="$path/proof.txt";
    die "proof mismatch $arm" unless $j->{verified} &&
        sha256_hex(read_file($proof)) eq $j->{proof_sha256};
    my $raw=read_file("$path/discovery.bin");
    my $sha=substr($raw,-32,32,'');
    die "state mismatch $arm" unless sha256($raw) eq $sha;
    my ($tag,$obs,$ref,@z)=unpack('a8H64H64x32Q<24',$raw);
    die "foreign state $arm" unless $tag=~/^L3DISC0[12]$/ &&
        $obs eq 'bff2e7afed3f381bfd43e59f2bd0f862ce664f7d432dea74ed24771ccb7bbbc6' &&
        $ref eq '8d41bcc69d254a3b87a7981adc23195f299500afb56d512ba64848f43587ea2c' &&
        $obs eq $j->{observations_sha256} && $ref eq $j->{reference_sha256};
    my ($np,$nl,$nc,$ni,$ns,$na,$nk)=@z[12..18];
    my $n=3*$np+2*($nl+$nc+$ni)+3*$ns;
    my $end=296+8*$n+$na+16*$nk;
    my $tail=8*$z[19]*$z[1]+4*$z[21]*($z[22]?$z[2]:$z[1])+$z[23]+($tag eq 'L3DISC02'?40:0);
    die "state extent $arm" unless length($raw)==$end+$tail;
    open my $pipe,'|-','gawk','-v',"arm=$name",'-f',"$Bin/benchmark-r18-d1-support.awk",
        $history,$proof,'-' or die "gawk: $!";
    print $pipe "state @z[12..18]\n";
    my $pos=296;
    for my $chunk ([$n,8,'Q<'],[$na,1,'C'],[2*$nk,8,'Q<']) {
        my ($count,$size,$type)=@$chunk;
        while ($count) {
            my $take=$count>8192?8192:$count;
            print $pipe join("\n",unpack($type.'*',substr($raw,$pos,$take*$size))),"\n";
            $pos+=$take*$size;
            $count-=$take;
        }
    }
    close $pipe or die "support audit failed for $arm";
}
