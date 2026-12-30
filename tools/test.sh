#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
for test in Tests MixTests InertiaTests TailTests FollowTests LongRunTests; do
    "${CXX:-g++}" -std=c++17 -O2 "$test.cpp" -o "$tmp/$test"
    "$tmp/$test"
done
