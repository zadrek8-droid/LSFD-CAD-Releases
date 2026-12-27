"""Publish only individually reviewed Git blobs onto the existing public branch."""
import argparse
import hashlib
import json
import re
import subprocess
import tempfile
from pathlib import Path, PurePosixPath

REMOTE = "https://github.com/zadrek8-droid/LSFD-CAD-Releases.git"
BRANCH = "main"
MANIFEST = "scripts/public-source.sha256"
INDEX = ".public-source.json"
SECRET = re.compile(
    rb"(?:gh[pousr]_[A-Za-z0-9]{30,}|github_pat_[A-Za-z0-9_]{30,}|"
    rb"-----BEGIN [A-Z ]*PRIVATE KEY-----|https?://[^/\s:@]+:[^/\s@]+@)"
)


def git(directory, *arguments):
    return subprocess.check_output(["git", *arguments], cwd=directory)


def public_path(name):
    path = PurePosixPath(name)
    if (not re.fullmatch(r"[A-Za-z0-9_./-]+", name)
            or str(path) != name or path.is_absolute()
            or any(part.lower() == ".git" or part == ".." for part in path.parts)
            or name in (MANIFEST, INDEX)
            or (path.name.startswith(".env") and name != "server/.env.example")
            or path.suffix.lower() in {".sqlite", ".db", ".key", ".pem", ".pfx", ".7z", ".zip"}):
        raise ValueError(f"Path outside the export policy: {name}")
    return path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("commit")
    parser.add_argument("--push", action="store_true")
    args = parser.parse_args()
    root = Path(git(None, "rev-parse", "--show-toplevel").decode().strip())
    commit = git(root, "rev-parse", "--verify", "--end-of-options", args.commit + "^{commit}").decode().strip()
    manifest = git(root, "show", f"{commit}:{MANIFEST}").decode("ascii")
    files = {}
    for line in manifest.splitlines():
        digest, name = line.split("  ", 1)
        public_path(name)
        if name in files or not re.fullmatch(r"[a-f0-9]{64}", digest):
            raise ValueError(f"Invalid manifest entry: {name}")
        mode = git(root, "ls-tree", "--full-tree", commit, "--", name).split(b" ", 1)[0]
        if mode not in (b"100644", b"100755"):
            raise ValueError(f"Expected a regular Git blob: {name}")
        data = git(root, "show", f"{commit}:{name}")
        if hashlib.sha256(data).hexdigest() != digest or SECRET.search(data):
            raise ValueError(f"Hash mismatch or credential pattern: {name}")
        files[name] = data

    required = {"README.md", "CHANGELOG.md", "AGENTS.md", "SECURITY.md", "CONTRIBUTING.md",
                "docs/INDEX.md", "client/version.h", "build.ps1", "server/package-lock.json"}
    if not required <= files.keys():
        raise ValueError("The snapshot lacks required source or documentation files")

    with tempfile.TemporaryDirectory(prefix="lsfd-public-") as directory:
        git(None, "clone", "--depth", "1", "--single-branch", "--branch", BRANCH, REMOTE, directory)
        checkout = Path(directory)
        metadata = checkout / INDEX
        if metadata.exists():
            prior = json.loads(metadata.read_text(encoding="utf-8"))
            for name in set(prior["files"]) - files.keys():
                checkout.joinpath(*public_path(name).parts).unlink(missing_ok=True)
        for name, data in files.items():
            destination = checkout.joinpath(*public_path(name).parts)
            if destination.resolve() != destination or destination.is_symlink():
                raise ValueError(f"Unexpected destination: {name}")
            destination.parent.mkdir(parents=True, exist_ok=True)
            destination.write_bytes(data)
        metadata.write_text(json.dumps({"sourceCommit": commit, "files": sorted(files)}, indent=2) + "\n",
                            encoding="utf-8")
        git(checkout, "-c", "core.autocrlf=false", "add", "--all")
        print(git(checkout, "diff", "--cached", "--stat").decode())
        if args.push and git(checkout, "diff", "--cached", "--name-only"):
            git(checkout, "-c", "user.name=LSFD CAD", "-c",
                "user.email=lsfd-cad@users.noreply.github.com", "commit", "-m", "Sync reviewed LSFD CAD source")
            git(checkout, "push", "origin", f"HEAD:refs/heads/{BRANCH}")


if __name__ == "__main__":
    main()
