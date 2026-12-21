// QR codes: a byte-mode, level-L encoder for versions 1-10 (ISO/IEC 18004),
// and the widget that draws the result. Level L gives the fewest, largest
// modules; a screen does not get scratched, so more redundancy buys nothing.

#include "pdui_internal.h"

#include <string.h>

// ---------------------------------------------------------------------------
// Tables (level L, indexed by version - 1)
// ---------------------------------------------------------------------------

static const uint16_t pdui_qr_total[10] = { 26, 44, 70, 100, 134, 172, 196, 242, 292, 346 };
static const uint8_t pdui_qr_ecc[10] = { 7, 10, 15, 20, 26, 18, 20, 24, 30, 18 }; // per block
static const uint8_t pdui_qr_blocks[10] = { 1, 1, 1, 1, 1, 2, 2, 2, 2, 4 };

#define PDUI_QR_MAX_CODEWORDS 346
#define PDUI_QR_MAX_ECC 30

// ---------------------------------------------------------------------------
// Module grid
// ---------------------------------------------------------------------------

static int pdui_qr_get(const PduiQrCode* qr, int x, int y) {
    int i = y * qr->size + x;

    return (qr->modules[i >> 3] >> (i & 7)) & 1;
}

static void pdui_qr_set(PduiQrCode* qr, int x, int y, int black) {
    int i = y * qr->size + x;
    uint8_t bit = (uint8_t)(1u << (i & 7));

    if (black)
        qr->modules[i >> 3] |= bit;
    else
        qr->modules[i >> 3] &= (uint8_t)~bit;
}

// Draws a module and marks it in `used`, so the data and the mask skip it.
static void pdui_qr_fixed(PduiQrCode* qr, PduiQrCode* used, int x, int y, int black) {
    if (x < 0 || y < 0 || x >= qr->size || y >= qr->size)
        return;
    pdui_qr_set(qr, x, y, black);
    pdui_qr_set(used, x, y, 1);
}

static int pdui_qr_ring(int dx, int dy) { // Chebyshev distance from a center
    int ax = (dx < 0) ? -dx : dx;
    int ay = (dy < 0) ? -dy : dy;

    return (ax > ay) ? ax : ay;
}

// Appends a BCH remainder to `value`, as used by format and version info.
static uint32_t pdui_qr_bch(uint32_t value, int bits, uint32_t poly) {
    uint32_t rem = value;
    for (int i = 0; i < bits; i++)
        rem = (rem << 1) ^ (((rem >> (bits - 1)) & 1u) * poly);

    return (value << bits) | (rem & ((1u << bits) - 1u));
}

static void pdui_qr_draw_format(PduiQrCode* qr, PduiQrCode* used, int mask) {
    uint32_t f = pdui_qr_bch((1u << 3) | (uint32_t)mask, 10, 0x537) ^ 0x5412; // 01 = level L
    int n = qr->size;
    for (int i = 0; i < 15; i++) {
        int bit = (int)((f >> i) & 1u);

        // Copy around the top-left finder, stepping over the timing lines.
        if (i < 8)
            pdui_qr_fixed(qr, used, 8, (i < 6) ? i : i + 1, bit);
        else
            pdui_qr_fixed(qr, used, (i == 8) ? 7 : 14 - i, 8, bit);

        // Copy split between the other two finders.
        if (i < 8)
            pdui_qr_fixed(qr, used, n - 1 - i, 8, bit);
        else
            pdui_qr_fixed(qr, used, 8, n - 15 + i, bit);
    }
    pdui_qr_fixed(qr, used, 8, n - 8, 1); // always black
}

static void pdui_qr_draw_patterns(PduiQrCode* qr, PduiQrCode* used, int version) {
    int n = qr->size;
    for (int i = 0; i < n; i++) {
        pdui_qr_fixed(qr, used, 6, i, i % 2 == 0);
        pdui_qr_fixed(qr, used, i, 6, i % 2 == 0);
    }
    const int finders[3][2] = { { 3, 3 }, { n - 4, 3 }, { 3, n - 4 } };
    for (int f = 0; f < 3; f++) {
        for (int dy = -4; dy <= 4; dy++) {
            for (int dx = -4; dx <= 4; dx++) {
                int ring = pdui_qr_ring(dx, dy);
                pdui_qr_fixed(
                    qr, used, finders[f][0] + dx, finders[f][1] + dy, ring != 2 && ring != 4);
            }
        }
    }

    if (version >= 2) {
        int last = n - 7;
        int pos[3] = { 6, last, last };
        int count = 2;

        if (version >= 7) {
            pos[1] = (6 + last) / 2;
            count = 3;
        }
        for (int a = 0; a < count; a++) {
            for (int b = 0; b < count; b++) {
                if ((a == 0 && b == 0) || (a == 0 && b == count - 1) || (a == count - 1 && b == 0))
                    continue; // a finder is there
                for (int dy = -2; dy <= 2; dy++) {
                    for (int dx = -2; dx <= 2; dx++)
                        pdui_qr_fixed(
                            qr, used, pos[a] + dx, pos[b] + dy, pdui_qr_ring(dx, dy) != 1);
                }
            }
        }
    }

    if (version >= 7) {
        uint32_t v = pdui_qr_bch((uint32_t)version, 12, 0x1F25);
        for (int i = 0; i < 18; i++) {
            int bit = (int)((v >> i) & 1u);
            pdui_qr_fixed(qr, used, n - 11 + i % 3, i / 3, bit);
            pdui_qr_fixed(qr, used, i / 3, n - 11 + i % 3, bit);
        }
    }
    pdui_qr_draw_format(qr, used, 0); // reserves the area; redrawn per mask
}

// ---------------------------------------------------------------------------
// Data
// ---------------------------------------------------------------------------

static uint8_t pdui_gf_mul(uint8_t a, uint8_t b) { // GF(256) modulo 0x11D
    unsigned r = 0;
    for (int i = 7; i >= 0; i--) {
        r = (r << 1) ^ ((r >> 7) * 0x11Du);
        r ^= ((b >> i) & 1u) * a;
    }

    return (uint8_t)r;
}

// Reed-Solomon remainder of `data`, the block's error correction bytes.
static void pdui_qr_ecc_block(const uint8_t* data, int len, uint8_t* out, int ecc) {
    uint8_t gen[PDUI_QR_MAX_ECC] = { 0 };
    gen[ecc - 1] = 1;
    uint8_t root = 1;
    for (int i = 0; i < ecc; i++) {
        for (int j = 0; j < ecc; j++) {
            gen[j] = pdui_gf_mul(gen[j], root);

            if (j + 1 < ecc)
                gen[j] ^= gen[j + 1];
        }
        root = pdui_gf_mul(root, 2);
    }
    memset(out, 0, (size_t)ecc);
    for (int i = 0; i < len; i++) {
        uint8_t factor = data[i] ^ out[0];
        memmove(out, out + 1, (size_t)(ecc - 1));
        out[ecc - 1] = 0;
        for (int j = 0; j < ecc; j++)
            out[j] ^= pdui_gf_mul(gen[j], factor);
    }
}

// Mode, length, text and padding, packed into `count` data codewords.
static void pdui_qr_pack(uint8_t* out, int count, const char* text, int len, int version) {
    // The 4-bit mode shifts everything by half a byte, so the header goes in
    // nibble-aligned: mode, then an 8- or 16-bit length.
    memset(out, 0, (size_t)count);
    int nibble = 0;
#define PDUI_QR_NIBBLE(v)                                                                          \
    do {                                                                                           \
        out[nibble >> 1] |= (uint8_t)(((unsigned)(v) & 15u) << ((nibble & 1) ? 0 : 4));            \
        nibble++;                                                                                  \
    } while (0)
    PDUI_QR_NIBBLE(4); // byte mode

    if (version >= 10) {
        PDUI_QR_NIBBLE(len >> 12);
        PDUI_QR_NIBBLE(len >> 8);
    }
    PDUI_QR_NIBBLE(len >> 4);
    PDUI_QR_NIBBLE(len);
    for (int i = 0; i < len; i++) {
        PDUI_QR_NIBBLE((unsigned char)text[i] >> 4);
        PDUI_QR_NIBBLE((unsigned char)text[i]);
    }
    PDUI_QR_NIBBLE(0); // terminator; lands exactly on a byte boundary
#undef PDUI_QR_NIBBLE
    for (int i = nibble >> 1, pad = 0xEC; i < count; i++, pad ^= 0xEC ^ 0x11)
        out[i] = (uint8_t)pad;
}

// Adds error correction and interleaves the blocks into transmission order.
static void pdui_qr_interleave(const uint8_t* data, uint8_t* out, int version) {
    int total = pdui_qr_total[version - 1];
    int ecc = pdui_qr_ecc[version - 1];
    int blocks = pdui_qr_blocks[version - 1];
    int count = total - ecc * blocks;
    int len = count / blocks; // data per block; the last few have one more
    int short_blocks = blocks - count % blocks;
    uint8_t check[PDUI_QR_MAX_ECC];
    for (int b = 0, start = 0; b < blocks; b++) {
        int is_long = b >= short_blocks;
        for (int i = 0; i < len; i++)
            out[i * blocks + b] = data[start + i];

        if (is_long)
            out[len * blocks + b - short_blocks] = data[start + len];
        pdui_qr_ecc_block(data + start, len + is_long, check, ecc);
        for (int i = 0; i < ecc; i++)
            out[count + i * blocks + b] = check[i];
        start += len + is_long;
    }
}

// Zigzags up and down in two-module columns, from the bottom right.
static void pdui_qr_draw_data(
    PduiQrCode* qr, const PduiQrCode* used, const uint8_t* code, int bytes) {
    int n = qr->size;
    int i = 0;
    for (int right = n - 1; right >= 1; right -= 2) {
        if (right == 6)
            right = 5; // the vertical timing line has its own column
        int up = ((right + 1) & 2) == 0;
        for (int v = 0; v < n; v++) {
            int y = up ? n - 1 - v : v;
            for (int x = right; x > right - 2; x--) {
                if (pdui_qr_get(used, x, y) || i >= bytes * 8)
                    continue;
                pdui_qr_set(qr, x, y, (code[i >> 3] >> (7 - (i & 7))) & 1);
                i++;
            }
        }
    }
}

// ---------------------------------------------------------------------------
// Masking
// ---------------------------------------------------------------------------

static int pdui_qr_mask_bit(int mask, int x, int y) {
    switch (mask) {
    case 0:
        return (x + y) % 2 == 0;
    case 1:
        return y % 2 == 0;
    case 2:
        return x % 3 == 0;
    case 3:
        return (x + y) % 3 == 0;
    case 4:
        return (x / 3 + y / 2) % 2 == 0;
    case 5:
        return x * y % 2 + x * y % 3 == 0;
    case 6:
        return (x * y % 2 + x * y % 3) % 2 == 0;
    default:
        return ((x + y) % 2 + x * y % 3) % 2 == 0;
    }
}

// Applying the same mask twice undoes it.
static void pdui_qr_apply_mask(PduiQrCode* qr, const PduiQrCode* used, int mask) {
    for (int y = 0; y < qr->size; y++) {
        for (int x = 0; x < qr->size; x++) {
            if (!pdui_qr_get(used, x, y) && pdui_qr_mask_bit(mask, x, y))
                pdui_qr_set(qr, x, y, !pdui_qr_get(qr, x, y));
        }
    }
}

// The standard's score for patterns that confuse scanners; lower is better.
static int pdui_qr_penalty(const PduiQrCode* qr) {
    int n = qr->size;
    int score = 0;
    int black = 0;
    for (int axis = 0; axis < 2; axis++) {
        for (int a = 0; a < n; a++) {
            int run = 0;
            int last = -1;
            unsigned history = 0;
            for (int b = 0; b < n; b++) {
                int m = axis ? pdui_qr_get(qr, a, b) : pdui_qr_get(qr, b, a);
                run = (m == last) ? run + 1 : 1;
                last = m;

                if (run == 5)
                    score += 3;
                else if (run > 5)
                    score++;
                // Finder look-alikes: 1011101 with four whites on one side.
                history = ((history << 1) | (unsigned)m) & 0x7FFu;

                if (b >= 10 && (history == 0x5D0u || history == 0x05Du))
                    score += 40;
                black += axis ? 0 : m;
            }
        }
    }
    for (int y = 0; y + 1 < n; y++) {
        for (int x = 0; x + 1 < n; x++) {
            int m = pdui_qr_get(qr, x, y);

            if (m == pdui_qr_get(qr, x + 1, y) && m == pdui_qr_get(qr, x, y + 1)
                && m == pdui_qr_get(qr, x + 1, y + 1))
                score += 3;
        }
    }
    int off = black * 20 - n * n * 10; // distance from half black, in 5% steps

    return score + ((off < 0) ? -off : off) / (n * n) * 10;
}

// ---------------------------------------------------------------------------
// Public API
// ---------------------------------------------------------------------------

int pdui_qr_encode(PduiQrCode* qr, const char* text) {
    memset(qr, 0, sizeof(*qr));
    size_t bytes = (text != NULL) ? strlen(text) : 0;

    if (bytes > PDUI_QR_MAX_TEXT)
        return 0;
    int len = (int)bytes;
    int version = 1;
    int count = 0;
    for (;; version++) {
        count = pdui_qr_total[version - 1] - pdui_qr_ecc[version - 1] * pdui_qr_blocks[version - 1];

        if (len + ((version >= 10) ? 3 : 2) <= count)
            break; // version 10 always fits, given the length check above
    }
    uint8_t data[PDUI_QR_MAX_CODEWORDS];
    uint8_t code[PDUI_QR_MAX_CODEWORDS];
    pdui_qr_pack(data, count, text, len, version);
    pdui_qr_interleave(data, code, version);

    PduiQrCode used;
    memset(&used, 0, sizeof(used));
    qr->size = used.size = 17 + 4 * version;
    pdui_qr_draw_patterns(qr, &used, version);
    pdui_qr_draw_data(qr, &used, code, pdui_qr_total[version - 1]);

    int best = 0;
    int best_score = 0;
    for (int mask = 0; mask < 8; mask++) {
        pdui_qr_apply_mask(qr, &used, mask);
        pdui_qr_draw_format(qr, &used, mask);
        int score = pdui_qr_penalty(qr);

        if (mask == 0 || score < best_score) {
            best = mask;
            best_score = score;
        }
        pdui_qr_apply_mask(qr, &used, mask);
    }
    pdui_qr_apply_mask(qr, &used, best);
    pdui_qr_draw_format(qr, &used, best);

    return 1;
}

static void pdui_qr_paint(PlaydateAPI* pd, PduiRect b, void* userdata) {
    const PduiQrCode* qr = (const PduiQrCode*)userdata;
    int x = pdui_px(b.x);
    int y = pdui_px(b.y);
    int side = (int)((b.width < b.height) ? b.width : b.height);
    pd->graphics->fillRect(x, y, (int)(b.width + 0.5f), (int)(b.height + 0.5f), kColorWhite);

    if (qr == NULL || qr->size == 0)
        return;
    int px = side / (qr->size + 8);

    if (px < 1)
        return;
    x += ((int)b.width - px * qr->size) / 2;
    y += ((int)b.height - px * qr->size) / 2;
    for (int row = 0; row < qr->size; row++) {
        for (int col = 0; col < qr->size;) {
            int run = 0; // one rect per horizontal run of black
            while (col + run < qr->size && pdui_qr_get(qr, col + run, row))
                run++;

            if (run > 0)
                pd->graphics->fillRect(x + col * px, y + row * px, run * px, px, kColorBlack);
            col += run + 1;
        }
    }
}

PduiWidget* pdui_qr_code(PduiArena* arena, const PduiQrCode* qr) {
    return pdui_aspect_ratio(
        arena, 1.0f, pdui_custom_paint(arena, pdui_qr_paint, (void*)(uintptr_t)qr));
}
