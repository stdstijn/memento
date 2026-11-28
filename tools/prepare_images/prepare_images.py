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
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont, ImageOps, UnidentifiedImageError

# Display contract: the frame accepts only this size and these exact colors.
SIZE = (600, 448)
PALETTE = (
    (0, 0, 0),
    (255, 255, 255),
    (0, 255, 0),
    (0, 0, 255),
    (255, 0, 0),
    (255, 255, 0),
    (255, 128, 0),
)
COLOR_NAMES = ("BLACK", "WHITE", "GREEN", "BLUE", "RED", "YELLOW", "ORANGE")
BLACK, WHITE = PALETTE[0], PALETTE[1]

# Collection limits, matching the firmware.
MAX_IMAGES = 1000
MAX_ID_LENGTH = 16
ID_PATTERN = re.compile(rf"[a-z0-9]{{1,{MAX_ID_LENGTH}}}", re.ASCII)
FIXTURE_ID = "fixture"

# Portal thumbnails, matching the page (web/convert.js): half the panel on each axis.
THUMBNAIL_SIZE = (SIZE[0] // 2, SIZE[1] // 2)
THUMBNAIL_QUALITY = 75
# The device rejects larger uploads (max_thumbnail_size in thumbnail.hpp).
THUMBNAIL_MAX_BYTES = 32 * 1024
# Portal previews, matching the page: the display image pixel for pixel as a palette PNG. The
# device rejects larger ones (max_preview_size in thumbnail.hpp).
PREVIEW_MAX_BYTES = 128 * 1024

# Test fixture layout.
# Text color that stays readable on each bar, in PALETTE order.
LABEL_COLORS = (WHITE, BLACK, BLACK, WHITE, WHITE, BLACK, BLACK)
FIXTURE_MARGIN = 8
TICK_STEP = 50
TICK_SHORT = 3
TICK_LONG = 6
DETAIL_TOP = 260
DETAIL_HEIGHT = 80
# Stripes (v = vertical, h = horizontal) and checkers (c) with a cell size of 1, 2 or 4 pixels.
DETAIL_PATTERNS = ("v1", "v2", "v4", "h1", "h2", "h4", "c1", "c2")
LABEL_PADDING = 4
FONT_SIZE = 14
# Between the color names and the detail strip, so the number hides neither.
NUMBER_CENTER = (SIZE[0] // 2, 195)
NUMBER_FONT_SIZE = 64
NUMBER_PADDING = 10
# Distinct corner boxes make flips and mirrors visible on the panel.
CORNER_LABELS = (
    ("TOP LEFT", WHITE),
    ("TOP RIGHT", BLACK),
    ("BOTTOM LEFT", BLACK),
    ("BOTTOM RIGHT", WHITE),
)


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


# --- Test fixtures ---------------------------------------------------------------------------


def fixture_bar_bounds(index: int) -> tuple[int, int]:
    """Return the left and right x of the color bar at `index`, both inclusive."""
    width = SIZE[0] - 2 * FIXTURE_MARGIN
    left = FIXTURE_MARGIN + width * index // len(PALETTE)
    right = FIXTURE_MARGIN + width * (index + 1) // len(PALETTE) - 1
    return left, right


def detail_pixel_is_black(pattern: str, x: int, y: int) -> bool:
    """Return whether pixel (x, y) is black in a DETAIL_PATTERNS pattern."""
    kind, size = pattern[0], int(pattern[1])
    if kind == "v":
        return (x // size) % 2 == 0
    if kind == "h":
        return (y // size) % 2 == 0
    return (x // size + y // size) % 2 == 0


def draw_frame(draw: ImageDraw.ImageDraw) -> None:
    right, bottom = SIZE[0] - 1, SIZE[1] - 1
    draw.rectangle((0, 0, right, bottom), fill=WHITE)
    draw.rectangle((0, 0, right, bottom), outline=BLACK)
    for x in range(TICK_STEP, SIZE[0], TICK_STEP):
        length = TICK_LONG if x % (2 * TICK_STEP) == 0 else TICK_SHORT
        draw.line((x, 0, x, length), fill=BLACK)
        draw.line((x, bottom - length, x, bottom), fill=BLACK)
    for y in range(TICK_STEP, SIZE[1], TICK_STEP):
        length = TICK_LONG if y % (2 * TICK_STEP) == 0 else TICK_SHORT
        draw.line((0, y, length, y), fill=BLACK)
        draw.line((right - length, y, right, y), fill=BLACK)


def draw_bars(draw: ImageDraw.ImageDraw, font: ImageFont.ImageFont) -> None:
    top, bottom = FIXTURE_MARGIN, SIZE[1] - 1 - FIXTURE_MARGIN
    for index, color in enumerate(PALETTE):
        left, right = fixture_bar_bounds(index)
        draw.rectangle((left, top, right, bottom), fill=color)
        center = ((left + right) // 2, DETAIL_TOP // 2)
        draw.text(center, COLOR_NAMES[index], fill=LABEL_COLORS[index], font=font, anchor="mm")


def draw_detail_strip(image: Image.Image) -> None:
    left, right = FIXTURE_MARGIN, SIZE[0] - FIXTURE_MARGIN
    width = (right - left) // len(DETAIL_PATTERNS)
    for index, pattern in enumerate(DETAIL_PATTERNS):
        start = left + index * width
        for y in range(DETAIL_TOP, DETAIL_TOP + DETAIL_HEIGHT):
            for x in range(start, start + width):
                if detail_pixel_is_black(pattern, x, y):
                    image.putpixel((x, y), BLACK)
                else:
                    image.putpixel((x, y), WHITE)


def draw_corner_label(
    draw: ImageDraw.ImageDraw, font: ImageFont.ImageFont, corner: str, background: tuple
) -> None:
    """Draw the corner's own name in a box in that corner, e.g. "TOP LEFT" at the top left."""
    foreground = WHITE if background == BLACK else BLACK
    _, _, text_width, text_height = draw.textbbox((0, 0), corner, font=font)
    box_width = text_width + 2 * LABEL_PADDING
    box_height = text_height + 2 * LABEL_PADDING
    inset = FIXTURE_MARGIN + LABEL_PADDING
    left = inset
    top = inset
    if "RIGHT" in corner:
        left = SIZE[0] - inset - box_width
    if "BOTTOM" in corner:
        top = SIZE[1] - inset - box_height
    draw.rectangle((left, top, left + box_width - 1, top + box_height - 1), fill=background)
    draw.text((left + LABEL_PADDING, top + LABEL_PADDING), corner, fill=foreground, font=font)


def draw_number(draw: ImageDraw.ImageDraw, text: str) -> None:
    font = ImageFont.load_default(size=NUMBER_FONT_SIZE)
    left, top, right, bottom = draw.textbbox(NUMBER_CENTER, text, font=font, anchor="mm")
    box = (
        left - NUMBER_PADDING,
        top - NUMBER_PADDING,
        right + NUMBER_PADDING,
        bottom + NUMBER_PADDING,
    )
    draw.rectangle(box, fill=WHITE, outline=BLACK)
    draw.text(NUMBER_CENTER, text, fill=BLACK, font=font, anchor="mm")


def make_fixture(number_text: str = "") -> Image.Image:
    """Return a test image: color bars, fine detail, corner labels and an optional number.

    It checks colors, sharpness, orientation and (with a number) the order of the shuffle on
    the panel itself.
    """
    image = Image.new("RGB", SIZE)
    draw = ImageDraw.Draw(image)
    # Plain pixels: anti-aliased text would add colors outside the palette.
    draw.fontmode = "1"
    font = ImageFont.load_default(size=FONT_SIZE)
    draw_frame(draw)
    draw_bars(draw, font)
    draw_detail_strip(image)
    for corner, background in CORNER_LABELS:
        draw_corner_label(draw, font, corner, background)
    if number_text:
        draw_number(draw, number_text)
    return image


def numbered_ids(count: int) -> dict[str, str]:
    """Return {id: number text} for numbered fixtures img000..img<count-1>."""
    return {f"img{index:03d}": f"{index:03d}" for index in range(count)}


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
    sources = [Path(source) for source in sources]
    numbers = numbered_ids(numbered)
    entries = {}
    for source in sources:
        image_id = image_id_from_path(source)
        if not ID_PATTERN.fullmatch(image_id):
            raise ValueError(f"Invalid image ID from filename: {source.name}")
        if image_id in entries or image_id in numbers or (fixture and image_id == FIXTURE_ID):
            raise ValueError(f"Duplicate image ID: {image_id}")
        if not source.is_file():
            raise ValueError(f"Source is not a file: {source}")
        entries[image_id] = source
    ids = list(entries) + list(numbers)
    if fixture:
        ids.append(FIXTURE_ID)
    ids.sort()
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
            if image_id in numbers:
                image = make_fixture(numbers[image_id])
            elif image_id == FIXTURE_ID and fixture:
                image = make_fixture()
            else:
                image = convert_image(entries[image_id])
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
