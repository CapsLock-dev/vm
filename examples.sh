#!/bin/bash

usage() {
    echo "Usage: $0 [--compile] [--run]"
    echo "  --compile   Assemble examples"
    echo "  --run       Run compiled examples"
    echo "  (no flag)   Compile and run every examples/*.gasm"
}

compile() {
    local src name
    local cnt=1
    for src in examples/*.gasm; do
        name="$(basename "$src" .gasm)"
        echo "$cnt. $name compile: "
        ./build/bin/gasm "$src" -o "build/$name.gm"
        ((cnt += 1))
    done
}

run() {
    local src name
    local cnt=1
    for src in examples/*.gasm; do
        name="$(basename "$src" .gasm)"
        echo "$cnt. $name example: "
        ./build/bin/gme "build/$name.gm"
        ((cnt += 1))
    done
}

if [ $# -eq 0 ]; then
    compile
    run
    exit 0
fi

do_compile=0
do_run=0

while [ $# -gt 0 ]; do
    case "$1" in
        --compile) do_compile=1 ;;
        --run)     do_run=1 ;;
        -h|--help) usage; exit 0 ;;
        *)         echo "Unknown option: $1" >&2; usage >&2; exit 1 ;;
    esac
    shift
done

[ "$do_compile" -eq 1 ] && compile
[ "$do_run" -eq 1 ] && run
exit 0
