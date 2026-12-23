#!/bin/bash
# calc.sh: 정수 계산기. usage: ./calc.sh 숫자 연산자 숫자 (곱하기는 x)
if [ $# -ne 3 ]; then
    echo "usage: $0 num op num" >&2
    exit 2
fi
a=$1; op=$2; b=$3
integer='^-?(0|[1-9][0-9]{0,8})$'
if ! [[ $a =~ $integer && $b =~ $integer ]]; then
    echo "error: expected decimal integers of up to nine digits" >&2
    exit 2
fi
case $op in
    +) echo $((a + b)) ;;
    -) echo $((a - b)) ;;
    x) echo $((a * b)) ;;
    /) if [ "$b" -eq 0 ]; then
           echo "error: divide by zero" >&2
           exit 1
       fi
       echo $((a / b)) ;;
    *) echo "error: unknown operator: $op" >&2
       exit 2 ;;
esac
