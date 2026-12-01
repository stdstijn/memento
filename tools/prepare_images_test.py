"""Tests for prepare_images.py.

Run from this directory:

    python -m unittest discover -p "*_test.py"
"""

import struct
import tempfile
import unittest
from pathlib import Path

from PIL import Image

from fixtures import (
    DETAIL_PATTERNS,
    DETAIL_TOP,
    FIXTURE_MARGIN,
    NUMBER_CENTER,
    detail_pixel_is_black,
    fixture_bar_bounds,
)
from panel import BLACK, PALETTE, SIZE, WHITE
from prepare_images import (
    MAX_ID_LENGTH,
    MAX_IMAGES,
    PREVIEW_MAX_BYTES,
    THUMBNAIL_MAX_BYTES,
    THUMBNAIL_SIZE,
    image_id_from_path,
    prepare_collection,
)

# The display BMP contract the firmware checks: 54-byte header, 24-bit rows without padding.
BMP_HEADER_SIZE = 54
BMP_INFO_HEADER_SIZE = 40
BMP_BITS_PER_PIXEL = 24
BMP_FILE_SIZE = BMP_HEADER_SIZE + SIZE[0] * SIZE[1] * 3
# Inside each corner label box (see draw_corner_label).
CORNER_PROBE = 13


class PreparationTests(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)
        self.output = self.root / "output"

    def make_source(self, name):
        """Write a small portrait photo with one color, so it needs cropping and dithering."""
        path = self.root / name
        Image.new("RGB", (100, 200), (100, 150, 200)).save(path)
        return path

    def image_path(self, image_id, output=None):
        return (output or self.output) / "memento" / "images" / f"{image_id}.bmp"

    def thumbnail_path(self, image_id):
        return self.output / "memento" / "thumbs" / f"{image_id}.jpg"

    def preview_path(self, image_id):
        return self.output / "memento" / "thumbs" / f"{image_id}.png"

    def assert_preview(self, path, display_path):
        """Assert the file passes the device's preview check and shows the display BMP exactly."""
        data = path.read_bytes()
        self.assertLessEqual(len(data), PREVIEW_MAX_BYTES)
        self.assertEqual(data[:8], b"\x89PNG\r\n\x1a\n")
        self.assertEqual(data[-8:], b"IEND\xaeB`\x82")
        with Image.open(path) as preview, Image.open(display_path) as display:
            self.assertEqual(preview.format, "PNG")
            self.assertEqual(preview.size, SIZE)
            self.assertEqual(preview.convert("RGB").tobytes(), display.convert("RGB").tobytes())

    def assert_thumbnail(self, path):
        """Assert the file passes the device's thumbnail check and has the page's size."""
        data = path.read_bytes()
        self.assertLessEqual(len(data), THUMBNAIL_MAX_BYTES)
        self.assertEqual(data[:3], b"\xff\xd8\xff")
        self.assertEqual(data[-2:], b"\xff\xd9")
        with Image.open(path) as image:
            self.assertEqual(image.format, "JPEG")
            self.assertEqual(image.size, THUMBNAIL_SIZE)

    def assert_display_bmp(self, path):
        """Assert the file is exactly what the frame accepts: size, header and palette."""
        data = path.read_bytes()
        self.assertEqual(len(data), BMP_FILE_SIZE)
        self.assertEqual(data[:2], b"BM")
        self.assertEqual(struct.unpack_from("<I", data, 2)[0], BMP_FILE_SIZE)
        self.assertEqual(struct.unpack_from("<I", data, 10)[0], BMP_HEADER_SIZE)
        # Info header size, width, height (positive: bottom-up), planes, bits, no compression.
        self.assertEqual(
            struct.unpack_from("<IiiHHI", data, 14),
            (BMP_INFO_HEADER_SIZE, SIZE[0], SIZE[1], 1, BMP_BITS_PER_PIXEL, 0),
        )
        # The frame also rejects a reserved field, an image size that is neither 0 nor the pixel
        # data size, and colors used or important other than 0 (display_bmp.cpp).
        self.assertEqual(struct.unpack_from("<I", data, 6)[0], 0)
        self.assertIn(
            struct.unpack_from("<I", data, 34)[0],
            (0, BMP_FILE_SIZE - BMP_HEADER_SIZE),
        )
        self.assertEqual(struct.unpack_from("<II", data, 46), (0, 0))
        with Image.open(path) as image:
            self.assertEqual(image.size, SIZE)
            colors = {color for _, color in image.getcolors(SIZE[0] * SIZE[1])}
            self.assertTrue(colors.issubset(set(PALETTE)))

    # --- Fixtures --------------------------------------------------------------------------

    def test_fixture_is_display_ready_and_asymmetric(self):
        self.assertEqual(prepare_collection([], self.output, fixture=True), ["fixture"])
        path = self.image_path("fixture")
        self.assert_display_bmp(path)
        right, bottom = SIZE[0] - 1, SIZE[1] - 1
        with Image.open(path) as image:
            for corner in ((0, 0), (right, 0), (0, bottom), (right, bottom)):
                self.assertEqual(image.getpixel(corner), BLACK)
            self.assertEqual(image.getpixel((4, 4)), WHITE)
            for index, color in enumerate(PALETTE):
                left, bar_right = fixture_bar_bounds(index)
                self.assertEqual(image.getpixel(((left + bar_right) // 2, 60)), color)
            for pattern in DETAIL_PATTERNS:
                self.assertTrue(detail_pixel_is_black(pattern, 0, 0))
            self.assertNotEqual(
                image.getpixel((FIXTURE_MARGIN + 30, DETAIL_TOP + 30)),
                image.getpixel((FIXTURE_MARGIN + 31, DETAIL_TOP + 30)),
            )
            # Distinct corner boxes make flips and mirrors visible.
            self.assertEqual(image.getpixel((CORNER_PROBE, CORNER_PROBE)), WHITE)
            self.assertEqual(image.getpixel((right - CORNER_PROBE, CORNER_PROBE)), BLACK)
            self.assertEqual(image.getpixel((CORNER_PROBE, bottom - CORNER_PROBE)), BLACK)
            self.assertEqual(image.getpixel((right - CORNER_PROBE, bottom - CORNER_PROBE)), WHITE)

    def test_numbered_fixtures_are_named_and_marked(self):
        expected = ["fixture", "img000", "img001", "img002"]
        self.assertEqual(prepare_collection([], self.output, fixture=True, numbered=3), expected)
        for image_id in expected:
            self.assert_display_bmp(self.image_path(image_id))
        with (
            Image.open(self.image_path("img001")) as numbered,
            Image.open(self.image_path("fixture")) as plain,
        ):
            self.assertNotEqual(numbered.getpixel(NUMBER_CENTER), plain.getpixel(NUMBER_CENTER))

    def test_every_image_gets_a_thumbnail_within_the_device_limit(self):
        # The fixture's fine stripes are the hardest case for the JPEG size.
        ids = prepare_collection(
            [self.make_source("photo.png")], self.output, fixture=True, numbered=2
        )
        for image_id in ids:
            self.assert_thumbnail(self.thumbnail_path(image_id))

    def test_every_image_gets_an_exact_preview_within_the_device_limit(self):
        ids = prepare_collection(
            [self.make_source("photo.png")], self.output, fixture=True, numbered=2
        )
        for image_id in ids:
            self.assert_preview(self.preview_path(image_id), self.image_path(image_id))

    # --- Photos and ids --------------------------------------------------------------------

    def test_conversion_is_repeatable_and_ids_are_sorted(self):
        second = self.make_source("second.png")
        first = self.make_source("first.jpg")
        other = self.root / "other"
        self.assertEqual(prepare_collection([second, first], self.output), ["first", "second"])
        prepare_collection([first, second], other)
        # The card holds only the images; there is no list file.
        self.assertFalse((self.output / "memento" / "manifest.txt").exists())
        for image_id in ("first", "second"):
            path = self.image_path(image_id)
            self.assert_display_bmp(path)
            self.assertEqual(path.read_bytes(), self.image_path(image_id, other).read_bytes())

    def test_ids_are_lowercased_alphanumeric_stems(self):
        self.assertEqual(image_id_from_path(Path("IMG_1234.JPG")), "img1234")
        self.assertEqual(image_id_from_path(Path("dir/Summer 2024-01.png")), "summer202401")
        prepare_collection([self.make_source("IMG_1234.png")], self.output)
        self.assert_display_bmp(self.image_path("img1234"))

    def test_longest_id_is_accepted(self):
        longest_id = "a" * MAX_ID_LENGTH
        prepare_collection([self.make_source(f"{longest_id}.png")], self.output)
        self.assert_display_bmp(self.image_path(longest_id))

    # --- Rejections ------------------------------------------------------------------------

    def test_invalid_and_duplicate_ids_are_rejected_before_output(self):
        cases = {
            "no valid characters": ([self.make_source("___.png")], {}),
            "id too long": ([self.make_source("a" * (MAX_ID_LENGTH + 1) + ".png")], {}),
            "same stem": ([self.make_source("same.png"), self.make_source("same.jpg")], {}),
            "same id": (
                [self.make_source("Same_Name.png"), self.make_source("samename.jpg")],
                {},
            ),
            "fixture name": ([self.make_source("fixture.png")], {"fixture": True}),
            "numbered name": ([self.make_source("img_001.png")], {"numbered": 3}),
        }
        for name, (sources, options) in cases.items():
            with self.subTest(name):
                with self.assertRaises(ValueError):
                    prepare_collection(sources, self.output, **options)
                self.assertFalse(self.output.exists())

    def test_empty_overfull_and_missing_sources_are_rejected(self):
        with self.assertRaises(ValueError):
            prepare_collection([], self.output)
        with self.assertRaises(ValueError):
            prepare_collection([self.root / "absent.png"], self.output)
        # Empty files are enough: the count is checked before any photo is opened.
        sources = []
        for index in range(MAX_IMAGES + 1):
            path = self.root / f"image_{index}.png"
            path.touch()
            sources.append(path)
        with self.assertRaises(ValueError):
            prepare_collection(sources, self.output)
        self.assertFalse(self.output.exists())

    # --- Output safety ---------------------------------------------------------------------

    def test_existing_output_is_never_overwritten(self):
        self.output.mkdir()
        sentinel = self.output / "keep"
        sentinel.write_text("unchanged")
        with self.assertRaises(FileExistsError):
            prepare_collection([], self.output, fixture=True)
        self.assertEqual(sentinel.read_text(), "unchanged")

    def test_failed_conversion_leaves_no_output(self):
        source = self.root / "broken.png"
        source.write_bytes(b"not an image")
        with self.assertRaises(OSError):
            prepare_collection([source], self.output)
        self.assertFalse(self.output.exists())


if __name__ == "__main__":
    unittest.main()
