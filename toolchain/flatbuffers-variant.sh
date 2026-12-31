#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Sélection explicite : la variante générale reste inchangée par défaut.
case ${PS4_KIT_FLATBUFFERS_VARIANT:-default} in
 default) fb_lock="$toolchain/flatbuffers.lock.json";;
 piers) fb_lock="$toolchain/flatbuffers-piers.lock.json";;
 *) echo "Variante FlatBuffers inconnue" >&2; exit 2;;
esac
read -r version source_directory sha notice <<< "$(python3 -B - "$fb_lock" <<'PY'
import json,re,sys
j=json.load(open(sys.argv[1]))
v=j["version"]
src=j.get("source_directory","flatbuffers-"+j.get("commit",""))
sha=j["sha256"]
notice=j["license_sha256"]
if not re.fullmatch(r"[0-9]+[.][0-9]+[.][0-9]+",v) or not re.fullmatch(r"flatbuffers-[0-9a-f.]+",src):
    raise ValueError("Identité FlatBuffers invalide")
if not all(re.fullmatch(r"[a-f0-9]{64}",s) for s in (sha,notice)):
    raise ValueError("Empreinte FlatBuffers invalide")
print(v,src,sha,notice)
PY
)"
[[ $version && $source_directory && $sha && $notice ]]
