# prepare_images

Turns photos into files the Memento frame can show. Each photo is turned upright (EXIF),
center-cropped to 600x448, dithered to the panel's seven colors and saved as a 24-bit BMP. The
frame never converts photos itself.

## Setup

Python 3.10 or newer:

```sh
cd tools/prepare_images
python -m venv .venv
.venv/bin/pip install -r requirements.txt
```

## Use

```sh
.venv/bin/python prepare_images.py ~/Pictures/*.jpg --output ~/memento-card
```

`--output` must be a new directory; nothing existing is ever overwritten. The result is laid out
like the SD card:

```
memento-card/memento/images/<id>.bmp
memento-card/memento/thumbs/<id>.jpg
memento-card/memento/thumbs/<id>.png
```

Copy `images/` and `thumbs/` to `/memento/` on the card while the frame is off, or upload single
BMPs through the portal (the page makes their thumbnails and previews itself). The thumbnails
(300x224 JPEGs of the dithered image) are shown in the portal's photo list, and the previews (the
display image pixel for pixel as a palette PNG) in its photo sheet; the frame works without them.

The id is the file name, lowercased, keeping only `a-z` and `0-9` (`IMG_1234.jpg` becomes
`img1234`); an id longer than 16 characters or two photos with the same id are refused.

Test images for checking the panel:

```sh
.venv/bin/python prepare_images.py --fixture --numbered 16 --output /tmp/test-card
```

`--fixture` adds color bars, fine stripes and labelled corners (to spot wrong colors, blur and
mirroring); `--numbered N` adds `img000`..`img<N-1>` with a large number each, to follow the
shuffle order.

## Development

```sh
.venv/bin/python -m unittest discover -p "*_test.py"   # tests
```
