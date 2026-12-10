#!/bin/sh
# diag-request.sh - plays the CAN tester: sends a UDS request to SWITCH through BCM and prints the
# response. BCM routes the CanTp request (0x7E0) onto LinTp (MRF 0x3C to NAD 10) and the LinTp
# response (SRF 0x3D) back onto CanTp (0x7E8); the PDU Router of BCM is the gateway.
#
#   sh tools/diag-request.sh 22F190    ReadDataByIdentifier 0xF190, the VIN of SWITCH (17 bytes)
#   sh tools/diag-request.sh 1003      DiagnosticSessionControl, the extended session
#   sh tools/diag-request.sh 1001      DiagnosticSessionControl, the default session
#
# A request of up to 7 bytes goes in one single frame; a response longer than 7 bytes arrives as a
# first frame, to which the script answers with a flow control frame (block size 0, STmin 0), then
# as consecutive frames. The script waits WAIT seconds for the whole response.
#
# Settings (environment variables):
#   BUS    the CAN bus (default udp: the group 239.192.80.1:5480, which BCM joins with
#          PRTE_CAN_IFACE=udp)
#   WAIT   seconds to wait for the response (default 3)
set -u

REQUEST=${1:-22F190}
BUS=${BUS:-udp}
WAIT=${WAIT:-3}

if ! command -v prte-canbus > /dev/null 2>&1; then
    echo "diag-request: prte-canbus not found; run this script in the PRTE vECU container" >&2
    exit 1
fi
if [ "$BUS" = "udp" ]; then
    TARGET=""
else
    TARGET="$BUS"
fi

LEN=$(( ${#REQUEST} / 2 ))
if [ "$LEN" -lt 1 ] || [ "$LEN" -gt 7 ]; then
    echo "diag-request: the request must be 1 to 7 bytes of hex, got '$REQUEST'" >&2
    exit 1
fi
FRAME=$(printf '%02X%s' "$LEN" "$REQUEST")
while [ ${#FRAME} -lt 16 ]; do
    FRAME="${FRAME}CC"
done

LOG=$(mktemp)
# shellcheck disable=SC2086
prte-canbus dump $TARGET > "$LOG" 2>&1 &
DUMP=$!
trap 'kill $DUMP 2> /dev/null; rm -f "$LOG"' EXIT
sleep 0.3

echo "diag-request: tester -> 0x7E0 $FRAME"
# shellcheck disable=SC2086
prte-canbus send $TARGET "7E0#$FRAME"

# prte-canbus dump prints "<bus>  <id>   [<len>]  <hex bytes>"; the response is on 0x7E8.
FC_SENT=0
END=$(( $(date +%s) + WAIT ))
while [ "$(date +%s)" -le "$END" ]; do
    FIRST=$(grep -E '\b7E8\b' "$LOG" | head -n 1 | sed 's/.*\] *//')
    if [ -n "$FIRST" ]; then
        PCI=$(echo "$FIRST" | cut -d' ' -f1)
        case "$PCI" in
            0?)
                break
                ;;
            1?)
                if [ "$FC_SENT" -eq 0 ]; then
                    # shellcheck disable=SC2086
                    prte-canbus send $TARGET "7E0#300000CCCCCCCCCC"
                    FC_SENT=1
                fi
                # the length of a first frame: the low nibble of byte 0 and byte 1 (sh has no 16#)
                TOTAL=$(echo "$FIRST" | awk '{ printf "%d", ("0x" substr($1, 2, 1) $2) + 0 }')
                FRAMES=$(( 1 + (TOTAL - 6 + 6) / 7 ))
                if [ "$(grep -cE '\b7E8\b' "$LOG")" -ge "$FRAMES" ]; then
                    break
                fi
                ;;
        esac
    fi
    sleep 0.1
done

grep -E '\b7E8\b' "$LOG" | sed 's/^/diag-request: BCM -> /'
# Reassemble the response from the frames (single frame, or first + consecutive frames).
grep -E '\b7E8\b' "$LOG" | sed 's/.*\] *//' | awk '
function hex(s,    i, v) {
    v = 0
    s = toupper(s)
    for (i = 1; i <= length(s); i++) {
        v = v * 16 + index("0123456789ABCDEF", substr(s, i, 1)) - 1
    }
    return v
}
{
    pci = hex(substr($1, 1, 1))
    if (pci == 0) {
        total = hex($1) % 16
        for (i = 2; i <= NF && n < total; i++) data[++n] = $i
    } else if (pci == 1) {
        total = (hex($1) % 16) * 256 + hex($2)
        for (i = 3; i <= NF && n < total; i++) data[++n] = $i
    } else if (pci == 2) {
        for (i = 2; i <= NF && n < total; i++) data[++n] = $i
    }
}
END {
    if (n == 0) {
        print "diag-request: no response on 0x7E8"
        exit 1
    }
    line = ""
    text = ""
    for (i = 1; i <= n; i++) {
        line = line " " data[i]
        c = hex(data[i])
        text = text ((c >= 32 && c < 127) ? sprintf("%c", c) : ".")
    }
    printf("diag-request: response (%d bytes):%s\n", n, line)
    if (data[1] == "62" && data[2] == "F1" && data[3] == "90") {
        printf("diag-request: VIN %s\n", substr(text, 4))
    }
}'
