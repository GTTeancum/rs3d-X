#!/usr/bin/env bash
set -eu
here=$(cd "$(dirname "$0")" && pwd);r=$(cd "$here/../../.."&&pwd)
o=$(mktemp -d);trap 'rm -rf "$o"' EXIT
"${CC:-cc}" -O2 -std=c11 -Wall -Wextra -Werror -I"$r/src" -DRS3D_NV2A_SUBMIT_PHASES -DRS3D_NV2A_PROFILE -DRS3D_NV2A_DETAIL_PROFILE "$here/meter_test.c" -o "$o/check"
"$o/check"
