#!/usr/bin/env perl
# Offline comparison on the original R17 cold witnesses. No solver calls.
use strict;
use warnings;
use Digest::SHA;
use JSON::PP qw(decode_json);
use FindBin qw($Bin);

my ($r15,$r16,$r17,$r18,$out)=@ARGV;
die "usage: $0 R15_ARCHIVE R16_ARCHIVE R17_ARCHIVE R18_ARCHIVE NEW_DIR\n" unless @ARGV==5;
mkdir $out or die "$out: $!";

sub slurp {
    my ($path)=@_;
    open my $h,'<:raw',$path or die "$path: $!";
    local $/;
    return <$h>;
}
sub digest {
    my ($path)=@_;
    open my $h,'<:raw',$path or die "$path: $!";
    return Digest::SHA->new(256)->addfile($h)->hexdigest;
}
sub pin {
    my ($name,$id)=@_;
    my @rows=grep { /^\Q$id\E\t/ } split /\n/,slurp("$Bin/$name.tsv");
    die "missing or repeated $name row $id" unless @rows==1;
    return split /\t/,$rows[0];
}
sub same {
    my ($x,$y,$name)=@_;
    die "mismatch $name: $x vs $y\n" unless defined($x) && defined($y) && $x eq $y;
}

open my $t,'>',"$out/R18-structure.tsv" or die $!;
sub row { print $t join("\t",map { defined($_) ? $_ : '-' } @_), "\n"; }
row(qw(case trial parent cap work verify_work replay_work elapsed_ns peak_bytes blocks intrinsic structural
       starter_policy starter_work_limit starter lower_phase lower upper restored restore_policy
       restore_limited restore_bank restore_active restore_selection restore_keys
       start_pass passes limited startup_work startup_pivots rows
       pack_n pack_d rounds refits incidence_added wide_added wide_paid shape_added shape_paid
       partition_sha256 proof_sha256 state_sha256));
my (%data,%partition,%paths);
sub trial {
    my ($id,$name,$dir,$parent,$cap)=@_;
    my @pin=pin("benchmark-r18-release",$id);
    my $j=decode_json(slurp("$dir/RESULT.json"));
    my $d=$j->{discovery};
    my $p=$d->{portfolios} // {};
    die "invalid endpoint $name" unless $j->{verified} && $j->{status} eq 'bounded' &&
        $j->{lower_available} && $j->{upper_available} && $j->{actual_ua}==0 && $j->{work}<=$cap;
    same($j->{upper_bound},$pin[5],$name);
    same($j->{observations_sha256},$pin[8],$name);
    same($j->{reference_sha256},$pin[9],$name);
    same($j->{source_sha256},(pin("R17-cold-runs",$id))[56],$name);
    same($j->{source_sha256},digest("$dir/source.pb"),$name);
    same($j->{proof_sha256},digest("$dir/proof.txt"),$name);
    same($j->{work},$j->{certify_work}+$j->{improvement_work},$name);
    if ($parent) {
        my $prior=$data{$id}{$parent};
        same($j->{prior_proof_sha256},$prior->{proof_sha256},$name);
        same($j->{starter_lower},$prior->{lower_bound},$name);
    }
    open my $f,'<:raw',"$dir/proof.txt" or die $!;
    my $head=<$f>;
    my %h=($head =~ /\b(\w+)=([^\s]+)/g);
    same($j->{lower_bound},$h{lower_bound},$name);
    my $hash=Digest::SHA->new(256);
    while(my $line=<$f>) { $hash->add($line) if $line =~ /^topology_certify_structural_site /; }
    my $part=$hash->hexdigest;
    same($part,$partition{$id}{$parent},$name) if $parent;
    my $state=$d->{checkpointed} ? digest("$dir/discovery.bin") : '-';
    $partition{$id}{$name}=$part;
    $data{$id}{$name}=$j;
    $paths{$id}{$name}=$dir;
    my $replay;
    if ($name !~ /^r17-/ && $name ne 'tail') {
        my @extra=pin('R18-extra',"$id\t$id-$name");
        same($j->{lower_bound},$extra[2],$name);
        same($j->{upper_bound},$extra[3],$name);
        same($j->{proof_sha256},$extra[4],$name);
        $replay=$extra[5];
    }
    row($id,$name,$parent,$cap,@$j{qw(work verify_work)},$replay,@$j{qw(elapsed_ns peak_bytes)},
        @h{qw(structural_rows structural_intrinsic structural_lower)},
        @$j{qw(starter_policy starter_work_limit starter_lower)},$h{lower_phase},@$j{qw(lower_bound upper_bound)},
        @$d{qw(restored restore_policy restore_limited restore_bank restore_active restore_selection restore_keys
               start_pass passes limited startup_work startup_pivots state_rows last_pack_n last_pack_d)},
        @$p{qw(rounds refits incidence_added wide_added wide_paid shape_added shape_paid)},
        $part,$j->{proof_sha256},$state);
}
sub run_trial {
    my ($id,$name,$parent)=@_;
    my $root="$r18/$id/$name";
    my $d1=$id eq 'd1';
    my $prod=$d1?'producer':'produce';
    my $check=$d1?'checked':'check';
    my $suffix=$d1?'exit':'status';
    same(slurp("$root/$prod.$suffix"),"3\n",$name);
    same(slurp("$root/$check.$suffix"),"0\n",$name);
    my $cmd=slurp("$root/$prod.cmd");
    my ($cap)=($cmd =~ / --work (\d+) /);
    die "no work cap $name" unless $cap;
    trial($id,$name,"$root/run",$parent,$cap);
    my $v=decode_json(slurp("$root/$check.json"));
    die "replay failure $name" unless $v->{verified} && $v->{status} eq 'verified';
    for (qw(lower_bound upper_bound actual_ua proof_sha256 source_sha256 observations_sha256 reference_sha256)) {
        same($v->{$_},$data{$id}{$name}{$_},"$name $_");
    }
}
my @d1=qw(challenge depth basis-ordinary rows-ordinary basis-depth rows-depth);
my @d3=qw(challenger challenger-plain challenger-plain-proof challenger-proof
          challenger-two1 challenger-two2 challenger-two3 challenger-two4);
for my $id (qw(d1 d3 d4)) {
    for my $mode (qw(early challenger)) {
        my $dir="$r18/screen/$id-$mode";
        same(slurp("$dir.code"),"3\n",$dir);
        trial($id,"screen-$mode",$dir,undef,6_100_000_000);
        same($data{$id}{"screen-$mode"}{starter_work_limit},6_000_000_000,$dir);
    }
    my $cold="$r17/cold/$id/solution";
    my $r=decode_json(slurp("$cold/RUN.json"));
    my $prior;
    for my $a (@{$r->{campaign}}) {
        my $step=$a->{stage};
        last if $id eq 'd4' && $step>0;
        my $name=$step==$r->{winner}?'certificate':"step-$step";
        trial($id,"r17-$name","$cold/$name",$prior,$a->{cap});
        $prior="r17-$name";
        same($data{$id}{$prior}{lower_bound},$a->{lower},$name);
        same($data{$id}{$prior}{work},$a->{work},$name);
    }
    same($partition{$id}{'screen-early'},$partition{$id}{'r17-step-0'},"$id automatic");
}
run_trial('d1',"start-$_",undef) for qw(classic early challenger);
for my $name (@d1) { run_trial('d1',$name,$name eq 'challenge'?undef:'challenge'); }
for my $name (@d3) {
    my $prior=$name eq 'challenger'?undef:'challenger';
    $prior='challenger-two'.($1-1) if $name =~ /two([2-4])$/;
    run_trial('d3',$name,$prior);
}
same($partition{d1}{challenge},$partition{d1}{'screen-challenger'},'d1 partition');
same($partition{d3}{challenger},$partition{d3}{'screen-challenger'},'d3 partition');
my $resume="$r18/recovery/checked/resume-check";
my $run=decode_json(slurp("$resume/run/RUN.json"));
same($run->{checkpoint},0,'pass40');
same($run->{winner},0,'pass40');
trial('d3','pass40',"$resume/run/certificate",'challenger-two4',$run->{campaign}[0]{cap});
trial('d3','tail',"$resume/run/step-1",'pass40',$run->{campaign}[1]{cap});
my $checked=decode_json(slurp("$resume/replay.json"));
die "bad replay" unless $checked->{verified} && $checked->{status} eq 'bounded';
same($checked->{witness_sha256},$data{d3}{pass40}{source_sha256},'pass40 witness');
same($checked->{evidence_proof_sha256},$data{d3}{'challenger-two4'}{proof_sha256},'pass40 evidence');
same($checked->{proof_sha256},$data{d3}{pass40}{proof_sha256},'pass40 replay');
same($checked->{lower_bound},$data{d3}{pass40}{lower_bound},'pass40 replay');
same($run->{work},$data{d3}{pass40}{work}+$data{d3}{tail}{work},'resume work');
close $t or die $!;

sub profile {
    my ($id,$ref,@names)=@_;
    my @cases=map { "$_=$paths{$id}{$_}" } @names;
    if ($id eq 'd1') {
        unshift @cases,"r15-complements=$r15/contact/complements/run","r17-release=$r17/complement/d1-release/run";
    }
    open my $p,'-|',$^X,"$Bin/benchmark-r18-$id-profile.pl",$ref,@cases or die $!;
    open my $file,'>',"$out/R18-structure-$id.tsv" or die $!;
    while (<$p>) { print $file $_; }
    close $p or die "$id profile failed";
    close $file or die $!;
}
my @baseline=((map { "r17-step-$_" } 0..8),"r17-certificate");
profile('d1',"$r15/contact/complements/run/HISTORY.tsv",@baseline,@d1);
profile('d3',"$r16/depth/d3/4-all/run",@baseline,@d3,'pass40');
