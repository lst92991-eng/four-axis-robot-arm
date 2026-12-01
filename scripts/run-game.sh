#!/bin/sh
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$root"
default_site="installation.toml"
if [ -f "site/installation.toml" ]; then
  default_site="site/installation.toml"
fi
site=${1:-${SCARA_SITE:-$default_site}}
model=${2:-third_party/rknn_yolo/xiangqi14-local-v3-rv1106.rknn}
exec "$root/bin/scara_game" "$site" "$model"
