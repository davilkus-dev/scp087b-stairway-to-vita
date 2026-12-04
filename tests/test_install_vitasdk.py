import io
import sys
import tarfile
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools' / 'ci'))
import install_vitasdk as iv


def layer(path, entries):
    """entries: (name, data) for files, (name, None) for directories, (name, '->target') for hard links."""
    with tarfile.open(path, 'w') as t:
        for name, data in entries:
            info = tarfile.TarInfo(name)
            if data is None:
                info.type = tarfile.DIRTYPE
                t.addfile(info)
            elif isinstance(data, str):
                info.type = tarfile.LNKTYPE
                info.linkname = data[2:]
                t.addfile(info)
            else:
                info.size = len(data)
                t.addfile(info, io.BytesIO(data))


class TestApplyLayer(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name)
        self.dest = self.root / 'sdk'
        self.dest.mkdir()
        self.n = 0

    def apply(self, entries):
        self.n += 1
        p = self.root / f'l{self.n}.tar'
        layer(p, entries)
        iv.apply_layer(p, self.dest)

    def test_only_sdk_prefix_is_extracted(self):
        self.apply([('etc/passwd', b'x'), ('usr/local/vitasdk/bin/gcc', b'gcc'), ('./usr/local/vitasdk/share/a', b'a')])
        self.assertEqual((self.dest / 'bin/gcc').read_bytes(), b'gcc')
        self.assertEqual((self.dest / 'share/a').read_bytes(), b'a')
        self.assertFalse((self.dest / 'etc').exists())

    def test_whiteout_and_opaque_directory(self):
        self.apply([('usr/local/vitasdk/lib/old.a', b'1'), ('usr/local/vitasdk/lib/keep.a', b'2'),
                    ('usr/local/vitasdk/inc/x.h', b'3')])
        self.apply([('usr/local/vitasdk/lib/.wh.old.a', b''), ('usr/local/vitasdk/inc/.wh..wh..opq', b''),
                    ('usr/local/vitasdk/inc/y.h', b'4')])
        self.assertFalse((self.dest / 'lib/old.a').exists())
        self.assertTrue((self.dest / 'lib/keep.a').exists())
        self.assertFalse((self.dest / 'inc/x.h').exists())
        self.assertEqual((self.dest / 'inc/y.h').read_bytes(), b'4')

    def test_hard_link_inside_sdk(self):
        self.apply([('usr/local/vitasdk/bin/a', b'tool'), ('usr/local/vitasdk/bin/b', '->usr/local/vitasdk/bin/a')])
        self.assertEqual((self.dest / 'bin/b').read_bytes(), b'tool')

    def test_unsafe_paths_rejected(self):
        with self.assertRaises(iv.InstallError):
            self.apply([('usr/local/vitasdk/../../etc/x', b'x')])
        with self.assertRaises(iv.InstallError):
            self.apply([('usr/local/vitasdk/bin/l', '->etc/passwd')])


if __name__ == '__main__':
    unittest.main()
