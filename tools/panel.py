"""The display contract: the frame accepts only this size and these exact colors."""

from typing import NamedTuple

SIZE = (600, 448)

BLACK = (0, 0, 0)
WHITE = (255, 255, 255)


class PanelColor(NamedTuple):
    name: str
    rgb: tuple[int, int, int]


# The order is the panel's color order; everything else derives from this table.
PANEL_COLORS = (
    PanelColor("BLACK", BLACK),
    PanelColor("WHITE", WHITE),
    PanelColor("GREEN", (0, 255, 0)),
    PanelColor("BLUE", (0, 0, 255)),
    PanelColor("RED", (255, 0, 0)),
    PanelColor("YELLOW", (255, 255, 0)),
    PanelColor("ORANGE", (255, 128, 0)),
)
PALETTE = tuple(color.rgb for color in PANEL_COLORS)
