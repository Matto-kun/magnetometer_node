#!/usr/bin/env python3
"""Convert one magnetometer session from binary records to CSV."""

import argparse
import csv
import struct
from pathlib import Path

MAG_MAGIC = b"MAGBIN01"
FFT_MAGIC = b"FFTBIN01"
MAG_REC = struct.Struct("<Iffff")
FFT_HDR = struct.Struct("<IfHH")


def write_mag_csv(src: Path, dst: Path) -> int:
    data = src.read_bytes()
    if not data.startswith(MAG_MAGIC):
        raise SystemExit(f"{src} is not a mag.bin file")
    offset = len(MAG_MAGIC)
    rows = 0
    with dst.open("w", newline="") as handle:
        writer = csv.writer(handle)
        writer.writerow(["t_ms", "x_uT", "y_uT", "z_uT", "rate_hz"])
        while offset + MAG_REC.size <= len(data):
            t_ms, x_ut, y_ut, z_ut, rate_hz = MAG_REC.unpack_from(data, offset)
            writer.writerow([t_ms, f"{x_ut:.4f}", f"{y_ut:.4f}", f"{z_ut:.4f}", f"{rate_hz:.4f}"])
            offset += MAG_REC.size
            rows += 1
    return rows


def write_fft_csv(src: Path, dst: Path) -> int:
    data = src.read_bytes()
    if not data.startswith(FFT_MAGIC):
        raise SystemExit(f"{src} is not an fft.bin file")
    offset = len(FFT_MAGIC)
    rows = 0
    with dst.open("w", newline="") as handle:
        writer = csv.writer(handle)
        writer.writerow(["t_ms", "bin", "freq_hz", "mx", "my", "mz", "mabs"])
        while offset + FFT_HDR.size <= len(data):
            t_ms, rate_hz, bins, _reserved = FFT_HDR.unpack_from(data, offset)
            offset += FFT_HDR.size
            axis_bytes = 4 * bins
            need = axis_bytes * 4
            if offset + need > len(data):
                break
            axes = []
            for _axis in range(4):
                axes.append(struct.unpack_from(f"<{bins}f", data, offset))
                offset += axis_bytes
            df = rate_hz / 128.0
            for bin_index in range(bins):
                writer.writerow([
                    t_ms,
                    bin_index,
                    f"{df * bin_index:.5f}",
                    f"{axes[0][bin_index]:.5f}",
                    f"{axes[1][bin_index]:.5f}",
                    f"{axes[2][bin_index]:.5f}",
                    f"{axes[3][bin_index]:.5f}",
                ])
                rows += 1
    return rows


def main() -> None:
    parser = argparse.ArgumentParser(description="Convert mag.bin and fft.bin to CSV.")
    parser.add_argument("session", type=Path, help="Session directory with mag.bin and fft.bin")
    args = parser.parse_args()
    session = args.session
    mag_rows = write_mag_csv(session / "mag.bin", session / "mag.csv")
    fft_rows = write_fft_csv(session / "fft.bin", session / "fft.csv")
    print(f"mag rows {mag_rows}")
    print(f"fft rows {fft_rows}")


if __name__ == "__main__":
    main()
