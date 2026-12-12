# Artwork provenance

The source is the supplied 1672 × 941 WebP in [design/UI_REFERENCE.webp](../UI_REFERENCE.webp). Its SHA-256 is `18b62c582dafc64de4e36d290861502c3453eea731cf3aa64410a2bd74a2a745`. The build embeds five separate PNGs. The original composite is kept as design evidence only.

The coordinates below are zero-based and inclusive. The background rectangles describe the coordinate system used to scale the art. Their contents are reconstructed in `extract.cpp` from sampled gradients, selected unobstructed parts of the artwork and procedural glows. No reference labels, cards, fields, messages or navigation controls are part of these assets.

| Resource under resources/ | Reference bounds | Treatment |
|---|---|---|
| images/home.png | (150, 42)–(825, 460) | Navy gradient, lateral violet and blue waves, stars and lower mesh. The narrow band behind the heading rules is interpolated. Analytic crests and filaments continue the lower artwork behind the live cards. |
| images/setup.png | (990, 42)–(1660, 460) | Curved side lights and lower waves feather into a new gradient. All areas occupied by controls are excluded. |
| images/rail.png | (8, 42)–(148, 460) | Hand-sampled color stops and the isolated two-color wave below the Settings icon. |
| logo/nexora.png | (415, 54)–(548, 132) | Large overlapping bubbles. The matte is estimated from the reconstructed background. The final row retains only the cyan tip to exclude the top of the wordmark. |
| logo/small.png | (27, 17)–(48, 34) | Small violet chat icon with alpha estimated against the title gradient. |

## Regeneration

The checked-in PNGs are ready to use. To adjust the art, edit the gradient, mask or curve parameters in `extract.cpp`. From the project root, run `sh design/artwork/build.sh` in a POSIX shell with C++17 and ImageMagick 7 with WebP support. The script compiles the offline utility, decodes the reference into a temporary directory and writes the five PNGs. The desktop application needs neither this script nor ImageMagick.

The generator was run with GCC 14.2 and ImageMagick 7.1.1-43 on Linux. Two consecutive generations produced the same SHA-256 digest for each PNG in this environment. The artwork was inspected separately, including the alpha logo over the generated home background. At original resolution, ImageMagick reported normalized RGB mean absolute error of 0.00678 for the 134 × 79 logo region. This measures only the logo composite at its native scale. Color beneath the original controls and the translucent edges is estimated. Scaling and interpolation can soften fine points and mesh lines.

The Windows resource compiler embeds the square, transparent, multi-size application icon in resources/icons/Nexora.ico. It is generated from the same isolated bubble logo. The title bar continues to use the smaller image.

## Fallback emoji

The 16 picker PNGs are original embedded glyphs from Google Noto Color Emoji 2.051. To extract these again, run `python design/artwork/emoji.py path/to/NotoColorEmoji.ttf` with fontTools installed. The [Noto license](../../resources/fonts/Noto-OFL.txt) also covers Noto Emoji Regular. The latter is a 400-weight instance of Google's [Noto Emoji variable font](https://github.com/google/fonts/tree/main/ofl/notoemoji) version 3.002, source SHA-256 `de6c18832938afc99caf132b39d6a30a19bac7f2e812e28db2535b4608d27551`. Reproduce with `fonttools varLib.instancer "NotoEmoji[wght].ttf" wght=400 -o resources/fonts/NotoEmoji-Regular.ttf`.

The Qt text controls use Unicode for input, selection and transport. When the system lacks recognized color emoji support, the fallback overlays the picker glyphs at the matching grapheme positions. Other emoji depend on available glyph coverage. Python and fontTools are only used to regenerate the bundled assets.
