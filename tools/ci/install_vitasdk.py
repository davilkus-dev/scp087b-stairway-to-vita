#!/usr/bin/env python3
"""Install the pinned VitaSDK without Docker (D-147).

Downloads the layers of the official `vitasdk/vitasdk` image (Docker Hub, linux/amd64, pinned by
digest below) and unpacks only `usr/local/vitasdk/` into DEST. Used by GitHub Actions and by the
Claude Code cloud setup script (tools/ci/cloud_setup.sh), so both build with the same SDK. The image
is Ubuntu 24.04 based: run it on an Ubuntu 24.04 (glibc 2.39) host.

  python3 tools/ci/install_vitasdk.py [--dest DIR]      # default: $VITASDK, else ~/vitasdk

Standard library only. Every layer is checked against its sha256 digest. Re-running with the same
pin does nothing (DEST/.image-digest records it).
"""
import argparse
import hashlib
import json
import os
import shutil
import sys
import tarfile
import tempfile
import urllib.parse
import urllib.request
from pathlib import Path, PurePosixPath

IMAGE = "vitasdk/vitasdk"
# linux/amd64 manifest of vitasdk/vitasdk:latest on 2026-12-04 (VitaSDK channel 2026.08, built 2026-12-03).
# Change the SDK by changing this pin only (decision D-147).
DIGEST = "sha256:1502c6593061bb8b56213552b8811c6d148910440e732cb5941ba820deab279e"
PREFIX = "usr/local/vitasdk/"
REGISTRY = "https://registry-1.docker.io/v2/"
MANIFEST_TYPES = "application/vnd.oci.image.manifest.v1+json, application/vnd.docker.distribution.manifest.v2+json"


class InstallError(Exception):
    pass


class _DropAuthOnRedirect(urllib.request.HTTPRedirectHandler):
    """Blob downloads redirect to a storage host with a signed URL; that host refuses (HTTP 400) a request that also
    carries the registry's bearer token, so the token is sent only to the host it was issued for."""

    def redirect_request(self, req, fp, code, msg, headers, newurl):
        new = super().redirect_request(req, fp, code, msg, headers, newurl)
        if new is not None and urllib.parse.urlsplit(newurl).hostname != urllib.parse.urlsplit(req.full_url).hostname:
            new.remove_header("Authorization")
        return new


_opener = urllib.request.build_opener(_DropAuthOnRedirect)


def _get(url, headers=None):
    req = urllib.request.Request(url, headers=headers or {})
    return _opener.open(req, timeout=120)


def token(image):
    url = f"https://auth.docker.io/token?service=registry.docker.io&scope=repository:{image}:pull"
    with _get(url) as r:
        return json.load(r)["token"]


def layers(image, digest, tok):
    with _get(f"{REGISTRY}{image}/manifests/{digest}", {"Authorization": f"Bearer {tok}", "Accept": MANIFEST_TYPES}) as r:
        body = r.read()
    if "sha256:" + hashlib.sha256(body).hexdigest() != digest:
        raise InstallError("manifest does not match the pinned digest")
    return [layer["digest"] for layer in json.loads(body)["layers"]]


def download(image, digest, tok, out):
    h = hashlib.sha256()
    with _get(f"{REGISTRY}{image}/blobs/{digest}", {"Authorization": f"Bearer {tok}"}) as r, open(out, "wb") as f:
        while chunk := r.read(1 << 20):
            h.update(chunk)
            f.write(chunk)
    if "sha256:" + h.hexdigest() != digest:
        raise InstallError(f"layer {digest} failed its sha256 check")


def _inside(member_name):
    """Path of a tar member relative to PREFIX, or None if it lies outside."""
    name = member_name[2:] if member_name.startswith("./") else member_name
    if not name.startswith(PREFIX):
        return None
    rel = PurePosixPath(name[len(PREFIX):])
    if rel.is_absolute() or ".." in rel.parts:
        raise InstallError(f"unsafe path in layer: {member_name}")
    return rel


def apply_layer(layer_path, dest):
    """Apply one image layer to dest: OCI whiteouts first, then the files under PREFIX."""
    dest = Path(dest)
    with tarfile.open(layer_path) as tar:
        members = []
        for m in tar.getmembers():
            rel = _inside(m.name)
            if rel is None or str(rel) == ".":
                continue
            base = rel.name
            if base == ".wh..wh..opq":  # opaque directory: drop what lower layers put there
                target = dest / rel.parent
                if target.is_dir():
                    for child in target.iterdir():
                        shutil.rmtree(child) if child.is_dir() and not child.is_symlink() else child.unlink()
                continue
            if base.startswith(".wh."):  # whiteout: delete the named entry
                target = dest / rel.parent / base[4:]
                if target.is_dir() and not target.is_symlink():
                    shutil.rmtree(target)
                elif target.exists() or target.is_symlink():
                    target.unlink()
                continue
            if m.islnk():
                link = _inside(m.linkname)
                if link is None:
                    raise InstallError(f"hard link out of the SDK: {m.name}")
                m.linkname = str(link)
            m.name = str(rel)
            members.append(m)
        tar.extractall(dest, members=members, filter="tar")


def install(dest, image=IMAGE, digest=DIGEST):
    dest = Path(dest)
    marker = dest / ".image-digest"
    if marker.is_file() and marker.read_text().strip() == digest:
        print(f"[OK] VitaSDK already at {dest} ({digest[:19]})")
        return False
    tok = token(image)
    digests = layers(image, digest, tok)
    staging = dest.with_name(dest.name + ".partial")
    shutil.rmtree(staging, ignore_errors=True)
    staging.mkdir(parents=True)
    with tempfile.TemporaryDirectory() as tmp:
        for i, d in enumerate(digests, 1):
            path = Path(tmp) / "layer"
            print(f"[{i}/{len(digests)}] {d[:19]}", flush=True)
            download(image, d, tok, path)
            apply_layer(path, staging)
            path.unlink()
    if not (staging / "share/vita.toolchain.cmake").is_file():
        raise InstallError("the image holds no VitaSDK under /" + PREFIX)
    (staging / ".image-digest").write_text(digest + "\n")
    shutil.rmtree(dest, ignore_errors=True)
    staging.rename(dest)
    print(f"[OK] VitaSDK installed at {dest}")
    return True


def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    p.add_argument("--dest", default=os.environ.get("VITASDK") or str(Path.home() / "vitasdk"))
    a = p.parse_args(argv)
    try:
        install(a.dest)
    except (InstallError, OSError) as e:
        print(f"[ERROR] {e}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
