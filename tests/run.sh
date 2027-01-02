#!/bin/bash
# Builds everything for this computer and runs all tests, the independent ones at the same time.
# usage: tests/run.sh [work folder]     PYTHON: another Python, with PySide6 and cryptography
set -e
cd "$(dirname "$0")/.."
T="${1:-out/test}"; mkdir -p "$T/data"; T="$(cd "$T" && pwd)"
P="${PYTHON:-python3}"
# A throwaway key plays the car's chip.
if [ ! -f "$T/data/cert.p7b" ]; then
    openssl genrsa -out "$T/data/key.pem" 1024 2>/dev/null
    openssl req -new -x509 -key "$T/data/key.pem" -subj /CN=test -days 3650 -out "$T/data/cert.pem"
    openssl crl2pkcs7 -nocrl -certfile "$T/data/cert.pem" -outform DER -out "$T/data/cert.p7b"
fi
bash tests/build-host.sh "$T"
rm -f "$T/data/stop"
names=(); ids=()
run() { local n=$1; shift; perl -e 'alarm 60; exec @ARGV' "$@" > "$T/$n.out" 2>&1 & names+=("$n"); ids+=($!); }
for n in voice plane quiet title under route wheel decoder bluetooth names dns reconnect full fourth choice home boot live cluster night; do run $n "$T/$n"; done
run voice-lent "$T/voice" lent
run voice-media "$T/voice" media
run voice-media-cleanup "$T/voice" media-cleanup
run voice-media-restart "$T/voice" media-restart
run voice-cleanup "$T/voice" cleanup
run voice-notice "$T/voice" notice
run voice-separate "$T/voice" separate
run voice-end "$T/voice" end
for way in programs yes no silent lost slow mend; do run receiver-$way "$T/receiver" $way; done
run phone "$P" tests/phone.py "$T/host" "$T"
run guide bash -c '"$1/guide" "$1" && "$2" tests/lanes.py "$1"' - "$T" "$P"
run preview "$P" preview.py --test
run qml51 "$P" tests/qml51.py
# It needs OpenGL, which a computer without a screen only has with a pretended one
screen=(); if [ "$(uname)" = Linux ] && [ -z "$DISPLAY" ] && command -v xvfb-run >/dev/null; then screen=(env QT_QPA_PLATFORM=offscreen xvfb-run -a); fi
run paint ${screen[@]+"${screen[@]}"} "$P" tests/paint.py
bad=0
finish() {
for i in "${!ids[@]}"; do if wait "${ids[$i]}"; then echo "ok   ${names[$i]}"; else echo "BAD  ${names[$i]}: $T/${names[$i]}.out"; bad=1; fi; done
names=(); ids=()
}
finish
# Over IPv4, as through the hotspot. One after the other: on this computer they would share the ports.
run receiver-air "$T/receiver" air
mkdir -p "$T/chosen"; cp -R "$T/data" "$T/chosen/"; rm -f "$T/chosen/data/stop"
mkdir -p "$T/led"; cp -R "$T/data" "$T/led/"; rm -f "$T/led/data/stop"
run phone-chosen env CHOSEN=1 "$P" tests/phone.py "$T/host" "$T/chosen"
finish
run phone-led env ROUTE=1 "$P" tests/phone.py "$T/host" "$T/led"
finish
for scenario in four timeout geometry silent early; do
    mkdir -p "$T/$scenario"; cp -R "$T/data" "$T/$scenario/"; rm -f "$T/$scenario/data/stop"
    run phone-$scenario env FOUR=1 LIVE_TILE=$scenario "$P" tests/phone.py "$T/host" "$T/$scenario"
    finish
done
exit $bad
