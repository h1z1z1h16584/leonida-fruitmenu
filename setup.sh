#!/usr/bin/env bash
set -euo pipefail
sudo apt-get update
sudo apt-get install -y clang lld llvm make unzip python3-numpy python3-pil
curl -sSLfo /tmp/sdk.zip https://github.com/ps5-payload-dev/sdk/releases/latest/download/ps5-payload-sdk.zip
sudo unzip -qo /tmp/sdk.zip -d /opt
[ -d FruitBasket ] || git clone https://github.com/hadobedo/FruitBasket
git -C FruitBasket checkout -q 25295716da34df91b35b0a5bb38a3e61bb4b2ea8
