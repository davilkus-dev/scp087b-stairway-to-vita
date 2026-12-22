import json
import shutil
import subprocess
import sys
import tempfile
import unittest
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
from stage_boot_shader import stage


class TestBootShader(unittest.TestCase):
    def test_stage_checked_in_program_and_reject_corruption(self):
        with tempfile.TemporaryDirectory() as temp:
            source = ROOT / 'tools/shader_baker/baked/probe.bin'
            output = Path(temp) / 'boot-triangle.bin'
            stage(source, output)
            original = source.read_bytes()
            self.assertEqual(output.read_bytes(), original)
            modified = Path(temp) / 'probe.bin'
            for data in (original[:11], original[:-1], original + b'X',
                         b'BAD!' + original[4:], original[:-1] + bytes([original[-1] ^ 1])):
                modified.write_bytes(data)
                with self.assertRaises(ValueError):
                    stage(modified, output)
                self.assertEqual(output.read_bytes(), original)

    def test_checked_in_bake_provenance(self):
        source = ROOT / 'tools/shader_baker/baked/probe.bin'
        record = source.with_suffix('.json')
        commit = json.loads(record.read_text())['vitagl_commit']
        with tempfile.TemporaryDirectory() as temp:
            output = Path(temp) / 'boot-triangle.bin'
            stage(source, output, record, commit)
            self.assertEqual(output.read_bytes(), source.read_bytes())
            output.unlink()
            with self.assertRaisesRegex(ValueError, 'pin mismatch'):
                stage(source, output, record, '0' * 40)
            bad_record = Path(temp) / 'wrong.json'
            bad_record.write_text(json.dumps({'vitagl_commit': commit, 'sha256': '0' * 64}))
            with self.assertRaisesRegex(ValueError, 'SHA-256 mismatch'):
                stage(source, output, bad_record, commit)
            self.assertFalse(output.exists())


class TestDeployEntryPoint(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.repo = Path(temp.name)
        for script in ('deploy.sh', 'build.sh', 'tools/deploy.py'):
            dst = self.repo / script
            dst.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(ROOT / script, dst)
        self.card = self.repo / 'USB card'
        shell = self.card / 'app/VITASHELL'
        shell.mkdir(parents=True)
        (shell / 'eboot.bin').touch()
        (self.card / 'data').mkdir()

    def test_all_target_paths_through_deploy_script(self):
        packages = (
            ('game', 'DAVG00087', ''),
            ('shader_baker', 'DAVG00088', 'tools/graphics_probe'),
            ('graphics_probe', 'DAVG00089', 'tools/graphics_probe'),
            ('platform_probe', 'DAVG00090', 'tools/platform_probe'),
            ('blitz_probe', 'DAVG00091', 'tools/blitz_probe'),
            ('aniso_probe', 'DAVG00092', 'tools/aniso_probe'),
        )
        for target, title, subdir in packages:
            with self.subTest(target=target):
                vpk = self.repo / 'build/vita-debug' / subdir / (target + '.vpk')
                vpk.parent.mkdir(parents=True, exist_ok=True)
                with zipfile.ZipFile(vpk, 'w') as package:
                    package.writestr('dg_owner.txt', title + '\n5c88b861-bcb6-4d44-bb2e-aa50f95851a0\n')
                    package.writestr('dg_permissions.txt', 'OFF\n')
                    package.writestr('eboot.bin', target)
                    package.writestr('sce_sys/param.sfo', 'fixture')
                    if target == 'game':
                        for path in ('icon0.png', 'pic0.png', 'livearea/contents/template.xml'):
                            package.writestr('sce_sys/' + path, path)
                command = [str(self.repo / 'deploy.sh'), '--no-build', '--debug',
                           '--target', target, '--root', str(self.card)]
                first = subprocess.run(command, capture_output=True, text=True)
                self.assertEqual(first.returncode, 0, first.stderr)
                self.assertEqual((self.card / 'data' / (title + '.vpk')).read_bytes(), vpk.read_bytes())
                app = self.card / 'app' / title
                with zipfile.ZipFile(vpk) as package:
                    package.extractall(app)
                (app / 'eboot.bin').write_text('installed')
                second = subprocess.run(command, capture_output=True, text=True)
                self.assertEqual(second.returncode, 0, second.stderr)
                self.assertEqual((app / 'eboot.bin').read_text(), target)
                (app / 'dg_owner.txt').unlink()
                legacy = subprocess.run(command + ['--install'], capture_output=True, text=True)
                self.assertNotEqual(legacy.returncode, 0)
                self.assertIn('unowned installation', legacy.stderr)

    def test_blitz_probe_requires_permission_marker(self):
        vpk = self.repo / 'blitz_probe.vpk'
        with zipfile.ZipFile(vpk, 'w') as package:
            package.writestr('dg_owner.txt', 'DAVG00091\n5c88b861-bcb6-4d44-bb2e-aa50f95851a0\n')
            package.writestr('eboot.bin', 'fixture')
            package.writestr('sce_sys/param.sfo', 'fixture')
        command = [str(self.repo / 'deploy.sh'), '--no-build', '--target', 'blitz_probe',
                   '--root', str(self.card), '--vpk', str(vpk)]
        result = subprocess.run(command, capture_output=True, text=True)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn('lacks required project files', result.stderr)
        self.assertFalse((self.card / 'data' / 'DAVG00091.vpk').exists())
