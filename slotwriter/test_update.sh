#!/bin/sh
set -eu
cd "$(dirname "$0")"; sh build.sh
T=$(mktemp -d); export AGENTOS_DATA="$T/data"; mkdir "$T/repo"
openssl genpkey -algorithm ed25519 -out "$T/key" 2>/dev/null; openssl pkey -in "$T/key" -pubout -out "$T/pub"
sign() { openssl pkeyutl -sign -inkey "$T/key" -rawin -in "$1" -out "$1.sig"; }
publish() { echo "system $1" > "$T/repo/image"; sign "$T/repo/image"
 python3 -c "import json,hashlib,os,sys,time;p=sys.argv[1];d=open(p+'/image','rb').read();json.dump({'version':int(sys.argv[2]),'sha256':hashlib.sha256(d).hexdigest(),'size':len(d),'expires':time.time()+int(sys.argv[3])},open(p+'/manifest.json','w'))" "$T/repo" "$1" "$2"
 sign "$T/repo/manifest.json"; }
up() { python3 update.py "file://$T/repo" "$T/pub"; }
no() { if up >/dev/null 2>&1; then echo "FAIL: accepted $1"; exit 1; fi; }
publish 2 600; up >/dev/null
for i in 1 2; do python3 slot.py boot >/dev/null; python3 slot.py healthy >/dev/null; done
no "same version"; publish 1 600; no "older version"; publish 3 -1; no "expired manifest"
publish 3 600; echo x >> "$T/repo/image"; no "changed image"
publish 3 600; echo " " >> "$T/repo/manifest.json"; no "changed manifest"
publish 3 600; up >/dev/null; python3 slot.py boot >/dev/null; python3 slot.py fail >/dev/null
up >/dev/null   # a rolled-back version may be retried
rm -rf "$T"; echo "update tests passed"
