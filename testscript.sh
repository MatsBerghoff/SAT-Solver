#!/usr/bin/env bash
D=1.5
for i in $(seq 1 21)
do
    for j in $(seq 1 100)
    do
        GSL_RNG_SEED=$(shuf -i 0-4294967295 -n 1) ./CreateInstance -t -k 2 -d $D -l 14 | ./CalculateBPMessages
    done
    D=$(echo "$D + 0.05" | bc)
done