"""Copy the 16 picker glyphs from a local Noto Color Emoji font, unchanged."""
from pathlib import Path
import sys
from fontTools.ttLib import TTFont

font = TTFont(sys.argv[1])
out = Path(__file__).resolve().parents[2] / "resources" / "emoji"
out.mkdir(exist_ok=True)
for symbol in "👋😀😊😂🥳❤🎉🔥👍👏✅🚀💜🤝🙏⭐":
    name = font.getBestCmap()[ord(symbol)]
    data = font["CBDT"].strikeData[0][name].imageData
    if not data.startswith(b"\x89PNG"):
        raise ValueError("This font has no matching PNG strike")
    (out / f"{ord(symbol):x}.png").write_bytes(data)
