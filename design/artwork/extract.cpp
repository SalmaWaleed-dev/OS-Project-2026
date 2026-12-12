// Nexora art plates. Offline only. See README.md next to this file.
// Input is an 8-bit RGB decode of the unmodified 1672 x 941 WebP.
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
constexpr int width = 1672, height = 941;
unsigned char reference[height][width][3];

struct RGB {
    double r, g, b;
    RGB(double red, double green, double blue) : r(red), g(green), b(blue) {}
    explicit RGB(int hex) : RGB(hex >> 16, (hex >> 8) & 255, hex & 255) {}
    RGB operator*(double s) const { return {r * s, g * s, b * s}; }
    RGB operator+(RGB c) const { return {r + c.r, g + c.g, b + c.b}; }
};
struct RGBA {
    RGB rgb;
    double alpha;
    RGBA(RGB c, double a = 1) : rgb(c), alpha(a) {}
};

RGB sample(int x, int y) {
    const auto &pixel = reference[y][x];
    return {double(pixel[0]), double(pixel[1]), double(pixel[2])};
}
double clamp(double x) { return std::clamp(x, 0.0, 1.0); }
double fade(double a, double b, double x) {
    const double t = clamp((x - a) / (b - a));
    return t * t * (3 - 2 * t);
}
double sq(double x) { return x * x; }
double gauss(double x, double y) { return std::exp(-sq(x) - sq(y)); }
RGB mix(RGB base, RGB detail, double weight) {
    return base * (1 - weight) + detail * weight;
}

// Rectilinear gradients use measured unoccupied portions of the reference as
// color stops. Only isolated, text-free pieces of artwork are transferred.
template<int W, int H> struct Field {
    double xs[W], ys[H];
    int colors[H][W];
    RGB at(int x, int y) const {
        int i = 0, j = 0;
        while (i + 2 < W && x > xs[i+1]) ++i;
        while (j + 2 < H && y > ys[j+1]) ++j;
        const auto row = [&](int k) {
            return mix(RGB(colors[k][i]), RGB(colors[k][i+1]),
                       clamp((x - xs[i]) / (xs[i+1] - xs[i])));
        };
        return mix(row(j), row(j+1), clamp((y - ys[j]) / (ys[j+1] - ys[j])));
    }
};

RGB rail(int x, int y) {
    static constexpr Field<7, 8> palette{
        {8, 14, 38, 77, 117, 140, 148},
        {42, 76, 133, 188, 270, 340, 381, 417},
        {{0x33017d, 0x1f0d64, 0x100f49, 0x0d104e, 0x0c1659, 0x091654, 0x0b1757},
         {0x230161, 0x100e45, 0x0b1037, 0x0a1138, 0x07103d, 0x071139, 0x09143c},
         {0x160050, 0x0c0f37, 0x080f2d, 0x080f2b, 0x080f2b, 0x080f2d, 0x08112e},
         {0x120250, 0x0d0f39, 0x09102e, 0x09112a, 0x080f2b, 0x08112e, 0x091133},
         {0x19004f, 0x0b0e38, 0x0b0f2e, 0x08112e, 0x081030, 0x091030, 0x061131},
         {0x21005c, 0x110c44, 0x0b0e36, 0x091030, 0x091135, 0x091238, 0x05143a},
         {0x280066, 0x140e52, 0x120e3f, 0x0c103c, 0x0a1241, 0x081447, 0x061445},
         {0x360088, 0x250d79, 0x1b0b60, 0x10115e, 0x071653, 0x041659, 0x02175b}}
    };
    // The lower ribbon is separated from the Settings glyph by a soft margin.
    if (y < 413) return palette.at(x, y);
    int sx = std::clamp(x, 8 + std::max(0, y - 448), 146);
    return mix(palette.at(x, y), sample(sx, std::min(y, 458)), fade(413, 421, y));
}

// Extend only the occluded portions of the wave crests. These are intentionally
// low-contrast under the live translucent card buttons.
RGB wave(RGB navy, double delta, double strength) {
    const double halo = std::exp(-std::abs(delta) / 11);
    const double rim = std::exp(-sq(delta / 1.45));
    return navy + (RGB(0, 9, 47) * fade(-1, 7, delta) + RGB(0, 42, 107) * halo
                 + RGB(8, 55, 86) * rim) * strength;
}
double filament(double x, double y, int x1, int y1, int x2, int y2) {
    const int dx = x2 - x1, dy = y2 - y1;
    const double t = clamp(((x - x1) * dx + (y - y1) * dy) / (dx * dx + dy * dy));
    return gauss(x - x1 - t * dx, y - y1 - t * dy);
}
RGB home(int x, int y) {
    static constexpr Field<5, 8> palette{
        {150, 355, 495, 657, 825}, {42, 128, 200, 266, 320, 407, 446, 458},
        {{0x06052d, 0x04072f, 0x04072f, 0x040b44, 0x002791},
         {0x1a055a, 0x04072f, 0x050934, 0x010d42, 0x001055},
         {0x1a0860, 0x06093a, 0x030a3e, 0x011154, 0x0030a4},
         {0x0c063a, 0x0b0d47, 0x020d45, 0x00175a, 0x00155e},
         {0x030526, 0x050734, 0x040b44, 0x000f4a, 0x000e4a},
         {0x02082d, 0x040727, 0x010630, 0x000c38, 0x000c3c},
         {0x02082d, 0x040736, 0x010735, 0x000c38, 0x000c3c},
         {0x051659, 0x0f2192, 0x031b75, 0x0a0e48, 0x03228c}}
    };
    RGB color = palette.at(x, y);
    // Diffuse halo around the separately composited logo.
    color = color + RGB(40, 0, 58) * gauss((x-436)/34., (y-78)/38.)
                  + RGB(12, 0, 22) * gauss((x-474)/32., (y-97)/22.)
                  + RGB(2, 15, 75) * gauss((x-530)/25., (y-99)/37.);
    const int sx = std::clamp(x, 153, 823 - std::max(0, y - 445));
    // Bridge the narrow gap between ribbon and underlying blue glow.
    const RGB art = (y >= 249 && y <= 259 && (x < 376 || x > 598))
        ? mix(sample(sx, 248), sample(sx, 260), (y - 248.) / 12.)
        : sample(sx, std::clamp(y, 44, 458));
    // Edge ribbons above the headings and outside the central labels.
    const double left = fade(358, 321, x) * fade(274, 255, y);
    const double right = fade(625, 655, x) * fade(274, 255, y);
    const double sides = std::max(fade(219, 171, x), fade(762, 814, x));
    color = mix(color, art, std::max({left, right, sides * fade(362, 331, y)}));

    if (y > 340 && x < 304) {
        const double arc = 410 + .0087 * sq(x - 196);
        color = wave(color, y - arc, fade(304, 247, x) * fade(348, 380, y));
        const double spot = gauss((x - 248)/3., (y - 431)/3.);
        const double grid = filament(x,y,219,421,240,449) + filament(x,y,208,439,235,421)
                          + filament(x,y,235,421,248,431) + filament(x,y,208,439,240,449)
                          + filament(x,y,240,449,248,431) + filament(x,y,220,460,240,449);
        color = color + RGB(90, 125, 165) * spot + RGB(7, 25, 43) * grid;
        color = mix(color, art, fade(222, 178 + 38*fade(366, 418, y), x) * fade(329, 365, y));
    }
    if (y > 340 && x > 675) {
        const double arc = 459 - .755 * (x - 722);
        color = wave(color, y - arc, fade(674, 730, x) * fade(348, 380, y));
        color = mix(color, art, fade(760, 815 - 43*fade(366, 418, y), x) * fade(329, 365, y));
    }
    // The uninterrupted strip above the frame carries the original bottom glow.
    return mix(color, art, fade(449, 455, y));
}

RGB setup(int x, int y) {
    static constexpr Field<5, 8> palette{
        {990, 1120, 1327, 1537, 1660}, {42, 135, 218, 268, 345, 416, 446, 458},
        {{0x07082a, 0x050626, 0x030724, 0x020d3c, 0x00259f},
         {0x100846, 0x090934, 0x040a2a, 0x030c34, 0x002081},
         {0x100848, 0x060d35, 0x040d2c, 0x020e37, 0x00166b},
         {0x090a3a, 0x021150, 0x021131, 0x00103b, 0x00155f},
         {0x030728, 0x030a37, 0x010c2c, 0x010e3a, 0x021040},
         {0x030823, 0x03092e, 0x010623, 0x010833, 0x021040},
         {0x030827, 0x030936, 0x01072a, 0x010833, 0x021040},
         {0x071249, 0x09197a, 0x0c1851, 0x0b0f4b, 0x01299e}}
    };
    RGB color = palette.at(x, y);
    const int sx = std::clamp(x, 994, 1658 - std::max(0, y - 445));
    const RGB art = sample(sx, std::clamp(y, 44, 458));
    // Preserve the two arcs, excluding the back button and username field.
    const double upperLeft = fade(1177, 1135, x) * fade(151, 135, y);
    const double midLeft = fade(1120, 1098, x) * fade(237, 216, y);
    const double lowLeft = fade(1080, 1068, x) * fade(264, 241, y);
    const double feather = fade(303, 373, y) * fade(417, 371, y);
    const double left = std::max({upperLeft, midLeft, lowLeft, fade(1070, 1062 - 34*feather, x)})
                      * std::max(fade(1058, 1085, x), fade(101, 119, y));
    const double right = std::max({fade(1496, 1524, x) * fade(151, 140, y),
                                   fade(1541, 1564, x) * fade(238, 218, y),
                                   fade(1562, 1585, x) * fade(266, 250, y),
                                   fade(1596, 1603 + 36*feather, x)});
    if (y > 340 && x < 1120)
        color = wave(color, y - 410 - .0074 * sq(x - 1010), fade(1120, 1061, x) * .9);
    if (y > 340 && x > 1510)
        color = wave(color, y - 459 + .775 * (x - 1561), fade(1510, 1575, x));
    return mix(color, art, std::max({left, right, fade(449, 456, y)}));
}

// Uncomposite the isolated logo against estimated local navy. Minimum opacity
// is derived per channel so that highlights keep their original RGB values.
RGBA logo(int x, int y) {
    const bool small = x < 100;
    RGB base = small ? RGB(49, 10, 122) * (1 - fade(26, 49, x))
                       + RGB(33, 10, 95) * fade(26, 49, x)
                     : home(x, y);
    RGB c = sample(x, y);
    // Below y=131 the wordmark starts on the far left. Only the cyan tip
    // reaches the last row of the sprite.
    if (!small && y == 132 && (x < 533 || x > 539)) return {RGB(0), 0};
    const auto opacity = [](double v, double b) { return (v - b) / (255 - b); };
    double a = std::max({opacity(c.r, base.r), opacity(c.g, base.g), opacity(c.b, base.b)});
    a = fade(.08, .30, a) * clamp(a * 1.4);
    if (a < .01) return {RGB(0), 0};
    return {(c + base * (a - 1)) * (1 / a), a};
}

template<class Pixel>
void output(const char *name, int x0, int y0, int w, int h, Pixel pixel) {
    std::ofstream file(std::string(name) + ".pam", std::ios::binary);
    file.exceptions(std::ios::failbit | std::ios::badbit);
    file << "P7\nWIDTH " << w << "\nHEIGHT " << h
         << "\nDEPTH 4\nMAXVAL 255\nTUPLTYPE RGB_ALPHA\nENDHDR\n";
    const auto put = [&](double v) {
        file.put(static_cast<char>(std::lround(std::clamp(v, 0., 255.))));
    };
    for (int y = y0; y < y0 + h; ++y) {
        for (int x = x0; x < x0 + w; ++x) {
            const RGBA p = pixel(x, y);
            put(p.rgb.r);
            put(p.rgb.g);
            put(p.rgb.b);
            put(255 * p.alpha);
        }
    }
    file.close();
}
} // namespace

int main() {
    std::ifstream data("reference.rgb", std::ios::binary);
    if (!data.read(reinterpret_cast<char *>(reference), sizeof(reference)) || data.peek() != EOF) {
        std::cerr << "Expected an 8-bit RGB decode of the 1672 x 941 reference.\n";
        return 1;
    }
    output("rail", 8, 42, 141, 419, rail);
    output("home", 150, 42, 676, 419, home);
    output("setup", 990, 42, 671, 419, setup);
    output("nexora", 415, 54, 134, 79, logo);
    output("small", 27, 17, 22, 18, logo);
}
