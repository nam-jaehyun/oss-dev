#!/bin/bash
cd -- "$(dirname -- "$0")" || exit 1
mkdir -p reports || exit 1
set -C
./logreport.sh access.log > "reports/report-$(date +%F-%H%M%S).txt" 2>&1
