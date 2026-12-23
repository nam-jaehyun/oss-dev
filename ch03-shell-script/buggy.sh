#!/bin/bash
# buggy.sh: 500 오류가 100건을 넘으면 알린다 (버그가 있다)
log=$1
n=$(grep -c ' 500 ' $log)
if [ $n > 100 ]; then
    echo "too many errors: $n"
fi
