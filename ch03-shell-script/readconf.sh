#!/bin/bash
# readconf.sh: key=value 설정 파일을 한 줄씩 읽는다
while IFS='=' read -r key value; do
    case $key in
        ''|'#'*) continue ;;
    esac
    echo "$key -> $value"
done < "${1:-app.conf}"
