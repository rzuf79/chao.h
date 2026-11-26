#ifndef CHAO_NOISE_H
#define CHAO_NOISE_H

#include <math.h>
#include <stdint.h>

static const int noise_permutations[256] = {
    151, 160, 137, 91, 90, 15, 131, 13, 201, 95, 96, 53, 194, 233, 7, 225,
    140, 36, 103, 30, 69, 142, 8, 99, 37, 240, 21, 10, 23, 190, 6, 148, 247, 120, 234, 75,
    0, 26, 197, 62, 94, 252, 219, 203, 117, 35, 11, 32, 57, 177, 33, 88, 237, 149, 56, 87,
    174, 20, 125, 136, 171, 168, 68, 175, 74, 165, 71, 134, 139, 48, 27, 166, 77, 146, 158, 231,
    83, 111, 229, 122, 60, 211, 133, 230, 220, 105, 92, 41, 55, 46, 245, 40, 244, 102, 143, 54,
    65, 25, 63, 161, 1, 216, 80, 73, 209, 76, 132, 187, 208, 89, 18, 169, 200, 196, 135, 130,
    116, 188, 159, 86, 164, 100, 109, 198, 173, 186, 3, 64, 52, 217, 226, 250, 124, 123, 5, 202,
    38, 147, 118, 126, 255, 82, 85, 212, 207, 206, 59, 227, 47, 16, 58, 17, 182, 189, 28, 42,
    223, 183, 170, 213, 119, 248, 152, 2, 44, 154, 163, 70, 221, 153, 101, 155, 167, 43, 172, 9,
    129, 22, 39, 253, 19, 98, 108, 110, 79, 113, 224, 232, 178, 185, 112, 104, 218, 246, 97, 228,
    251, 34, 242, 193, 238, 210, 144, 12, 191, 179, 162, 241, 81, 51, 145, 235, 249, 14, 239, 107,
    49, 192, 214, 31, 181, 199, 106, 157, 184, 84, 204, 176, 115, 121, 50, 45, 127, 4, 150, 254,
    138, 236, 205, 93, 222, 114, 67, 29, 24, 72, 243, 141, 128, 195, 78, 66, 215, 61, 156, 180
};

// A well-mixed 32-bit hash of an integer grid cell, for per-tile variation that stays the same
// every run (colour jitter, which prop goes where). Use different seeds for unrelated uses.
static inline uint32_t noise_hash2i(int x, int y, uint32_t seed) {
    uint32_t h = ((uint32_t)x * 73856093u) ^ ((uint32_t)y * 19349663u) ^ (seed * 83492791u);
    h ^= h >> 13;
    h *= 0x5bd1e995u;
    h ^= h >> 15;
    return h;
}

float noise_fade(float t) {
    return t * t * t * (t * (t * 6 - 15) + 10);
}

float noise_lerp(float t, float a, float b) {
    return a + t * (b - a);
}

float noise_grad(int hash, float x, float y, float z) {
    int h = hash % 16;
    float u = (h < 8) ? x : y;
    float v;
    if (h < 4)
        v = y;
    else if (h == 12 || h == 14)
        v = x;
    else
        v = z;
    float r = (h % 2 == 0) ? u : -u;
    r = (h % 4 == 0) ? (r + v) : (r - v);
    return r;
}

float noise_perlin(float x, float y, float z) {
    int X = ((int)floorf(x)) & 255;
    int Y = ((int)floorf(y)) & 255;
    int Z = ((int)floorf(z)) & 255;

    x -= floorf(x);
    y -= floorf(y);
    z -= floorf(z);

    float u = noise_fade(x);
    float v = noise_fade(y);
    float w = noise_fade(z);

    int A  = noise_permutations[(X)%256] + Y;
    int AA = noise_permutations[(A)%256] + Z;
    int AB = noise_permutations[(A + 1)%256] + Z;
    int B  = noise_permutations[(X + 1)%256] + Y;
    int BA = noise_permutations[(B)%256] + Z;
    int BB = noise_permutations[(B + 1)%256] + Z;

    float lerp1 = noise_lerp(u, noise_grad(noise_permutations[AA%256], x, y, z), noise_grad(noise_permutations[BA%256], x - 1, y, z));
    float lerp2 = noise_lerp(u, noise_grad(noise_permutations[AB%256], x, y - 1, z), noise_grad(noise_permutations[BB%256], x - 1, y - 1, z));
    float lerp3 = noise_lerp(v, lerp1, lerp2);

    float lerp4 = noise_lerp(u, noise_grad(noise_permutations[(AA + 1) % 256], x, y, z - 1), noise_grad(noise_permutations[(BA + 1) % 256], x - 1, y, z - 1));
    float lerp5 = noise_lerp(u, noise_grad(noise_permutations[(AB + 1) % 256], x, y - 1, z - 1), noise_grad(noise_permutations[(BB + 1) % 256], x - 1, y - 1, z - 1));
    float lerp6 = noise_lerp(v, lerp4, lerp5);

    return noise_lerp(w, lerp3, lerp6);
}

float noise_fbm(float x, float y, float z, int octaves, float lacunarity, float gain) {
    float amplitude = 1.0f;
    float frequency = 1.0f;
    float sum = 0.0f;
    for (int i = 0; i <= octaves; i++) {
        sum += amplitude * noise_perlin(x * frequency, y * frequency, z * frequency);
        amplitude *= gain;
        frequency *= lacunarity;
    }
    return sum;
}


#endif // CHAO_NOISE_H