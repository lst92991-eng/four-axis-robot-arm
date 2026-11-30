#!/bin/sh
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$root"
site=${1:-${SCARA_SITE:-config/site/installation.toml}}
model=${2:-models/xiangqi14-local-v3-rv1106.rknn}
exec "$root/bin/scara_game" "$site" "$model"
