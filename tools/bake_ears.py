"""Build the small steering table used by the 48 kHz headphone mixer.

Optional authoring step. To rebuild, install numpy and h5py, fetch the pinned
SOFA file named in content/audio/CREDITS.txt and run
    python tools/bake_ears.py PATH/TO/D1.sofa
The game only reads the cooked data. No Python audio packages at runtime.
"""

import argparse
import hashlib
from pathlib import Path
import struct

import h5py
import numpy as np

HASH = "e6c72a84dd947b5ef75438ab96a9c2a32ed10f033472b9c4c11a49aff00a8a31"
AZIMUTH = np.arange(0, 181, 5)
ELEVATION = np.arange(-90, 91, 15)
N = 512
TAPS = 48


def read(path):
    if hashlib.sha256(path.read_bytes()).hexdigest() != HASH:
        raise ValueError("Expected SADIE II D1_48K_24bit_256tap_FIR_SOFA.sofa (see audio credits).")
    with h5py.File(path, "r") as f:
        ir, polar = f["Data.IR"][:], f["SourcePosition"][:]
        if f["Data.SamplingRate"][0] != 48000 or np.any(f["Data.Delay"][:]):
            raise ValueError("Unexpected measurement rate or external time offset.")
        if f["ReceiverPosition"][0, 1, 0] <= 0:
            raise ValueError("First receiver must be the left ear.")
    # SOFA azimuth increases to the left. Mirror measurements before
    # combining to avoid embedding a preference for one starting side.
    grid = np.zeros((len(ELEVATION), len(AZIMUTH), 2, 2, 256))
    for i, el in enumerate(ELEVATION):
        row = np.flatnonzero(polar[:, 1] == el)
        for j, az in enumerate(AZIMUTH):
            az = 0 if abs(el) == 90 else az
            for k, angle in enumerate((az, (-az) % 360)):
                indices = row[polar[row, 0] == angle]
                if not len(indices):
                    raise ValueError(f"Missing {el} / {angle} degrees")
                ears = ir[indices[0]]
                grid[i, j, k] = ears if k == 0 else ears[::-1]
    return np.fft.rfft(grid, N)


def time_difference(spectra):
    # Least-squares delay through the low band in samples. Fit the phase
    # difference of the two ears, so the measurement's common lag cancels.
    frequency = np.arange(2, 18) * (2.0 * np.pi / N)
    cross = spectra[..., 0, :] * np.conj(spectra[..., 1, :])
    phase = np.unwrap(np.angle(cross[..., :18]), axis=-1)[..., 2:]
    return np.sum(phase * frequency, axis=-1) / np.sum(frequency ** 2)


def minimum_phase(log_response):
    cepstrum = np.fft.irfft(log_response, N)
    cepstrum[..., 1:N//2] *= 2
    cepstrum[..., N//2+1:] = 0
    impulse = np.fft.irfft(np.exp(np.fft.rfft(cepstrum)), N)[..., :TAPS].copy()
    impulse[..., -12:] *= np.hanning(24)[12:]
    return impulse


def bake(path):
    spectrum = read(path)
    magnitude = np.maximum(1.e-5, np.abs(spectrum))
    # Diffuse-field equalisation. Count the centre and rear only once
    # and weight each ring by the area of the sphere it represents.
    weights = np.cos(np.radians(ELEVATION))[:, None] * np.ones(len(AZIMUTH))
    weights[:, [0, -1]] *= 0.5
    power = np.mean(magnitude**2, axis=(2, 3))
    reference = np.sqrt(np.average(power, weights=weights, axis=(0, 1)))
    response = np.mean(np.log(magnitude), axis=2) - np.log(reference)
    # Preserve low-frequency arrival cues and pinna notches without
    # amplifying noise at either end of the microphone's useful band.
    hz = np.fft.rfftfreq(N, 1 / 48000)
    band = np.clip(hz/205, 0, 1) * np.clip((21600-hz)/5100, 0, 1)
    response = np.clip(response, -2.44, 1.02) * band * .911
    ir = minimum_phase(response)
    # The causal filters already have some relative delay. Only store the
    # difference from the measured delay. Zero azimuth and the poles are
    # exactly centred after mirroring.
    measured = time_difference(spectrum).mean(axis=2)
    delay = np.maximum(0, measured - time_difference(np.fft.rfft(ir, N)))
    delay[:, [0, -1]] = 0
    delay[[0, -1], :] = 0
    table = np.concatenate((delay[..., None], ir.reshape(*delay.shape, -1)), axis=-1)
    if not np.all(np.isfinite(table)) or delay.max() > 44 or np.abs(ir).max() > 4:
        raise ValueError("Invalid measured response or delay")
    header = struct.pack("<4s4I", b"UWE1", 48000, len(ELEVATION), len(AZIMUTH), TAPS)
    return header + table.astype("<f4").tobytes()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    default = Path(__file__).resolve().parents[1] / "content/audio/ears.bin"
    parser.add_argument("--output", type=Path, default=default)
    args = parser.parse_args()
    blob = bake(args.source)
    args.output.write_bytes(blob)
    print(f"{args.output}  {len(blob)} bytes  {hashlib.sha256(blob).hexdigest()}")
