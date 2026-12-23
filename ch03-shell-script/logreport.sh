#!/bin/bash
# logreport.sh: 접속 로그 요약 보고서
# usage: ./logreport.sh [-n 개수] 로그파일
top=3

usage() {
    echo "usage: $0 [-n count] logfile" >&2
    exit 2
}

count_status() {            # $1: 상태 코드 → 그 코드의 줄 수
    awk -v c="$1" '$9==c{n++}END{print n+0}' < "$log"
}

if [ "$1" = "-n" ]; then
    [[ $# == 3 && $2 =~ ^[1-9][0-9]{0,3}$ ]] || usage
    top=$2; shift 2
fi
[ $# -eq 1 ] || usage
log=$1
if [ ! -f "$log" ]; then
    echo "error: no such file: $log" >&2
    exit 1
fi

if [ ! -r "$log" ]; then
    echo "error: cannot read: $log" >&2
    exit 1
fi

echo "== $log ($(wc -l < "$log") lines)"
for code in 200 404 500; do
    echo "status $code: $(count_status "$code")"
done

echo "== top $top IP"
grep -oE '^[0-9.]+' < "$log" | sort | uniq -c | sort -rn | head -n "$top"

n500=$(count_status 500)
if [ "$n500" -gt 0 ]; then
    echo "== 500 by 10 min"
    awk '$9 == 500 {print substr($4, 14, 4) "0"}' < "$log" | sort | uniq -c
fi
