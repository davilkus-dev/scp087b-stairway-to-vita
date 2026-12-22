#!/usr/bin/env python3
"""Transactional USB deployment. Run only when the game is closed and VitaShell exports ux0."""
import argparse
import contextlib
import hashlib
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parents[1]
MARKER = 'dg_owner.txt'
# Promoter-generated files must survive direct updates; never source them from a VPK.
PROTECTED = ('sce_sys/package', 'sce_sys/keystone', 'sce_sys/clearsign')

class DeployError(Exception): pass

def sha(path):
    digest=hashlib.sha256()
    with path.open('rb') as f:
        for chunk in iter(lambda: f.read(1024*1024), b''): digest.update(chunk)
    return digest.hexdigest()

def is_protected(name):
    return any(name.lower() == p or name.lower().startswith(p + '/') for p in PROTECTED)

def files(root):
    return {p.relative_to(root).as_posix(): p for p in root.rglob('*') if p.is_file()}

def validate_root(root):
    if not (root/'app/VITASHELL/eboot.bin').is_file() or not (root/'data').is_dir():
        raise DeployError('Not a recognized Vita ux0 drive (VitaShell and data folder required). Select SD2Vita in VitaShell.')

def parse_owner(path):
    lines=path.read_text(encoding='utf-8').splitlines()
    if len(lines)!=2 or not re.fullmatch(r'[A-Z0-9]{9}',lines[0]) or not re.fullmatch(r'[0-9a-fA-F-]{36}',lines[1]):
        raise DeployError('Invalid deployment ownership marker.')
    return lines[0],lines[1]

def extract_package(vpk, stage):
    seen=set()
    with zipfile.ZipFile(vpk) as z:
        for entry in z.infolist():
            name=entry.filename.rstrip('/')
            parts=name.split('/')
            if not name or any(p in ('','.', '..') or re.search(r'[\\:<>"|?*]',p) or p.endswith((' ','.')) for p in parts):
                raise DeployError(f'Unsafe VPK path: {entry.filename}')
            if ((entry.external_attr >> 16) & 0o170000) == 0o120000 or is_protected(name):
                raise DeployError(f'Unexpected symlink/installer file in VPK: {name}')
            if name.casefold() in seen: raise DeployError(f'Duplicate VPK path: {name}')
            seen.add(name.casefold())
            target=stage.joinpath(*parts)
            if entry.is_dir(): target.mkdir(parents=True,exist_ok=True); continue
            target.parent.mkdir(parents=True,exist_ok=True)
            with z.open(entry) as src, target.open('xb') as dst: shutil.copyfileobj(src,dst)
    if not (stage/MARKER).is_file():
        raise DeployError('VPK lacks its deployment ownership marker.')
    identity = parse_owner(stage/MARKER)
    required = ['eboot.bin', 'sce_sys/param.sfo']
    # These IDs come from declarations under tools/ and in cmake/ProbePackage.cmake.
    # Their app names are registered in build.sh.
    if identity[0] in ('DAVG00088', 'DAVG00089', 'DAVG00090', 'DAVG00091', 'DAVG00092'):
        required.append('dg_permissions.txt')
    else:
        required.extend(('sce_sys/icon0.png', 'sce_sys/pic0.png', 'sce_sys/livearea/contents/template.xml'))
    if any(not (stage/p).is_file() for p in required): raise DeployError('VPK lacks required project files.')
    return identity

def copy_verified(src,dst):
    dst.parent.mkdir(parents=True,exist_ok=True)
    shutil.copyfile(src,dst)
    if sha(src)!=sha(dst): raise DeployError(f'Copy verification failed: {dst}')

def sync_disk():
    if hasattr(os,'sync'): os.sync()

def metadata(root):
    return {k:sha(p) for k,p in files(root).items() if k.lower().startswith('sce_sys/') and not is_protected(k)}

def stage_install(vpk,root,title):
    dest=root/'data'/f'{title}.vpk'; temp=dest.with_suffix('.vpk.tmp')
    try:
        temp.touch(exist_ok=False)
    except FileExistsError:
        raise DeployError(f'Old temporary VPK exists: {temp}. Inspect/remove it before retrying.')
    try:
        copy_verified(vpk,temp)
        os.replace(temp,dest)
    except BaseException:
        temp.unlink(missing_ok=True)
        raise
    sync_disk()
    print(f'[INSTALL] Copied to ux0:data/{title}.vpk. Eject USB, exit USB mode, install with VitaShell.')

def deploy(vpk,root,force_install=False):
    validate_root(root)
    with tempfile.TemporaryDirectory(prefix='vita-vpk-') as local:
        payload=Path(local)
        title,owner=extract_package(vpk,payload)
        app=root/'app'/title
        tx=root/'data'/f'{title}-deploy'
        new=tx/'new'; old=tx/'previous'
        if tx.exists():
            raise DeployError(f'Interrupted transaction exists: ux0:data/{tx.name}. Do not delete it blindly; see "Recovery" in docs/DEPLOYMENT.md.')
        if not app.exists():
            stage_install(vpk,root,title); return 'install'
        if not (app/MARKER).is_file() or parse_owner(app/MARKER)!=(title,owner):
            raise DeployError(f'Title ID collision or unowned installation: {title}. Nothing overwritten. Choose a different Title ID.')
        if not (app/'eboot.bin').is_file(): raise DeployError('Installed application is incomplete; inspect before updating.')
        installed_permissions = app/'dg_permissions.txt'
        new_permissions = payload/'dg_permissions.txt'
        permissions_changed = installed_permissions.is_file() != new_permissions.is_file() or (
            new_permissions.is_file() and sha(installed_permissions) != sha(new_permissions))
        if force_install or metadata(app)!=metadata(payload) or permissions_changed:
            print('[INFO] Metadata changed or --install requested. Use VitaShell installer to refresh registration/cache.')
            stage_install(vpk,root,title); return 'install'
        # Preserve installer-generated package files, not arbitrary stale game files.
        source=files(payload)
        source.update({k:p for k,p in files(app).items() if is_protected(k)})
        needed=sum(p.stat().st_size for p in source.values())
        if shutil.disk_usage(root).free < needed + 8*1024*1024:
            raise DeployError('Not enough free space to stage a verified update before deleting the old build.')
        print(f'[UPDATE] Staging {len(source)} files ({needed/1048576:.1f} MiB).')
        tx.mkdir(); new.mkdir()
        try:
            for name,p in source.items(): copy_verified(p,new/name)
            sync_disk()
            # Rename on same volume: do not destroy old build until new build is present.
            app.rename(old)
            try:
                new.rename(app)
                sync_disk()
                if not (app/'eboot.bin').is_file() or parse_owner(app/MARKER)!=(title,owner):
                    raise DeployError('Post-swap verification failed.')
            except BaseException:
                if app.exists() and not new.exists(): app.rename(new)
                if not app.exists() and old.exists(): old.rename(app)
                sync_disk()
                raise
            shutil.rmtree(old)
            tx.rmdir()
            sync_disk()
        except BaseException:
            # Only remove staging if old installation is certainly still available.
            if app.exists() and not old.exists():
                if new.exists(): shutil.rmtree(new)
                if tx.exists() and not any(tx.iterdir()): tx.rmdir()
            else:
                print(f'[RECOVERY] Keep {tx}; previous build may still be there.',file=sys.stderr)
            raise
        print(f'[OK] Full payload replaced in ux0:app/{title}; stale game files removed.')
        print('[OK] Safely eject from Windows, exit USB mode, launch the same bubble.')
        return 'update'

NOT_FOUND='Vita USB storage not found. Close your game, open VitaShell, select SD2Vita / USB, press SELECT, and try again.'

def check_drive(drive):
    """With --drive: the Windows drive must exist and look like VitaShell's ux0 (the checks of discover_drive) before any mount."""
    letter=drive[0].upper()  # already validated as one letter; it is the only text put into the script
    ps=f"$r='{letter}:\\'; if ((Test-Path -LiteralPath ($r + 'app\\VITASHELL\\eboot.bin') -PathType Leaf) -and (Test-Path -LiteralPath ($r + 'data') -PathType Container)) {{ 'VITA-OK' }}"
    try: result=subprocess.run(['powershell.exe','-NoProfile','-NonInteractive','-Command',ps],capture_output=True,text=True,check=True,timeout=20)
    except (OSError,subprocess.SubprocessError) as e: raise DeployError(f'Windows check of drive {letter}: failed. Use --root /mnt/{letter.lower()} instead.') from e
    if 'VITA-OK' not in result.stdout.split(): raise DeployError(NOT_FOUND)
    return letter+':'

def discover_drive(explicit):
    if explicit:
        if not re.fullmatch(r'[A-Za-z]:?',explicit): raise DeployError('Use --drive E: (one drive letter).')
        return check_drive(explicit)
    ps="Get-PSDrive -PSProvider FileSystem | Where-Object { $_.Name -match '^[A-Z]$' -and (Test-Path -LiteralPath ($_.Root + 'app\\VITASHELL\\eboot.bin') -PathType Leaf) -and (Test-Path -LiteralPath ($_.Root + 'data') -PathType Container) } | ForEach-Object { $_.Name + ':' }"
    try: result=subprocess.run(['powershell.exe','-NoProfile','-NonInteractive','-Command',ps],capture_output=True,text=True,check=True,timeout=20)
    except (OSError,subprocess.SubprocessError) as e: raise DeployError('Windows USB drive discovery failed. Use --drive E: or --root /mnt/e.') from e
    drives=[s.strip() for s in result.stdout.splitlines() if re.fullmatch(r'[A-Za-z]:',s.strip())]
    if not drives: raise DeployError(NOT_FOUND)
    if len(drives)!=1: raise DeployError('Multiple Vita-like drives found. Specify --drive E: explicitly.')
    return drives[0]

@contextlib.contextmanager
def mounted(drive):
    existing=Path('/mnt')/drive[0].lower()
    if os.path.ismount(existing):
        validate_root(existing); yield existing; return
    # Removable drives often are not automounted in WSL.
    folder = tempfile.mkdtemp(prefix='vita-usb-')
    print(f'[USB] Mounting {drive} with drvfs (sudo may prompt).',flush=True)
    try:
        try: subprocess.run(['sudo','mount','-t','drvfs',drive,folder],check=True)
        except (OSError,subprocess.SubprocessError) as e: raise DeployError(f'Could not mount drive {drive} ({e}). Close your game, open VitaShell, select SD2Vita / USB, press SELECT, and try again.') from e
        try:
            validate_root(Path(folder)); yield Path(folder)
        finally:
            sync_disk()
            subprocess.run(['sudo','umount',folder],check=True)
    finally:
        # Never recursively delete a mount point, even after a failed unmount.
        if not os.path.ismount(folder):
            os.rmdir(folder)
        else:
            print(f'[WARNING] USB still mounted at {folder}; unmount manually before ejecting.',file=sys.stderr)

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--vpk',type=Path,default=ROOT/'build/vita/game.vpk')
    parser.add_argument('--drive',help='Windows drive letter override, e.g. E:')
    parser.add_argument('--root',type=Path,help='Already mounted Vita ux0 root (advanced)')
    parser.add_argument('--install',action='store_true',help='Stage VPK instead of direct update; still checks ownership')
    args=parser.parse_args()
    try:
        if not args.vpk.is_file(): raise DeployError('VPK missing. Run ./build.sh first.')
        if args.root and args.drive: raise DeployError('Use either --root or --drive, not both.')
        if args.root: deploy(args.vpk,args.root.resolve(),args.install)
        else:
            with mounted(discover_drive(args.drive)) as root: deploy(args.vpk,root,args.install)
        return 0
    except KeyboardInterrupt:
        print('[ERROR] Interrupted. Inspect any remaining transaction before retrying.',file=sys.stderr); return 130
    except (DeployError,OSError,ValueError,RuntimeError,zipfile.BadZipFile,subprocess.SubprocessError) as e:
        print(f'[ERROR] {e}',file=sys.stderr); return 1

if __name__=='__main__': sys.exit(main())
