#!/usr/bin/env bash
# ./build.sh test   (on the codespace, against the mock menu)
# ./build.sh        (console build: out/*.elf)
set -euo pipefail
cd "$(dirname "$0")"
rm -rf FruitBasket/apps/leonida && cp -r apps/leonida FruitBasket/apps/leonida
if [ "${1:-}" = test ]; then
  python3 apps/leonida/mock.py & trap "kill $!" EXIT; sleep 1
  make -C FruitBasket test APP=leonida && echo "TEST PASSED"
else
  make -C FruitBasket/apps/leonida release
  mkdir -p out && cp FruitBasket/apps/leonida/build/*.elf out/
  ls out
fi
