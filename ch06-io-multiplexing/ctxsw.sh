#!/bin/bash
# ctxsw.sh: Process의 모든 Thread가 겪은 Context Switch 수 합계
# usage: ./ctxsw.sh 이름
case "$1" in echo_thread|kvd) ;; *) echo "usage: $0 echo_thread|kvd" >&2; exit 2;; esac
pid=$(pgrep -u "$UID" -x "$1") || { echo "no process: $1" >&2; exit 1; }
[[ "$pid" =~ ^[0-9]+$ ]] || { echo "서버 하나만 실행하세요." >&2; exit 1; }
ps -o nlwp,rss -p "$pid" || exit 1
set -o pipefail
cat /proc/"$pid"/task/*/status |
    awk -v name="$1" '/^Threads/ {t = $2}
         /^voluntary_ctxt/ {v += $2} /^nonvoluntary_ctxt/ {nv += $2}
         END {printf "%s: threads %d, voluntary %d, nonvoluntary %d\n", name, t, v, nv}'
