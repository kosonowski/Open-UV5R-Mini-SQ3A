#!/usr/bin/env python3
"""FICH decoder tests with reference encoder output and synthetic discriminator PCM."""
from binascii import crc_hqx
from pathlib import Path
import random
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from ysf_rx import Fich, LEVELS, SPS, SYNC, decode_fich, decode_pcm, dibits, golay_encode

# Independent MMDVMHost FICH encoder output, recorded by GopherTrunk (airframe_test.go, 0c6f9b1).
VECTORS = (
    ('0037b4ad9d002d9f9071003fe1e3ac0025d16449000b81cc5f', Fich('header', 'V/D 2', 0, 7)),
    ('3127cca4bacfbe90326f4b9d70efea4fd5207d0684c823065b', Fich('communication', 'V/D 2', 3, 7)),
    ('c397b4716241cd9ca0ea4c0fe395858a65d1e502c3cb8161af', Fich('terminator', 'V/D 2', 0, 7)),
    ('3d0ff81103c5dc8c9b524857becc50418657352d83189b987b', Fich('communication', 'V/D 1', 5, 6)),
    ('30d604e125c3ac2fd73441e33208254cd2a384df8a0d823064', Fich('communication', 'voice full rate', 1, 7)),
)


def synthetic_pcm(symbols, rng, polarity=1):
    leading = [600] * 17
    return leading + [600 + 350 * LEVELS[s] * polarity + rng.randint(-80, 80)
                      for s in symbols for _ in range(SPS)]


def encoded_bad_crc():
    fields = bytes.fromhex('401f0200')
    encoded = (int.from_bytes(fields, 'big') << 16) | (crc_hqx(fields, 0) ^ 0xFFFE)
    code = 0
    for offset in (36, 24, 12, 0):
        code = code << 24 | golay_encode(encoded >> offset & 0xFFF)
    pairs = []
    reg = 0
    for offset in range(99, -1, -1):
        reg = (reg << 1 | (code << 4 >> offset & 1)) & 31
        pairs.append(((reg & 0x19).bit_count() & 1) * 2 + ((reg & 0x17).bit_count() & 1))
    return [pairs[row * 5 + col] for col in range(5) for row in range(20)]


class YsfHost(unittest.TestCase):
    def test_reference_fich(self):
        for vector, expected in VECTORS:
            with self.subTest(expected=expected):
                self.assertEqual(decode_fich(dibits(bytes.fromhex(vector))), expected)

    def test_correction(self):
        symbols = list(dibits(bytes.fromhex(VECTORS[1][0])))
        for i in (0, 31, 72):
            symbols[i] ^= 3
        self.assertEqual(decode_fich(symbols), VECTORS[1][1])

    def test_sync_and_both_polarities(self):
        rng = random.Random(901)
        for polarity in (1, -1):
            for delay in range(SPS):
                symbols = dibits(SYNC.to_bytes(5, 'big') + bytes.fromhex(VECTORS[1][0])) + (0,) * 360
                frame = synthetic_pcm(symbols, rng, polarity)
                decoded = list(decode_pcm([600] * delay + frame + frame))
                self.assertEqual([(inv, f) for _, inv, f in decoded], [(polarity < 0, VECTORS[1][1])] * 2)

    def test_invalid_crc_and_foreign_sync(self):
        rng = random.Random(902)
        bad = encoded_bad_crc()
        self.assertIsNone(decode_fich(bad))
        self.assertEqual(list(decode_pcm(synthetic_pcm(list(dibits(SYNC.to_bytes(5, 'big'))) + bad + [0] * 360, rng))), [])
        self.assertEqual(list(decode_pcm([rng.randrange(-1800, 1800) for _ in range(10000)])), [])
        for pattern in ('dff57d75df5d', '5575f5ff77ff'):  # DMR data sync and P25 frame sync
            symbols = dibits(bytes.fromhex(pattern)) + tuple(rng.randrange(4) for _ in range(456))
            self.assertEqual(list(decode_pcm(synthetic_pcm(symbols, rng))), [])


if __name__ == '__main__':
    unittest.main(verbosity=2)
