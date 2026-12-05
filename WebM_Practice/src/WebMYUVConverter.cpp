#include "WebMYUVConverter.h"
#include <emmintrin.h>
#include <cstdint>
#include <cstring>

static unsigned char clampColor(long long value)
{
    // RGB-каналы хранятся в диапазоне одного байта.
    if (value < 0)
        return 0;
    if (value > 255)
        return 255;
    return static_cast<unsigned char>(value);
}

void yuv420ToRGBA(uint width, uint height,
                  const uint8_t *y, const uint8_t *u, const uint8_t *v,
                  unsigned int ystride, unsigned int ustride, unsigned int vstride,
                  unsigned char *out)
{
    // Y задаётся для каждого пикселя, а U и V в формате 4:2:0 — для блока 2x2.
#pragma clang loop vectorize(enable)
    for (uint j = 0; j < height; ++j)
    {
        const uint8_t *yRow = y + j * ystride;
        const uint8_t *uRow = u + (j / 2) * ustride;
        const uint8_t *vRow = v + (j / 2) * vstride;
        unsigned char *outRow = out + j * width * 4;
#pragma clang loop vectorize(enable)
        for (uint i = 0; i < width; ++i)
        {
            const long long Y = yRow[i];
            const long long U = uRow[i / 2] - 128;
            const long long V = vRow[i / 2] - 128;

            // Переводим YUV в RGB по целочисленным коэффициентам и ограничиваем каналы диапазоном 0..255.
            const long long R = (Y * 100000 + 113983 * V) / 100000;
            const long long G = (Y * 100000 - 39465 * U - 58060 * V) / 100000;
            const long long B = (Y * 100000 + 203211 * U) / 100000;

            outRow[i * 4 + 0] = clampColor(R);
            outRow[i * 4 + 1] = clampColor(G);
            outRow[i * 4 + 2] = clampColor(B);
            outRow[i * 4 + 3] = 255;
        }
    }
}

void yuv420AToRGBA(uint width, uint height,
                   const uint8_t *y, const uint8_t *u, const uint8_t *v, const uint8_t *a,
                   unsigned int ystride, unsigned int ustride, unsigned int vstride, unsigned int astride,
                   unsigned char *out)
{
    // Как и выше, но альфа-канал берётся из отдельной плоскости, а не задаётся непрозрачным.
#pragma clang loop vectorize(enable)
    for (uint j = 0; j < height; ++j)
    {
        const uint8_t *yRow = y + j * ystride;
        const uint8_t *uRow = u + (j / 2) * ustride;
        const uint8_t *vRow = v + (j / 2) * vstride;
        const uint8_t *aRow = a + j * astride;
        unsigned char *outRow = out + j * width * 4;
#pragma clang loop vectorize(enable)
        for (uint i = 0; i < width; ++i)
        {
            const long long Y = yRow[i];
            const long long U = uRow[i / 2] - 128;
            const long long V = vRow[i / 2] - 128;

            const long long R = (Y * 100000 + 113983 * V) / 100000;
            const long long G = (Y * 100000 - 39465 * U - 58060 * V) / 100000;
            const long long B = (Y * 100000 + 203211 * U) / 100000;

            outRow[i * 4 + 0] = clampColor(R);
            outRow[i * 4 + 1] = clampColor(G);
            outRow[i * 4 + 2] = clampColor(B);
            outRow[i * 4 + 3] = aRow[i];
        }
    }
}

void yuv420ToRGB(uint width, uint height,
                 const uint8_t *y, const uint8_t *u, const uint8_t *v,
                 unsigned int ystride, unsigned int ustride, unsigned int vstride,
                 unsigned char *out)
{
    // SSE обрабатывает четыре пикселя одновременно; оставшиеся пиксели пойдут через скалярный цикл.
    const __m128i zeroI = _mm_setzero_si128();
    const __m128 zero = _mm_setzero_ps();
    const __m128 max255 = _mm_set1_ps(255.0f);
    const __m128 offset = _mm_set1_ps(128.0f);
    const __m128 rv = _mm_set1_ps(1.13983f);
    const __m128 gu = _mm_set1_ps(0.39465f);
    const __m128 gv = _mm_set1_ps(0.58060f);
    const __m128 bu = _mm_set1_ps(2.03211f);
    const uint simdWidth = width - width % 4;

    for (uint j = 0; j < height; ++j)
    {
        const uint8_t *yRow = y + j * ystride;
        const uint8_t *uRow = u + (j / 2) * ustride;
        const uint8_t *vRow = v + (j / 2) * vstride;
        unsigned char *outRow = out + j * width * 4;

        uint i = 0;
        for (; i < simdWidth; i += 4)
        {
            // Читаем яркость четырёх пикселей и по две общие для них цветовые выборки U и V.
            uint32_t yBytes;
            uint16_t uBytes;
            uint16_t vBytes;
            std::memcpy(&yBytes, yRow + i, sizeof(yBytes));
            std::memcpy(&uBytes, uRow + i / 2, sizeof(uBytes));
            std::memcpy(&vBytes, vRow + i / 2, sizeof(vBytes));

            const __m128i y8 = _mm_cvtsi32_si128(static_cast<int>(yBytes));
            const __m128i y16 = _mm_unpacklo_epi8(y8, zeroI);
            const __m128i y32 = _mm_unpacklo_epi16(y16, zeroI);
            const __m128 Y = _mm_cvtepi32_ps(y32);

            __m128i u8 = _mm_cvtsi32_si128(static_cast<int>(uBytes));
            __m128i v8 = _mm_cvtsi32_si128(static_cast<int>(vBytes));
            u8 = _mm_unpacklo_epi8(u8, u8);
            v8 = _mm_unpacklo_epi8(v8, v8);
            const __m128i u16 = _mm_unpacklo_epi8(u8, zeroI);
            const __m128i v16 = _mm_unpacklo_epi8(v8, zeroI);
            const __m128i u32 = _mm_unpacklo_epi16(u16, zeroI);
            const __m128i v32 = _mm_unpacklo_epi16(v16, zeroI);
            const __m128 U = _mm_sub_ps(_mm_cvtepi32_ps(u32), offset);
            const __m128 V = _mm_sub_ps(_mm_cvtepi32_ps(v32), offset);

            // Выполняем формулы YUV->RGB сразу для четырёх значений в SIMD-регистрах.
            __m128 R = _mm_add_ps(Y, _mm_mul_ps(rv, V));
            __m128 G = _mm_sub_ps(_mm_sub_ps(Y, _mm_mul_ps(gu, U)), _mm_mul_ps(gv, V));
            __m128 B = _mm_add_ps(Y, _mm_mul_ps(bu, U));
            R = _mm_min_ps(_mm_max_ps(R, zero), max255);
            G = _mm_min_ps(_mm_max_ps(G, zero), max255);
            B = _mm_min_ps(_mm_max_ps(B, zero), max255);

            const __m128i red = _mm_cvttps_epi32(R);
            const __m128i green = _mm_cvttps_epi32(G);
            const __m128i blue = _mm_cvttps_epi32(B);
            const __m128i alpha = _mm_set1_epi32(255);
            const __m128i redGreen = _mm_packs_epi32(red, green);
            const __m128i blueAlpha = _mm_packs_epi32(blue, alpha);
            const __m128i redBlue = _mm_unpacklo_epi16(redGreen, blueAlpha);
            const __m128i greenAlpha = _mm_unpackhi_epi16(redGreen, blueAlpha);
            const __m128i firstPixels = _mm_unpacklo_epi16(redBlue, greenAlpha);
            const __m128i lastPixels = _mm_unpackhi_epi16(redBlue, greenAlpha);
            const __m128i rgba = _mm_packus_epi16(firstPixels, lastPixels);
            _mm_storeu_si128(reinterpret_cast<__m128i *>(outRow + i * 4), rgba);
        }

        // Хвост ширины, не кратный четырём, обрабатывается обычными операциями.
        for (; i < width; ++i)
        {
            const float Y = yRow[i];
            const float U = static_cast<float>(uRow[i / 2]) - 128.0f;
            const float V = static_cast<float>(vRow[i / 2]) - 128.0f;

            const float R = Y + 1.13983f * V;
            const float G = Y - 0.39465f * U - 0.58060f * V;
            const float B = Y + 2.03211f * U;

            outRow[i * 4 + 0] = clampColor(static_cast<long long>(R));
            outRow[i * 4 + 1] = clampColor(static_cast<long long>(G));
            outRow[i * 4 + 2] = clampColor(static_cast<long long>(B));
            outRow[i * 4 + 3] = 255;
        }
    }
}

// Y в альфу компоненту буфферов
void yToA(uint width, uint height,
          const uint8_t *a,
          unsigned int ystride,
          unsigned char *out)
{
    // CODE HERE!!!
}

/*

R = Y + 113983 * (V - 128) / 100000;
G = Y - 39465 * (U - 128) / 100000 - 58060 * (V - 128) / 100000;
B = Y + 203211 * (U - 128) / 100000;
Y = 299 * R / 1000 + 587 * G / 1000 + 114 * B / 1000;
U = -14713 * R / 100000 - 28886 * G / 100000 + 436 * B / 1000 + 128;
V = 615 * R / 1000 - 51499 * G / 100000 - 10001 * B / 100000 + 128

Для вычислений лучше домножить на 100000 и потом делить на 100000, чтобы не было потери точности!!!
P.S. Выгоды это не принесло
*/