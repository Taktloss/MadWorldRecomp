import pathlib
import sys
import tempfile
import unittest

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).parent.parent))
from make_hd_textures import convert, enlarge, is_sheet, mip_chain, read_dds, write_dds


def edge():
    image = np.full((16, 16, 4), 255, np.uint8)
    image[:, :7, :3] = 0
    image[:, 7, :3] = 128  # weiche Kante, wie nach der Kompression
    return image


class HdTextures(unittest.TestCase):
    def test_hard_edge_gets_narrow(self):
        row = enlarge(edge(), 4)[32, 8:56, 0]
        self.assertEqual((row[0], row[-1]), (0, 255))
        self.assertLessEqual(np.count_nonzero((row > 20) & (row < 235)), 5)  # einfach vergrößert wären es 7 oder mehr
        self.assertGreaterEqual(np.diff(row.astype(int)).min(), -2)  # höchstens unsichtbares Nachschwingen

    def test_gradient_stays_soft(self):
        ramp = np.repeat(np.arange(64, dtype=np.uint8)[None, :, None] * 4, 64, 0).repeat(4, 2)
        row = enlarge(ramp, 2)[64, 16:-16, 0].astype(int)
        self.assertLessEqual(np.abs(np.diff(row)).max(), 4)

    def test_flat_and_alpha_stay(self):
        flat = np.full((8, 8, 4), (10, 200, 30, 90), np.uint8)
        self.assertTrue(np.all(enlarge(flat, 4) == (10, 200, 30, 90)))

    def test_file(self):
        with tempfile.TemporaryDirectory() as folder:
            a, b = folder + "/tex1_16x16_0_14.dds", folder + "/b.dds"
            write_dds(a, [edge()])
            self.assertTrue(np.array_equal(read_dds(a), edge()))
            self.assertEqual(convert((a, b, 4, 2048)), 128 + sum(4 * n * n for n in (64, 32, 16, 8, 4, 2, 1)))
            self.assertEqual([m.shape[0] for m in mip_chain(edge())], [16, 8, 4, 2, 1])

    def test_sheets_get_the_full_factor(self):
        sheet = np.zeros((1024, 1024, 4), np.uint8)
        sheet[:, :512] = 255
        self.assertTrue(is_sheet(sheet))
        self.assertFalse(is_sheet(np.full((1024, 1024, 4), 255, np.uint8)))
        with tempfile.TemporaryDirectory() as folder:
            for image, size in ((sheet, 4096), (np.full((1024, 1024, 4), 255, np.uint8), 2048)):
                write_dds(folder + "/a.dds", [image])
                convert((folder + "/a.dds", folder + "/b.dds", 4, 2048))
                with open(folder + "/b.dds", "rb") as file:
                    self.assertEqual(int.from_bytes(file.read(16)[12:], "little"), size)


if __name__ == "__main__":
    unittest.main()
