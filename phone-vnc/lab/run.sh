#!/bin/bash
# run.sh [OUT]: builds the lab and runs all checks without a network or open ports. Pictures go to OUT.
set -e; here=$(cd "$(dirname "$0")" && pwd); out=$(mkdir -p "${1:-/tmp/phone-vnc-out}" && cd "${1:-/tmp/phone-vnc-out}" && pwd); chmod 777 "$out"
docker build -q -t phone-vnc-lab - < "$here/Containerfile"
box=$(docker run -d --init --network none --cpus 1 --memory 900m -v "$here:/lab:ro" -v "$here/..:/phone:ro" -v "$out:/out" phone-vnc-lab sleep 3600)
trap 'docker rm -f $box >/dev/null' EXIT
x() { docker exec "$box" bash -c ". /tmp/env; cd /tmp; export PYTHONPATH=/lab PYTHONDONTWRITEBYTECODE=1; $*"; }
docker exec -d "$box" bash -c '/lab/desk.sh false > /tmp/desk.out 2>&1; sleep 3600'; sleep 25
x 'cp /phone/phone-screen /phone/phone-vnc.service /tmp; cp /lab/*.py /tmp; python3 /tmp/unit.py'
S="-noxdamage -wait 10 -defer 10 -sb 86400 -ping 10 -xrandr newfbsize"
x "python3 /lab/life.py /tmp/phone-screen -- $S"
x "python3 /lab/measure.py 'as it was, after 75 quiet seconds' --quiet --idle 75 -- -noxdamage; python3 /lab/measure.py 'now, after 75 quiet seconds' --quiet --idle 75 -- $S"
