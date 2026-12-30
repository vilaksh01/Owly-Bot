# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""The programs that make the pictures of the documentation. Run them from the project's folder:

    python3 -m tools.pictures.screenshots

They need Pillow. Those that photograph a device press it over USB, with made-up content (see tools/device.py).
"""

from pathlib import Path

IMAGES = Path(__file__).resolve().parents[2] / "docs" / "images"

SANS = (
    "/System/Library/Fonts/Helvetica.ttc",
    "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
    "C:/Windows/Fonts/segoeui.ttf",
)
MONO = (
    "/System/Library/Fonts/Menlo.ttc",
    "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf",
    "C:/Windows/Fonts/consola.ttf",
)


def font(size, choices=SANS):
    """A font this computer has."""
    from PIL import ImageFont

    found = next((path for path in choices if Path(path).exists()), None)
    return ImageFont.truetype(found, size) if found else ImageFont.load_default()


def save_frames(frames, path, step, **options):
    """An animation that goes round, one picture every `step` seconds (or a list of seconds)."""
    lasts = [int(s * 1000) for s in step] if isinstance(step, list) else int(step * 1000)
    frames[0].save(path, save_all=True, append_images=frames[1:], duration=lasts, loop=0, **options)
    wrote(path)


def wrote(path):
    print("wrote", path.relative_to(IMAGES.parents[1]), f"({path.stat().st_size // 1024} KB)")
