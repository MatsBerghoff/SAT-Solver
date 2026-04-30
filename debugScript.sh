#!/usr/bin/env bash
rm test.txt
for i in $(seq 1 10)
do
    RANDOM_SEED=$(shuf -i 0-4294967295 -n 1)
    GSL_RNG_SEED=$RANDOM_SEED ./CreateInstance -t -l 8 > tree${i}.txt
    OUTPUT=$(cat tree${i}.txt | ./CalculateBPMessages)
    if ! [[ $OUTPUT == *"2."* || $OUTPUT == *"-"* ]]
    then
        rm tree${i}.txt
        echo $OUTPUT >> test.txt
    else
        echo $OUTPUT >> tree${i}.txt
        echo $RANDOM_SEED >> tree${i}.txt
    fi
done