"""Prepare photos for the Memento e-paper frame.

Each source photo is turned upright (EXIF), center-cropped to 600x448, dithered to the seven
panel colors and saved as a 24-bit BMP that the frame shows as is. The frame never converts
photos itself, so every file on the card must be prepared here.

The output goes to a new directory laid out like the SD card:

    OUTPUT/memento/images/<id>.bmp
    OUTPUT/memento/thumbs/<id>.jpg

Copy the images/ and thumbs/ folders to /memento/ on the card while the frame is off. The
thumbnails are only for the portal's photo list; the frame works without them. The id of each photo is
its file name, lowercased, with everything except a-z and 0-9 removed (IMG_1234.jpg -> img1234).

Examples:

    python prepare_images.py ~/Pictures/*.jpg --output ~/memento-card
    python prepare_images.py --fixture --numbered 16 --output /tmp/test-card
"""

import argparse
import re
import shutil
import sys
from functools import partial
from pathlib import Path

from PIL import Image, ImageOps, UnidentifiedImageError

from fixtures import FIXTURE_ID, make_fixture, numbered_ids
from panel import BLACK, PALETTE, SIZE

# Collection limits, matching the firmware.
MAX_IMAGES = 1000
MAX_ID_LENGTH = 16
ID_PATTERN = re.compile(rf"[a-z0-9]{{1,{MAX_ID_LENGTH}}}", re.ASCII)

# Portal thumbnails, matching the page (web/convert.js): half the panel on each axis.
THUMBNAIL_SIZE = (SIZE[0] // 2, SIZE[1] // 2)
THUMBNAIL_QUALITY = 75
# The device rejects larger uploads (max_thumbnail_size in thumbnail.hpp).
THUMBNAIL_MAX_BYTES = 32 * 1024
# Portal previews, matching the page: the display image pixel for pixel as a palette PNG. The
# device rejects larger ones (max_preview_size in thumbnail.hpp).
PREVIEW_MAX_BYTES = 128 * 1024


# --- Photo conversion ------------------------------------------------------------------------


def palette_image() -> Image.Image:
    """Return a palette image holding only the panel colors, for Image.quantize."""
    palette = Image.new("P", (1, 1))
    # Pillow palettes have 256 entries; the unused ones repeat black so they are never chosen.
    colors = list(PALETTE) + [BLACK] * (256 - len(PALETTE))
    palette.putpalette([channel for color in colors for channel in color])
    return palette


def convert_image(source: Path) -> Image.Image:
    """Return the source photo upright, cropped to SIZE and dithered to PALETTE."""
    with Image.open(source) as image:
        if getattr(image, "n_frames", 1) != 1:
            raise ValueError(f"Animated/multi-frame source is unsupported: {source}")
        upright = ImageOps.exif_transpose(image).convert("RGB")
        fitted = ImageOps.fit(upright, SIZE, method=Image.Resampling.LANCZOS)
    dithered = fitted.quantize(palette=palette_image(), dither=Image.Dither.FLOYDSTEINBERG)
    return dithered.convert("RGB")


def make_thumbnail(image: Image.Image) -> Image.Image:
    """Return the dithered display image halved for the portal's photo list.

    A box filter averages each 2 x 2 block like the page's averageHalf, so the dither becomes the
    colour it shows from a distance.
    """
    return image.resize(THUMBNAIL_SIZE, Image.Resampling.BOX)


def make_preview(image: Image.Image) -> Image.Image:
    """Return the display image as palette indices, saved as the portal's photo-sheet preview."""
    return image.quantize(palette=palette_image(), dither=Image.Dither.NONE)


def image_id_from_path(source: Path) -> str:
    """Return the photo id for a source file: its stem lowercased, keeping only a-z and 0-9."""
    return re.sub(r"[^a-z0-9]", "", source.stem.lower())


# --- Collection ------------------------------------------------------------------------------


def prepare_collection(
    sources: list[Path], output: Path, *, fixture: bool = False, numbered: int = 0
) -> list[str]:
    """Write every source, plus optional fixtures, as display BMPs with a thumbnail each to a new
    `output` directory.

    All ids are checked before anything is written. `output` must not exist yet, so originals
    or a copied SD card are never overwritten; on any failure it is removed again. Returns the
    sorted ids.
    """
    makers = {
        image_id: partial(make_fixture, text) for image_id, text in numbered_ids(numbered).items()
    }
    if fixture:
        makers[FIXTURE_ID] = make_fixture
    for source in (Path(source) for source in sources):
        image_id = image_id_from_path(source)
        if not ID_PATTERN.fullmatch(image_id):
            raise ValueError(f"Invalid image ID from filename: {source.name}")
        if image_id in makers:
            raise ValueError(f"Duplicate image ID: {image_id}")
        if not source.is_file():
            raise ValueError(f"Source is not a file: {source}")
        makers[image_id] = partial(convert_image, source)
    ids = sorted(makers)
    if not ids or len(ids) > MAX_IMAGES:
        raise ValueError(f"Collection must contain 1..{MAX_IMAGES} images")

    output = Path(output)
    output.mkdir(parents=True, exist_ok=False)
    images = output / "memento" / "images"
    images.mkdir(parents=True)
    thumbs = output / "memento" / "thumbs"
    thumbs.mkdir()
    try:
        for image_id in ids:
            image = makers[image_id]()
            image.save(images / f"{image_id}.bmp", format="BMP")
            make_thumbnail(image).save(
                thumbs / f"{image_id}.jpg", format="JPEG", quality=THUMBNAIL_QUALITY
            )
            make_preview(image).save(thumbs / f"{image_id}.png", format="PNG", optimize=True)
    except BaseException:
        # The output directory was created above, so removing it only discards partial output.
        shutil.rmtree(output)
        raise
    return ids


# --- Command line ----------------------------------------------------------------------------


def non_negative_int(text: str) -> int:
    value = int(text)
    if value < 0:
        raise argparse.ArgumentTypeError("must be 0 or more")
    return value


def main() -> int:
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument("sources", nargs="*", type=Path, help="photos to prepare (JPEG, PNG, ...)")
    parser.add_argument(
        "--output", required=True, type=Path, help="new directory to write to (must not exist)"
    )
    parser.add_argument(
        "--fixture", action="store_true", help="add a seven-color test image named 'fixture'"
    )
    parser.add_argument(
        "--numbered",
        type=non_negative_int,
        default=0,
        metavar="N",
        help="add N numbered test images img000..img<N-1>",
    )
    args = parser.parse_args()
    try:
        ids = prepare_collection(
            args.sources, args.output, fixture=args.fixture, numbered=args.numbered
        )
    except (OSError, ValueError, UnidentifiedImageError) as error:
        parser.exit(1, f"Preparation failed: {error}\n")
    print(f"Prepared {len(ids)} images in {args.output / 'memento'}")
    print("Photos were center-cropped to 600x448; look at the BMPs before copying them.")
    print("Copy images/ and thumbs/ to /memento/ on the SD card while the frame is off.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
