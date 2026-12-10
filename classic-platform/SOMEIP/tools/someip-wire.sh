#!/bin/sh
# someip-wire.sh - the Ethernet wire of the two ECUs, in the PRTE vECU container.
#
#   sh tools/someip-wire.sh start    the bridge prtebr0 with the taps tap0 (PROVIDER) and tap1 (CONSUMER),
#                                    and tcpdump on the bridge into /tmp/someip.pcap
#   sh tools/someip-wire.sh report   stops tcpdump and counts the SOME/IP messages of the capture
#
# Between the two, run PROVIDER on tap0 and CONSUMER on tap1 (ECU Settings: PRTE_ETH_IFACE=tap0 /
# PRTE_ETH_IFACE=tap1, then Run ECU; or PRTE_ETH_IFACE=tap0 prte run code/PROVIDER in a terminal).
# The taps and the bridge stay until the container stops, so `start` again only restarts the
# capture.
#
# What the report counts (every SOME/IP message of every UDP datagram on the bridge):
#   Service Discovery   0xFFFF/0x8100, per sender (PROVIDER 192.168.20.11, CONSUMER 192.168.20.12)
#   SvcTelemetry.ev     0x1234/0x8001, notification of the 100 ms event
#   SvcTelemetry.tpMsg  0x1234/0x8002, SOME/IP-TP segments of the 3000-byte event (once a second)
#   SvcCalc.Calc        0x1235/0x0001, request and response
#   SvcCalc.ping        0x1235/0x0002, request without response
#
# Settings (environment variables): PCAP (/tmp/someip.pcap), BRIDGE (prtebr0).
set -u

PCAP=${PCAP:-/tmp/someip.pcap}
BRIDGE=${BRIDGE:-prtebr0}

start() {
    if ! command -v prte-setup-tap > /dev/null 2>&1; then
        echo "someip-wire: prte-setup-tap not found; run this script in the PRTE vECU container" >&2
        exit 1
    fi
    prte-setup-tap --bridge "$BRIDGE" --owner "$(id -un)" tap0 tap1 || exit 1
    sudo -n pkill -x tcpdump 2> /dev/null
    sudo -n rm -f "$PCAP"
    sudo -n tcpdump -i "$BRIDGE" -U -w "$PCAP" > /tmp/someip-tcpdump.log 2>&1 &
    sleep 1
    if ! pgrep -x tcpdump > /dev/null; then
        echo "someip-wire: tcpdump did not start:" >&2
        cat /tmp/someip-tcpdump.log >&2
        exit 1
    fi
    echo "someip-wire: capturing $BRIDGE into $PCAP. Run PROVIDER on tap0 and CONSUMER on tap1," \
         "then: sh tools/someip-wire.sh report"
}

report() {
    sudo -n pkill -x tcpdump 2> /dev/null
    sleep 1
    if [ ! -s "$PCAP" ]; then
        echo "someip-wire: no capture at $PCAP; run: sh tools/someip-wire.sh start" >&2
        exit 1
    fi
    sudo -n chmod a+r "$PCAP" 2> /dev/null
    perl - "$PCAP" << 'PERL'
use strict;
use warnings;

my ($file) = @ARGV;
open(my $fh, '<:raw', $file) or die "someip-wire: cannot read $file: $!\n";
local $/;
my $pcap = <$fh>;
close($fh);

# The classic pcap header: the magic tells the byte order (tcpdump -w writes the host's).
my $magic = unpack('V', substr($pcap, 0, 4));
my $le = ($magic == 0xa1b2c3d4 || $magic == 0xa1b23c4d);
my $be = (unpack('N', substr($pcap, 0, 4)) == 0xa1b2c3d4 || unpack('N', substr($pcap, 0, 4)) == 0xa1b23c4d);
die "someip-wire: $file is not a pcap capture\n" unless $le || $be;
my $u32 = $le ? 'V' : 'N';

my %count;
my %tpLength;
my $frames = 0;
my $off = 24;
while ($off + 16 <= length($pcap)) {
    my $cap = unpack($u32, substr($pcap, $off + 8, 4));
    my $frame = substr($pcap, $off + 16, $cap);
    $off += 16 + $cap;
    $frames++;
    next if length($frame) < 14;
    # an 802.1Q tag in front of the EtherType
    if (unpack('n', substr($frame, 12, 2)) == 0x8100) {
        $frame = substr($frame, 0, 12) . substr($frame, 16);
    }
    next if length($frame) < 34;
    next unless unpack('n', substr($frame, 12, 2)) == 0x0800;    # IPv4
    my $ip = substr($frame, 14);
    next unless ord(substr($ip, 9, 1)) == 17;                    # UDP
    my $from = join('.', unpack('C4', substr($ip, 12, 4)));
    my $udp = substr($ip, (ord(substr($ip, 0, 1)) & 15) * 4);
    my $data = substr($udp, 8);
    for (my $i = 0; $i + 16 <= length($data);) {
        my ($service, $method, $length) = unpack('n n N', substr($data, $i, 8));
        my $type = ord(substr($data, $i + 14, 1));
        $count{"$service/$method/$type/$from"}++;
        $tpLength{$length + 8}++ if $service == 0x1234 && $method == 0x8002 && $type == 0x22;
        last if $length < 8;
        $i += 8 + $length;
    }
}

sub total {
    my ($service, $method, $type, $from) = @_;
    my $n = 0;
    for my $key (keys %count) {
        my ($s, $m, $t, $f) = split('/', $key);
        next if $s != $service || $m != $method;
        next if defined($type) && $t != $type;
        next if defined($from) && $f ne $from;
        $n += $count{$key};
    }
    return $n;
}

# "1 request", "14 requests"
sub n {
    my ($count, $word) = @_;
    return "$count $word" . ($count == 1 ? '' : 's');
}

my $segments = join(', ', map { "$_ bytes x $tpLength{$_}" } sort { $b <=> $a } keys %tpLength);
printf("someip-wire: %d frames in %s\n", $frames, $file);
printf("  %-20s %-15s PROVIDER %d, CONSUMER %d\n", 'Service Discovery', '0xFFFF/0x8100',
    total(0xFFFF, 0x8100, undef, '192.168.20.11'), total(0xFFFF, 0x8100, undef, '192.168.20.12'));
printf("  %-20s %-15s %s\n", 'SvcTelemetry.ev', '0x1234/0x8001',
    n(total(0x1234, 0x8001, 0x02), 'notification'));
printf("  %-20s %-15s %s%s\n", 'SvcTelemetry.tpMsg', '0x1234/0x8002',
    n(total(0x1234, 0x8002, 0x22), 'SOME/IP-TP segment'), $segments eq '' ? '' : " ($segments)");
printf("  %-20s %-15s %s, %s\n", 'SvcCalc.Calc', '0x1235/0x0001',
    n(total(0x1235, 0x0001, 0x00), 'request'), n(total(0x1235, 0x0001, 0x80), 'response'));
printf("  %-20s %-15s %s, no response\n", 'SvcCalc.ping', '0x1235/0x0002',
    n(total(0x1235, 0x0002), 'request'));
PERL
}

case "${1:-}" in
    start) start ;;
    report) report ;;
    *)
        echo "usage: sh tools/someip-wire.sh start | report" >&2
        exit 2
        ;;
esac
