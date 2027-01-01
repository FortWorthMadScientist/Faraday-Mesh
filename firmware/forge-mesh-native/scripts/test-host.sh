#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p .build/host
build=.build/host
flags=(-std=c++17 -Wall -Wextra -Werror -Iinclude)
g++ "${flags[@]}" src/Dashboard.cpp src/Settings.cpp test/test_dashboard.cpp -o "$build/dashboard"
g++ "${flags[@]}" src/Rooms.cpp test/test_rooms.cpp -o "$build/rooms"
g++ "${flags[@]}" src/Protocol.cpp test/test_protocol.cpp -lcrypto -o "$build/protocol"
for name in fe ge sc sha512 keypair sign verify; do
  gcc -O2 -Ilib/ed25519/src -c "lib/ed25519/src/$name.c" -o "$build/$name.o"
done
objects=("$build"/{fe,ge,sc,sha512,keypair,sign,verify}.o)
g++ "${flags[@]}" -Ilib/ed25519/src src/Advert.cpp src/Protocol.cpp test/test_advert.cpp "${objects[@]}" -lcrypto -o "$build/advert"
g++ "${flags[@]}" -Ilib/ed25519/src src/Companion.cpp src/Contacts.cpp src/Advert.cpp src/Protocol.cpp src/Rooms.cpp test/test_companion.cpp "${objects[@]}" -lcrypto -o "$build/companion"
g++ "${flags[@]}" src/Gnss.cpp src/Dashboard.cpp src/Settings.cpp test/test_gnss.cpp -o "$build/gnss"
g++ "${flags[@]}" -Itest/fakes src/Rooms.cpp src/RoomStore.cpp test/test_chat_store.cpp -o "$build/chat_store"
g++ "${flags[@]}" src/Rooms.cpp src/ChatArchive.cpp test/test_chat_archive.cpp -o "$build/chat_archive"
g++ "${flags[@]}" -DARDUINO -Itest/disk_fakes src/Rooms.cpp src/ChatArchive.cpp src/ChatDisk.cpp test/test_chat_disk.cpp -o "$build/chat_disk"
g++ "${flags[@]}" test/test_frame_diff.cpp -o "$build/frame_diff"
g++ "${flags[@]}" test/test_native_splash.cpp -o "$build/native_splash"
for name in dashboard rooms protocol advert companion gnss chat_store chat_archive chat_disk frame_diff native_splash; do "$build/$name"; done
