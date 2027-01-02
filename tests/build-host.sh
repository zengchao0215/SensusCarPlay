#!/bin/bash
# Builds tests/host.cpp into the folder given, with the sanitizers on.
set -e
cd "$(dirname "$0")/.."
ids=(); T="$1"; mkdir -p "$T/br" "$T/data"
F="-w -O1 -Ithird_party/bearssl/inc -Ithird_party/bearssl/src -DBR_USE_URANDOM=0 -DBR_USE_UNIX_TIME=0 -DBR_USE_GETENTROPY=0 -DBR_LE_UNALIGNED=0 -DBR_BE_UNALIGNED=0"
for f in third_party/bearssl/src/{int,hash,kdf,mac,codec,symcipher,ec,rand}/*.c; do clang $F -c "$f" -o "$T/br/$(basename "$f" .c).o" & done; wait
clang $F -g -fsanitize=address,undefined -c src/crypto.c -o "$T/crypto.o"
clang++ -std=c++17 -O1 -g -Wall -Wno-unused-function -fsanitize=address,undefined -Itests/fake tests/host.cpp "$T/crypto.o" "$T"/br/*.o -o "$T/host" & ids+=($!)
clang++ -std=c++17 -O1 -g -w -fsanitize=address,undefined -fno-sanitize=function -Itests/fake tests/receiver.cpp "$T/crypto.o" "$T"/br/*.o -o "$T/receiver" & ids+=($!)
clang++ -std=c++17 -O1 -g -w -fsanitize=address,undefined -fno-sanitize=function -Itests/fake tests/decoder.cpp -o "$T/decoder" & ids+=($!)
clang++ -std=c++17 -O1 -g -w -fsanitize=address,undefined -fno-sanitize=function -Itests/fake tests/voice.cpp -o "$T/voice" & ids+=($!)
clang++ -std=c++17 -O1 -g -w -fsanitize=address,undefined -fno-sanitize=function -Itests/fake tests/plane.cpp -o "$T/plane" & ids+=($!)
clang++ -std=c++17 -O1 -g -w -fsanitize=address,undefined -fno-sanitize=function -Itests/fake tests/quiet.cpp -o "$T/quiet" & ids+=($!)
clang++ -std=c++17 -O1 -g -w -fsanitize=address,undefined -fno-sanitize=function -Itests/fake tests/title.cpp -o "$T/title" & ids+=($!)
clang++ -std=c++17 -O1 -g -w -fsanitize=address,undefined -fno-sanitize=function -Itests/fake tests/under.cpp -o "$T/under" & ids+=($!)
clang++ -std=c++17 -O1 -g -w -fsanitize=address,undefined -fno-sanitize=function -Itests/fake tests/route.cpp -o "$T/route" & ids+=($!)
clang++ -std=c++17 -O1 -g -w -fsanitize=address,undefined -fno-sanitize=function -Itests/fake tests/wheel.cpp -o "$T/wheel" & ids+=($!)
clang++ -std=c++17 -O1 -g -w -fsanitize=address,undefined -fno-sanitize=function -Itests/fake tests/bluetooth.cpp -o "$T/bluetooth" & ids+=($!)
clang++ -std=c++17 -O1 -g -w -fsanitize=address,undefined -fno-sanitize=function -Itests/fake tests/guide.cpp -o "$T/guide" & ids+=($!)
clang++ -std=c++17 -O1 -g -w -fsanitize=address,undefined -fno-sanitize=function -Itests/fake tests/fourth.cpp -o "$T/fourth" & ids+=($!)
clang++ -std=c++17 -O1 -g -w -fsanitize=address,undefined -fno-sanitize=function -Itests/fake tests/choice.cpp -o "$T/choice" & ids+=($!)
clang++ -std=c++17 -O1 -g -w -fsanitize=address,undefined -fno-sanitize=function -Itests/fake tests/home.cpp -o "$T/home" & ids+=($!)
clang++ -std=c++17 -O1 -g -w -fsanitize=address,undefined -Itests/fake tests/names.cpp -o "$T/names" & ids+=($!)
clang++ -std=c++17 -O1 -g -Wall -Wno-unused-function -fsanitize=address,undefined -fno-sanitize=function -Itests/fake tests/boot.cpp -o "$T/boot" & ids+=($!)
clang++ -std=c++17 -O1 -g -Wall -fsanitize=address,undefined tests/dns.cpp -o "$T/dns" & ids+=($!)
clang++ -std=c++17 -O1 -g -Wall -fsanitize=address,undefined tests/reconnect.cpp -o "$T/reconnect" & ids+=($!)
clang++ -std=c++17 -O1 -g -Wall -Wno-unused-function -fsanitize=address,undefined -Itests/fake tests/cluster.cpp -o "$T/cluster" & ids+=($!)
clang++ -std=c++17 -O1 -g -Wall -Wno-unused-function -fsanitize=address,undefined -Itests/fake tests/night.cpp -o "$T/night" & ids+=($!)
clang++ -std=c++17 -O1 -g -Wall -fsanitize=address,undefined tests/full.cpp -o "$T/full" & ids+=($!)
clang++ -std=c++17 -O1 -g -Wall -Wno-unused-function -fsanitize=address,undefined -Itests/fake tests/live.cpp -o "$T/live" & ids+=($!)
for i in "${ids[@]}"; do wait "$i"; done
