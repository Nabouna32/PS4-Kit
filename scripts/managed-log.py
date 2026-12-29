#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Journaux de construction bornés : dernier résultat, preuve légère et échec protégé."""
import argparse
from contextlib import contextmanager
import fcntl
import hashlib
import json
import os
from pathlib import Path
import re
import runpy
import stat
import subprocess
import sys
import tempfile
import time

JOBS = ("configure", "build", "kit-test")
GUARD = Path(__file__).with_name("disk_guard.py")


def require(ok, message):
    if not ok:
        raise ValueError(message)


def canonical(root):
    require(root.is_absolute() and root.resolve() == root and root.is_dir(),
            "Workspace absolu, existant et non redirigé requis")


def regular(path):
    if not path.exists() and not path.is_symlink():
        return None
    info = path.lstat()
    require(stat.S_ISREG(info.st_mode) and info.st_nlink == 1 and path.resolve() == path,
            f"Journal redirigé ou non régulier : {path.name}")
    return info


def signature(info):
    require(info is not None, "Journal absent")
    return [info.st_dev, info.st_ino, info.st_size, info.st_mtime_ns]


def sha(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def paths(root, job):
    require(job in JOBS, "Journal inconnu")
    return root / (job + ".log"), root / (job + ".running.log"), root / ("." + job + "-log.json")


def write_proof(path, record):
    regular(path)
    with tempfile.NamedTemporaryFile(dir=path.parent, prefix=".log-proof-", delete=False,
                                     mode="w", encoding="utf-8") as out:
        temp = Path(out.name)
        try:
            json.dump(record, out, sort_keys=True)
            out.write("\n")
            out.flush()
            os.fsync(out.fileno())
            os.replace(temp, path)
        finally:
            temp.unlink(missing_ok=True)


def finish(root, job, code):
    log, active, proof = paths(root, job)
    info = regular(active)
    require(info is not None, "Journal actif absent")
    digest = sha(active)
    require(signature(regular(active)) == signature(info), "Journal actif modifié")
    regular(log)
    os.replace(active, log)
    status = "success" if code == 0 else ("interrupted" if code is None else "failure")
    record = dict(schema=1, job=job, status=status, returncode=code, ended=time.time(),
                  sha256=digest, bytes=info.st_size, identity=signature(regular(log)))
    write_proof(proof, record)
    return record


def read_proof(path):
    if regular(path) is None:
        return None
    try:
        record = json.loads(path.read_text())
    except (ValueError, OSError):
        return None
    return record if isinstance(record, dict) else None


@contextmanager
def locked(root):
    canonical(root)
    path = root / ".managed-logs.lock"
    regular(path)
    fd = os.open(path, os.O_CREAT | os.O_RDWR | os.O_NOFOLLOW, 0o666)
    try:
        require(os.path.samestat(os.fstat(fd), regular(path)), "Verrou journal remplacé")
        fcntl.flock(fd, fcntl.LOCK_EX | fcntl.LOCK_NB)
        yield
    finally:
        os.close(fd)


def guard_active(root):
    token = os.environ.get("PS4_KIT_DISK_FD")
    mode = os.environ.get("PS4_KIT_DISK_GUARD")
    require(mode in (None, "required"), "Mode d'admission invalide")
    if token is None:
        require(mode is None, "Journal sans FD du garde obligatoire")
        return False
    module = runpy.run_path(str(GUARD))
    _, key = module["volume"](root)
    require(module["acquire"](key) == int(token), "FD du garde invalide")
    return True


def plan(root, ttl_days, budget, pinned=(), now=None):
    canonical(root)
    require(7 <= ttl_days <= 14 and budget > 0, "Rétention ou budget invalide")
    require(set(pinned) <= set(JOBS), "Journal épinglé inconnu")
    if now is None:
        now = time.time()
    eligible, total = [], 0
    for job in JOBS:
        log, active, proof = paths(root, job)
        running = regular(active)
        info = regular(log)
        total += (running.st_size if running else 0) + (info.st_size if info else 0)
        if not info or running or job in pinned:
            continue
        record = read_proof(proof)
        if (record and record.get("schema") == 1 and record.get("job") == job
                and record.get("status") == "success" and record.get("returncode") == 0
                and record.get("identity") == signature(info)
                and record.get("bytes") == info.st_size
                and isinstance(record.get("ended"), (int, float))
                and 0 <= record["ended"] <= now
                and isinstance(record.get("sha256"), str)
                and re.fullmatch(r"[a-f0-9]{64}", record["sha256"])):
            eligible.append(dict(job=job, bytes=info.st_size, ended=record["ended"],
                                 sha256=record["sha256"], identity=record["identity"]))
    actions, remaining = [], total
    for item in sorted(eligible, key=lambda e: (e["ended"], e["job"])):
        expired = now - item["ended"] >= ttl_days * 86400
        if expired or remaining > budget:
            actions.append(dict(item, reason="ttl" if expired else "quota"))
            remaining -= item["bytes"]
    return dict(total_bytes=total, remaining_bytes=remaining, over_budget_protected=remaining > budget,
                actions=actions)


def prune(root, result):
    for action in result["actions"]:
        log, active, proof = paths(root, action["job"])
        record = read_proof(proof)
        info = regular(log)
        require(regular(active) is None and info is not None and record
                and record.get("status") == "success"
                and record.get("identity") == action["identity"] == signature(info)
                and record.get("sha256") == action["sha256"] == sha(log),
                "Journal modifié depuis le plan ; aucun retrait de ce journal")
        require(signature(regular(log)) == action["identity"], "Journal modifié pendant le contrôle")
        log.unlink()
        record["retired"] = True
        record["retired_reason"] = action["reason"]
        write_proof(proof, record)
    return result


def run(root, job, command, ttl_days, budget, pinned=()):
    canonical(root)
    require(7 <= ttl_days <= 14 and budget > 0, "Rétention ou budget invalide")
    require(set(pinned) <= set(JOBS), "Journal épinglé inconnu")
    protected = guard_active(root)
    with locked(root):
        log, active, proof = paths(root, job)
        require(job not in pinned or regular(log) is None, "Journal épinglé : ne pas écraser")
        if regular(active) is not None:
            # Un précédent processus interrompu a laissé son journal réservé.
            finish(root, job, None)
        regular(log)
        with active.open("xb") as stream:
            token = os.environ.get("PS4_KIT_DISK_FD")
            kwargs = {} if token is None else {"pass_fds": (int(token),)}
            try:
                with subprocess.Popen(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                      **kwargs) as child:
                    console = True
                    # read1 ne bloque pas en attendant de remplir 64 Kio.
                    while chunk := child.stdout.read1(65536):
                        stream.write(chunk)
                        stream.flush()
                        if console:
                            try:
                                sys.stdout.buffer.write(chunk)
                                sys.stdout.buffer.flush()
                            except BrokenPipeError:
                                console = False
                    code = child.wait()
            except OSError as error:
                message = f"Commande impossible : {error}\n".encode()
                stream.write(message)
                sys.stderr.buffer.write(message)
                code = 127
        if code < 0:
            code = 128 - code
        record = finish(root, job, code)
        result = plan(root, ttl_days, budget, pinned)
        if protected:
            prune(root, result)
        elif result["actions"]:
            print("Rétention différée : garde disque inactif.", file=sys.stderr)
        print(f"Journal {job}: {record['status']}, {record['bytes']} octets, SHA256 {record['sha256']}",
              file=sys.stderr)
        if result["over_budget_protected"]:
            print("Budget dépassé par des journaux protégés ; aucun échec retiré.", file=sys.stderr)
        return code


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", required=True, type=Path)
    parser.add_argument("--ttl-days", type=int, default=os.environ.get("PS4_KIT_LOG_TTL_DAYS", "14"))
    parser.add_argument("--budget-bytes", type=int, default=os.environ.get("PS4_KIT_LOG_BUDGET_BYTES", "1000000000"))
    parser.add_argument("--pin", action="append", choices=JOBS, default=[])
    commands = parser.add_subparsers(dest="action", required=True)
    execute = commands.add_parser("run")
    execute.add_argument("job", choices=JOBS)
    execute.add_argument("command", nargs=argparse.REMAINDER)
    sweep = commands.add_parser("sweep")
    sweep.add_argument("--apply", action="store_true")
    args = parser.parse_args()
    try:
        if args.action == "run":
            command = args.command[1:] if args.command[:1] == ["--"] else args.command
            require(bool(command), "Commande manquante")
            return run(args.root, args.job, command, args.ttl_days, args.budget_bytes, args.pin)
        if args.apply:
            require(guard_active(args.root), "Retrait des logs exige le garde hérité")
            with locked(args.root):
                result = prune(args.root, plan(args.root, args.ttl_days, args.budget_bytes, args.pin))
        else:
            result = plan(args.root, args.ttl_days, args.budget_bytes, args.pin)
        print(json.dumps(result, indent=2))
        return 0
    except (OSError, ValueError, TypeError, KeyError) as error:
        print(f"Journal refusé : {error}", file=sys.stderr)
        return 75 if isinstance(error, BlockingIOError) else 1


if __name__ == "__main__":
    sys.exit(main())
