import sys
from pathlib import Path
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
import asset_inventory as inv


class TestAssetInventory(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory(); self.addCleanup(self.temp.cleanup)
        self.game = Path(self.temp.name)
        for rel in ('GFX/map.x', 'GFX/brick.jpg', 'GFX/Font.TTF', 'GFX/unused.png',
                    'SFX/step1.ogg', 'SFX/step2.ogg'):
            p = self.game / rel; p.parent.mkdir(parents=True, exist_ok=True); p.write_bytes(b'')
        (self.game / 'GFX/map.x').write_text('xof 0302txt 0064\nTextureFilename{\n"brick.jpg";\n}\n')
        (self.game / 'source').mkdir()
        (self.game / 'source/game.bb').write_bytes(
            b'm = LoadMesh("GFX\\map.x")\r\n'
            b'f = LoadFont("GFX\\font.ttf", 12) ; case differs from the file\r\n'
            b';t = LoadTexture("GFX\\commented.jpg")\r\n'
            b'For i = 0 To 1 : s(i) = LoadSound("SFX\\step"+(i+1)+".ogg") : Next\r\n'
            b'x = LoadSound("SFX\\gone.ogg")\r\n')

    def test_analyse(self):
        r = inv.analyse(self.game)
        by_path = {x['path']: x for x in r['references']}
        self.assertNotIn('GFX/commented.jpg', by_path)
        self.assertEqual(by_path['GFX/map.x']['status'], 'ok')
        self.assertEqual(by_path['GFX/font.ttf']['status'], 'case-mismatch')
        self.assertEqual(by_path['SFX/step*.ogg']['matches'], ['SFX/step1.ogg', 'SFX/step2.ogg'])
        self.assertEqual(by_path['SFX/step*.ogg']['loader'], 'LoadSound')
        self.assertEqual(by_path['SFX/gone.ogg']['status'], 'missing')
        self.assertEqual([m['match'] for m in r['model_textures']], ['GFX/brick.jpg'])
        self.assertEqual(r['unreferenced'], ['GFX/unused.png'])

    def test_comment_inside_string_is_kept(self):
        self.assertEqual(inv.strip_comment('a = "x;y" ; note'), 'a = "x;y" ')


if __name__ == '__main__':
    unittest.main()
