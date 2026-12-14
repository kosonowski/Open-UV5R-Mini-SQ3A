#!/usr/bin/env python3
"""Experimental YSF metadata decoder for 24 kHz mono PCM discriminator audio (WAV)."""
import argparse
from array import array
from binascii import crc_hqx
from dataclasses import dataclass
from functools import cache
from pathlib import Path
import sys
import wave

RATE = 24_000
SPS = 5
FRAME_SYMBOLS = 480
SYNC = 0xD471C9634D
LEVELS = (1, 3, -1, -3)
SYNC_LEVELS = tuple(LEVELS[(SYNC >> shift) & 3] for shift in range(38, -1, -2))
SYNC_MEAN = sum(SYNC_LEVELS) / len(SYNC_LEVELS)
SYNC_CENTRED = tuple(x - SYNC_MEAN for x in SYNC_LEVELS)
SYNC_POWER = sum(x * x for x in SYNC_CENTRED)
FRAME_TYPES = ("header", "communication", "terminator", "test")
DATA_TYPES = ("V/D 1", "data full rate", "V/D 2", "voice full rate")


@dataclass(frozen=True)
class Fich:
    frame_type: str
    data_type: str
    frame_number: int
    frame_total: int


def dibits(data):
    return tuple((byte >> shift) & 3 for byte in data for shift in (6, 4, 2, 0))


@cache
def trellis():
    rows = []
    for state in range(16):
        branches = []
        for bit in (0, 1):
            shift = state << 1 | bit
            symbol = ((shift & 0x19).bit_count() & 1) << 1 | ((shift & 0x17).bit_count() & 1)
            branches.append((shift & 15, symbol))
        rows.append(branches)
    return rows


def convolution_decode(symbols):
    costs = [0] + [10_000] * 15
    steps = []
    for symbol in symbols:
        next_costs = [10_000] * 16
        previous = bytearray(16)
        for state, branches in enumerate(trellis()):
            for dest, expected in branches:
                cost = costs[state] + (symbol ^ expected).bit_count()
                if cost < next_costs[dest]:
                    previous[dest] = state
                    next_costs[dest] = cost
        costs = next_costs
        steps.append(previous)

    state = 0                         # termination has four zero bits
    decoded = []
    for previous in reversed(steps):
        decoded.append(state & 1)
        state = previous[state]
    return decoded[::-1]


def golay_encode(word):
    shifted = word << 11
    remainder = shifted
    for bit in range(22, 10, -1):
        if remainder & (1 << bit):
            remainder ^= 0xC75 << (bit - 11)
    code = shifted | remainder
    return code << 1 | (code.bit_count() & 1)


@cache
def golay_words():
    return tuple(golay_encode(word) for word in range(4096))


def decode_fich(symbols):
    """Decode 100 on-air dibits. Return metadata only after a valid CRC."""
    if len(symbols) != 100 or any(symbol not in (0, 1, 2, 3) for symbol in symbols):
        return None
    ordered = [symbols[column * 20 + row] for row in range(20) for column in range(5)]
    bits = convolution_decode(ordered)
    value = 0
    for start in range(0, 96, 24):
        code = 0
        for bit in bits[start:start + 24]:
            code = code << 1 | bit
        for word, reference in enumerate(golay_words()):
            if (code ^ reference).bit_count() <= 3:
                value = value << 12 | word
                break
        else:
            return None
    fields = (value >> 16).to_bytes(4, 'big')
    if (crc_hqx(fields, 0) ^ 0xFFFF) != (value & 0xFFFF):
        return None
    return Fich(FRAME_TYPES[fields[0] >> 6], DATA_TYPES[fields[2] & 3],
                fields[1] >> 3 & 7, fields[1] & 7)


def slice_dibit(x):
    if x < 0:
        return 3 if x < -2 else 2
    return 1 if x > 2 else 0


def decode_pcm(samples):
    """Yield (sample index, inverted polarity, FICH) from discriminator PCM."""
    start = 0
    while start + SPS * 119 < len(samples):
        sync = samples[start:start + SPS * 20:SPS]
        mean = sum(sync) / 20
        power = sum((x - mean) ** 2 for x in sync)
        dot = sum(x * level for x, level in zip(sync, SYNC_CENTRED))
        if power and dot * dot >= 0.88 * power * SYNC_POWER:
            gain = dot / SYNC_POWER
            centre = mean - gain * SYNC_MEAN
            region = samples[start + SPS * 20:start + SPS * 120:SPS]
            fich = decode_fich([slice_dibit((x - centre) / gain) for x in region])
            if fich is not None:
                yield start, gain < 0, fich
                start += FRAME_SYMBOLS * SPS - (SPS - 1)
                continue
        start += 1


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('wav', type=Path)
    args = parser.parse_args()
    try:
        with wave.open(str(args.wav), 'rb') as wav:
            if (wav.getframerate(), wav.getnchannels(), wav.getsampwidth()) != (RATE, 1, 2):
                parser.error('expected 24000 Hz, mono, signed 16-bit PCM')
            samples = array('h', wav.readframes(wav.getnframes()))
    except (OSError, EOFError, wave.Error) as exc:
        parser.error(str(exc))
    if sys.byteorder != 'little':
        samples.byteswap()
    count = 0
    for index, inverted, fich in decode_pcm(samples):
        count += 1
        print(f'{index / RATE:.4f} s  {fich.frame_type}  {fich.data_type}  '
              f'FN={fich.frame_number} FT={fich.frame_total}  polarity={"-" if inverted else "+"}')
    print(f'Valid YSF FICH frames: {count}')


if __name__ == '__main__':
    main()
