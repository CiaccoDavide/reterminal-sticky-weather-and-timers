#pragma once
#include <cstdint>

// Portrait drawing surface, 480 x 800, origin top left. Stored as the panel
// wants it: 800 x 480, 1 bit per pixel, most significant bit first, 1 = white.
constexpr int kScreenW = 480;
constexpr int kScreenH = 800;
constexpr int kPanelStride = kScreenH / 8;
constexpr int kFrameBytes = kPanelStride * kScreenW;

struct Glyph { uint16_t code; uint32_t offset; uint8_t w, h; int8_t x, y; uint8_t advance; };
struct Font { const uint8_t *bits; const Glyph *glyphs; uint16_t count; uint8_t baseline; };
// Fonts tried in order for each character. Unused places are null.
struct Face { const Font *chain[4]; };

// Counts drawing problems, for the tests.
struct TextAudit { int missing; int overflow; };
extern TextAudit g_text_audit;

uint32_t utf8_next(const char *&s);
int utf8_put(char *out, uint32_t code);      // returns the bytes written

enum class Align { Left, Center, Right };
enum Ink : uint8_t { White = 0, Black = 1 };

class Gfx {
public:
    Gfx(uint8_t *frame, bool flip, bool invert = false) : frame_(frame), flip_(flip), invert_(invert) {}
    void set_invert(bool invert) { invert_ = invert; }
    void clear();
    void pixel(int x, int y, Ink ink);
    bool is_black(int x, int y) const;   // as seen on the panel
    void rect(int x, int y, int w, int h, Ink ink);
    void frame_rect(int x, int y, int w, int h, int thickness, int radius);
    void round_rect(int x, int y, int w, int h, int radius, Ink ink);
    void disc(float cx, float cy, float r, Ink ink);
    void line(float x0, float y0, float x1, float y1, float thickness, Ink ink);
    // y is the top of the line of text. Returns the width.
    int text(int x, int y, const char *utf8, const Face &face, Align align = Align::Left, Ink ink = Black);
    static int text_width(const char *utf8, const Face &face);

private:
    uint8_t *frame_;
    bool flip_;
    bool invert_;    // swaps the two inks
};
