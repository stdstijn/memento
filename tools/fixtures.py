"""Test images for checking the panel: color bars, fine detail, corner labels and numbers."""

from enum import Enum, auto
from typing import NamedTuple

from PIL import Image, ImageDraw, ImageFont

from panel import BLACK, PANEL_COLORS, SIZE, WHITE

FIXTURE_ID = "fixture"

# Test fixture layout.
# Bar colors that need white text to stay readable; the others get black text.
DARK_COLOR_NAMES = ("BLACK", "BLUE", "RED")
FIXTURE_MARGIN = 8
TICK_STEP = 50
TICK_SHORT = 3
TICK_LONG = 6
DETAIL_TOP = 260
DETAIL_HEIGHT = 80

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


class DetailKind(Enum):
    VERTICAL_STRIPES = auto()
    HORIZONTAL_STRIPES = auto()
    CHECKERS = auto()


class DetailPattern(NamedTuple):
    kind: DetailKind
    cell_size: int


# Stripes and checkers with a cell size of 1, 2 or 4 pixels.
DETAIL_PATTERNS = (
    DetailPattern(DetailKind.VERTICAL_STRIPES, 1),
    DetailPattern(DetailKind.VERTICAL_STRIPES, 2),
    DetailPattern(DetailKind.VERTICAL_STRIPES, 4),
    DetailPattern(DetailKind.HORIZONTAL_STRIPES, 1),
    DetailPattern(DetailKind.HORIZONTAL_STRIPES, 2),
    DetailPattern(DetailKind.HORIZONTAL_STRIPES, 4),
    DetailPattern(DetailKind.CHECKERS, 1),
    DetailPattern(DetailKind.CHECKERS, 2),
)


def fixture_bar_bounds(index: int) -> tuple[int, int]:
    """Return the left and right x of the color bar at `index`, both inclusive."""
    width = SIZE[0] - 2 * FIXTURE_MARGIN
    left = FIXTURE_MARGIN + width * index // len(PANEL_COLORS)
    right = FIXTURE_MARGIN + width * (index + 1) // len(PANEL_COLORS) - 1

    return left, right


def detail_pixel_is_black(pattern: DetailPattern, x: int, y: int) -> bool:
    """Return whether pixel (x, y) is black in a DETAIL_PATTERNS pattern."""
    column = x // pattern.cell_size
    row = y // pattern.cell_size

    if pattern.kind == DetailKind.VERTICAL_STRIPES:
        return column % 2 == 0
    if pattern.kind == DetailKind.HORIZONTAL_STRIPES:
        return row % 2 == 0
    return (column + row) % 2 == 0


def draw_frame(draw: ImageDraw.ImageDraw) -> None:
    right, bottom = SIZE[0] - 1, SIZE[1] - 1

    draw.rectangle((0, 0, right, bottom), fill=WHITE)
    draw.rectangle((0, 0, right, bottom), outline=BLACK)

    for x in range(TICK_STEP, SIZE[0], TICK_STEP):
        length = TICK_SHORT
        if x % (2 * TICK_STEP) == 0:
            length = TICK_LONG
        draw.line((x, 0, x, length), fill=BLACK)
        draw.line((x, bottom - length, x, bottom), fill=BLACK)

    for y in range(TICK_STEP, SIZE[1], TICK_STEP):
        length = TICK_SHORT
        if y % (2 * TICK_STEP) == 0:
            length = TICK_LONG
        draw.line((0, y, length, y), fill=BLACK)
        draw.line((right - length, y, right, y), fill=BLACK)


def draw_bars(draw: ImageDraw.ImageDraw, font: ImageFont.ImageFont) -> None:
    top, bottom = FIXTURE_MARGIN, SIZE[1] - 1 - FIXTURE_MARGIN

    for index, panel_color in enumerate(PANEL_COLORS):
        left, right = fixture_bar_bounds(index)
        draw.rectangle((left, top, right, bottom), fill=panel_color.rgb)

        label_color = BLACK
        if panel_color.name in DARK_COLOR_NAMES:
            label_color = WHITE

        center = ((left + right) // 2, DETAIL_TOP // 2)
        draw.text(center, panel_color.name, fill=label_color, font=font, anchor="mm")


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
    foreground = BLACK
    if background == BLACK:
        foreground = WHITE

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
