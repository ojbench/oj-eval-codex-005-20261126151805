#ifndef QOI_FORMAT_CODEC_QOI_H_
#define QOI_FORMAT_CODEC_QOI_H_

#include "utils.h"

constexpr uint8_t QOI_OP_INDEX_TAG = 0x00;
constexpr uint8_t QOI_OP_DIFF_TAG  = 0x40;
constexpr uint8_t QOI_OP_LUMA_TAG  = 0x80;
constexpr uint8_t QOI_OP_RUN_TAG   = 0xc0; 
constexpr uint8_t QOI_OP_RGB_TAG   = 0xfe;
constexpr uint8_t QOI_OP_RGBA_TAG  = 0xff;
constexpr uint8_t QOI_PADDING[8] = {0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u};
constexpr uint8_t QOI_MASK_2 = 0xc0;

/**
 * @brief encode the raw pixel data of an image to qoi format.
 *
 * @param[in] width image width in pixels
 * @param[in] height image height in pixels
 * @param[in] channels number of color channels, 3 = RGB, 4 = RGBA
 * @param[in] colorspace image color space, 0 = sRGB with linear alpha, 1 = all channels linear
 *
 * @return bool true if it is a valid qoi format image, false otherwise
 */
bool QoiEncode(uint32_t width, uint32_t height, uint8_t channels, uint8_t colorspace = 0);

/**
 * @brief decode the qoi format of an image to raw pixel data
 *
 * @param[out] width image width in pixels
 * @param[out] height image height in pixels
 * @param[out] channels number of color channels, 3 = RGB, 4 = RGBA
 * @param[out] colorspace image color space, 0 = sRGB with linear alpha, 1 = all channels linear
 *
 * @return bool true if it is a valid qoi format image, false otherwise
 */
bool QoiDecode(uint32_t &width, uint32_t &height, uint8_t &channels, uint8_t &colorspace);


bool QoiEncode(uint32_t width, uint32_t height, uint8_t channels, uint8_t colorspace) {
    if (width == 0 || height == 0 || (channels != 3 && channels != 4) || colorspace > 1) {
        return false;
    }
    // The supplied byte reader assumes a byte is available.
    auto read = []() -> uint8_t {
        if (std::cin.rdbuf()->sgetc() == std::char_traits<char>::eof()) {
            std::cin.setstate(std::ios::failbit);
            return 0;
        }
        return QoiReadU8();
    };

    // qoi-header part

    // write magic bytes "qoif"
    QoiWriteChar('q');
    QoiWriteChar('o');
    QoiWriteChar('i');
    QoiWriteChar('f');
    // write image width
    QoiWriteU32(width);
    // write image height
    QoiWriteU32(height);
    // write channel number
    QoiWriteU8(channels);
    // write color space specifier
    QoiWriteU8(colorspace);

    /* qoi-data part */
    int run = 0;
    const uint64_t px_num = uint64_t(width) * height;

    uint8_t history[64][4];
    memset(history, 0, sizeof(history));

    uint8_t r, g, b, a;
    a = 255u;
    uint8_t pre_r, pre_g, pre_b, pre_a;
    pre_r = 0u;
    pre_g = 0u;
    pre_b = 0u;
    pre_a = 255u;

    for (uint64_t i = 0; i < px_num; ++i) {
        r = read();
        g = read();
        b = read();
        if (channels == 4) a = read();
        if (!std::cin) return false;

        if (r == pre_r && g == pre_g && b == pre_b && a == pre_a) {
            if (++run == 62 || i + 1 == px_num) {
                QoiWriteU8(QOI_OP_RUN_TAG | (run - 1));
                run = 0;
            }
        } else {
            if (run != 0) {
                QoiWriteU8(QOI_OP_RUN_TAG | (run - 1));
                run = 0;
            }
            const int index = QoiColorHash(r, g, b, a);
            if (history[index][0] == r && history[index][1] == g &&
                history[index][2] == b && history[index][3] == a) {
                QoiWriteU8(QOI_OP_INDEX_TAG | index);
            } else {
                history[index][0] = r;
                history[index][1] = g;
                history[index][2] = b;
                history[index][3] = a;
                if (a != pre_a) {
                    QoiWriteU8(QOI_OP_RGBA_TAG);
                    QoiWriteU8(r);
                    QoiWriteU8(g);
                    QoiWriteU8(b);
                    QoiWriteU8(a);
                } else {
                    // QOI differences wrap modulo 256, including across 0/255.
                    const int dr = ((int(r) - pre_r + 128) & 255) - 128;
                    const int dg = ((int(g) - pre_g + 128) & 255) - 128;
                    const int db = ((int(b) - pre_b + 128) & 255) - 128;
                    const int dr_dg = dr - dg;
                    const int db_dg = db - dg;
                    if (dr >= -2 && dr <= 1 && dg >= -2 && dg <= 1 && db >= -2 && db <= 1) {
                        QoiWriteU8(QOI_OP_DIFF_TAG | ((dr + 2) << 4) | ((dg + 2) << 2) | (db + 2));
                    } else if (dg >= -32 && dg <= 31 && dr_dg >= -8 && dr_dg <= 7 &&
                               db_dg >= -8 && db_dg <= 7) {
                        QoiWriteU8(QOI_OP_LUMA_TAG | (dg + 32));
                        QoiWriteU8(((dr_dg + 8) << 4) | (db_dg + 8));
                    } else {
                        QoiWriteU8(QOI_OP_RGB_TAG);
                        QoiWriteU8(r);
                        QoiWriteU8(g);
                        QoiWriteU8(b);
                    }
                }
            }
        }

        pre_r = r;
        pre_g = g;
        pre_b = b;
        pre_a = a;
    }

    // qoi-padding part
    for (uint8_t byte : QOI_PADDING) {
        QoiWriteU8(byte);
    }

    return bool(std::cout);
}

bool QoiDecode(uint32_t &width, uint32_t &height, uint8_t &channels, uint8_t &colorspace) {
    auto read = []() -> uint8_t {
        if (std::cin.rdbuf()->sgetc() == std::char_traits<char>::eof()) {
            std::cin.setstate(std::ios::failbit);
            return 0;
        }
        return QoiReadU8();
    };

    char c1 = read();
    char c2 = read();
    char c3 = read();
    char c4 = read();
    if (c1 != 'q' || c2 != 'o' || c3 != 'i' || c4 != 'f') {
        return false;
    }

    // read image width
    width = 0;
    for (int i = 0; i < 4; ++i) width = (width << 8) | read();
    // read image height
    height = 0;
    for (int i = 0; i < 4; ++i) height = (height << 8) | read();
    // read channel number
    channels = read();
    // read color space specifier
    colorspace = read();
    if (!std::cin || width == 0 || height == 0 ||
        (channels != 3 && channels != 4) || colorspace > 1) return false;

    int run = 0;
    const uint64_t px_num = uint64_t(width) * height;

    uint8_t history[64][4];
    memset(history, 0, sizeof(history));

    uint8_t r = 0, g = 0, b = 0, a = 255;

    for (uint64_t i = 0; i < px_num; ++i) {

        if (run != 0) {
            --run;
        } else {
            const uint8_t tag = read();
            if (tag == QOI_OP_RGB_TAG || tag == QOI_OP_RGBA_TAG) {
                r = read();
                g = read();
                b = read();
                if (tag == QOI_OP_RGBA_TAG) a = read();
            } else if ((tag & QOI_MASK_2) == QOI_OP_INDEX_TAG) {
                const int index = tag & 63;
                r = history[index][0];
                g = history[index][1];
                b = history[index][2];
                a = history[index][3];
            } else if ((tag & QOI_MASK_2) == QOI_OP_DIFF_TAG) {
                r = uint8_t(r + ((tag >> 4) & 3) - 2);
                g = uint8_t(g + ((tag >> 2) & 3) - 2);
                b = uint8_t(b + (tag & 3) - 2);
            } else if ((tag & QOI_MASK_2) == QOI_OP_LUMA_TAG) {
                const uint8_t second = read();
                const int dg = (tag & 63) - 32;
                r = uint8_t(r + dg + (second >> 4) - 8);
                g = uint8_t(g + dg);
                b = uint8_t(b + dg + (second & 15) - 8);
            } else {
                run = tag & 63;
                if (uint64_t(run) >= px_num - i) return false;
            }
            if (!std::cin) return false;
            const int index = QoiColorHash(r, g, b, a);
            history[index][0] = r;
            history[index][1] = g;
            history[index][2] = b;
            history[index][3] = a;
        }

        QoiWriteU8(r);
        QoiWriteU8(g);
        QoiWriteU8(b);
        if (channels == 4) QoiWriteU8(a);
    }

    bool valid = true;
    for (uint8_t byte : QOI_PADDING) {
        if (read() != byte) valid = false;
    }

    return valid && bool(std::cin) && bool(std::cout);
}

#endif // QOI_FORMAT_CODEC_QOI_H_
