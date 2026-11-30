#!/usr/bin/env python3
"""Plot the intervals between consecutive DNG captures."""

import argparse
from datetime import datetime
from pathlib import Path

import holoviews as hv
import hvplot.pandas  # Registers the .hvplot accessor on pandas objects.
import pandas as pd
import exifmodern


# Prefer the original capture time, then fall back to digitized time.
TIME_TAGS = (
    ("DateTimeOriginal", "SubSecTimeOriginal"),
    ("CreateDate", "SubSecTimeDigitized"),
    ("DateTimeDigitized", "SubSecTimeDigitized"),
)


def parse_capture_time(value, subsecond=None):
    """Parse an EXIF timestamp and, if available, apply its subsecond field."""
    if value is None:
        return None

    if isinstance(value, bytes):
        value = value.decode(errors="replace")

    if isinstance(value, datetime):
        capture_time = value
    else:
        text = str(value).strip()
        capture_time = None

        print(text)
        for fmt in (
            "%Y:%m:%d %H:%M:%S",
            "%Y:%m:%d %H:%M:%S.%f",
            "%Y-%m-%dT%H:%M:%S",
            "%Y-%m-%dT%H:%M:%S.%f",
        ):
            try:
                capture_time = datetime.strptime(text, fmt)
                break
            except ValueError:
                continue

        if capture_time is None:
            return None

    if subsecond is not None:
        if isinstance(subsecond, bytes):
            subsecond = subsecond.decode(errors="replace")

        digits = "".join(ch for ch in str(subsecond).strip() if ch.isdigit())
        if digits:
            # datetime supports microsecond precision (six digits).
            microsecond = int((digits + "000000")[:6])
            capture_time = capture_time.replace(microsecond=microsecond)

    return capture_time


def read_capture_time(path):
    image = exifmodern.open_file(path)

    for time_tag, subsecond_tag in TIME_TAGS:
        capture_time = parse_capture_time(
            image.value(time_tag),
            image.value(subsecond_tag),
        )
        if capture_time is not None:
            return capture_time

    return None


def main():
    parser = argparse.ArgumentParser(
        description="Plot delays between consecutive DNG captures."
    )
    parser.add_argument("folder", type=Path, help="Folder containing DNG files")
    parser.add_argument(
        "-o",
        "--output",
        type=Path,
        default=Path("capture_delays.html"),
        help="Output interactive HTML plot (default: capture_delays.html)",
    )
    parser.add_argument(
        "--bins", type=int, default=30, help="Number of histogram bins"
    )
    parser.add_argument(
        "--recursive", action="store_true", help="Search subfolders too"
    )
    args = parser.parse_args()

    if not args.folder.is_dir():
        parser.error(f"Not a folder: {args.folder}")

    files = args.folder.rglob("*") if args.recursive else args.folder.iterdir()
    dng_files = sorted(
        path for path in files
        if path.is_file() and path.suffix.lower() == ".jpg"
    )

    captures = []
    for path in dng_files:
        try:
            capture_time = read_capture_time(path)
        except Exception as exc:
            print(f"Warning: could not read {path}: {exc}")
            continue

        if capture_time is None:
            print(f"Warning: no usable capture-time EXIF tag in {path}")
        else:
            captures.append((capture_time, path))

    captures.sort(key=lambda item: item[0])

    if len(captures) < 2:
        parser.error("Need at least two DNG files with readable capture times.")

    delays = [
        (captures[i][0] - captures[i - 1][0]).total_seconds()
        for i in range(1, len(captures))
    ]
    delay_df = pd.DataFrame({"delay_seconds": delays})

    plot = delay_df.hvplot.hist(
        y="delay_seconds",
        bins=args.bins,
        title="Delays Between Consecutive Captures",
        xlabel="Delay (seconds)",
        ylabel="Number of intervals",
        width=850,
        height=500,
        logy=True
    )

    args.output.parent.mkdir(parents=True, exist_ok=True)
    hv.save(plot, str(args.output), fmt="html", backend="bokeh")

    print(f"Read {len(captures)} captures; calculated {len(delays)} delays.")
    print(f"Plot saved to {args.output}")


if __name__ == "__main__":
    main()
