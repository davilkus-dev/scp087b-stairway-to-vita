import sys
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch
import zipfile
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
import deploy

class TestDeploy(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory(); self.addCleanup(self.temp.cleanup)
        self.root=Path(self.temp.name); self.drive=self.root/'drive'; self.drive.mkdir()
        (self.drive/'data').mkdir(); shell=self.drive/'app/VITASHELL'; shell.mkdir(parents=True); (shell/'eboot.bin').write_bytes(b'shell')
        self.app=self.drive/'app/DAVG90001'; self.vpk=self.root/'game.vpk'
        self.owner=b'DAVG90001\nc893cb4b-30cc-47ac-bc36-4483b07deaf9\n'
        self.data={'eboot.bin':b'new', 'sce_sys/param.sfo':b'sfo', 'sce_sys/icon0.png':b'icon', 'sce_sys/pic0.png':b'pic', 'sce_sys/livearea/contents/template.xml':b'xml', 'dg_owner.txt':self.owner,'assets/new.dat':b'new asset'}
        self.patch=patch.object(deploy,'sync_disk'); self.patch.start(); self.addCleanup(self.patch.stop)
    def package(self):
        with zipfile.ZipFile(self.vpk,'w') as z:
            for k,v in self.data.items():z.writestr(k,v)
    def install(self):
        self.app.mkdir(); deploy.extract_package(self.vpk,self.app)
        (self.app/'eboot.bin').write_bytes(b'old'); (self.app/'assets/obsolete.dat').write_bytes(b'old asset')
        p=self.app/'sce_sys/package/work.bin'; p.parent.mkdir();p.write_bytes(b'installer')
    def test_first_install(self):
        self.package(); self.assertEqual(deploy.deploy(self.vpk,self.drive),'install'); self.assertEqual((self.drive/'data/DAVG90001.vpk').read_bytes(),self.vpk.read_bytes()); self.assertFalse(self.app.exists())
    def test_full_update(self):
        self.package(); self.install(); self.assertEqual(deploy.deploy(self.vpk,self.drive),'update'); self.assertEqual((self.app/'eboot.bin').read_bytes(),b'new'); self.assertFalse((self.app/'assets/obsolete.dat').exists()); self.assertEqual((self.app/'sce_sys/package/work.bin').read_bytes(),b'installer'); self.assertFalse((self.drive/'data/DAVG90001-deploy').exists())
    def test_collision(self):
        self.package(); self.install(); (self.app/'dg_owner.txt').unlink()
        with self.assertRaises(deploy.DeployError): deploy.deploy(self.vpk,self.drive)
        self.assertEqual((self.app/'eboot.bin').read_bytes(),b'old')
    def test_metadata_change(self):
        self.package(); self.install(); self.data['sce_sys/icon0.png']=b'changed'; self.package(); self.assertEqual(deploy.deploy(self.vpk,self.drive),'install'); self.assertEqual((self.app/'eboot.bin').read_bytes(),b'old')
    def test_permissions_removed_requires_installer(self):
        self.data['dg_permissions.txt'] = b'OFF'
        self.package()
        self.install()
        del self.data['dg_permissions.txt']
        self.package()
        self.assertEqual(deploy.deploy(self.vpk, self.drive), 'install')
        self.assertTrue((self.app/'dg_permissions.txt').exists())

    def test_staging_preserves_another_upload(self):
        self.package()
        pending = self.drive/'data/DAVG90001.vpk.tmp'
        pending.write_bytes(b'in progress')
        with self.assertRaises(deploy.DeployError):
            deploy.deploy(self.vpk, self.drive)
        self.assertEqual(pending.read_bytes(), b'in progress')

    def test_rollback(self):
        self.package(); self.install(); original=Path.rename
        def fail_new(path,target):
            if path.name=='new': raise OSError('simulated swap failure')
            return original(path,target)
        with patch.object(Path,'rename',fail_new):
            with self.assertRaises(OSError): deploy.deploy(self.vpk,self.drive)
        self.assertEqual((self.app/'eboot.bin').read_bytes(),b'old');self.assertFalse((self.drive/'data/DAVG90001-deploy').exists())
    def test_missing_usb(self):
        self.package()
        with self.assertRaises(deploy.DeployError): deploy.deploy(self.vpk,self.root)
    def test_traversal(self):
        self.data['../outside']=b'bad';self.package()
        with self.assertRaises(deploy.DeployError): deploy.deploy(self.vpk,self.drive)
    def test_interrupted(self):
        self.package(); (self.drive/'data/DAVG90001-deploy').mkdir()
        with self.assertRaises(deploy.DeployError): deploy.deploy(self.vpk,self.drive)
if __name__=='__main__': unittest.main()
