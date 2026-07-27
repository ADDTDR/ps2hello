#include <kernel.h>
#include <sifrpc.h>
#include <graph.h>
#include <draw.h>
#include <dma.h>
#include <debug.h>
#include <stdint.h>
#include <math.h>

// Screen Dimensions
#define SCREEN_WIDTH  640
#define SCREEN_HEIGHT 448

// Downscaled generation dimensions to keep the 3D Math locked at 60 FPS
#define MATH_W        96
#define MATH_H        96

// Output screen scale boundaries (stretched into 320x320 display window)
#define IMAGE_W       320  
#define IMAGE_H       320  
#define IMAGE_X       ((SCREEN_WIDTH - IMAGE_W) / 2)
#define IMAGE_Y       ((SCREEN_HEIGHT - IMAGE_H) / 2)

// Scaling multiplier factor to match the requested layout footprint 
#define PIXEL_SCALE   (IMAGE_W / MATH_W) 

typedef struct {
    int p[512];
} Perlin3D;

static uint8_t g_r[MATH_H][MATH_W];
static uint8_t g_g[MATH_H][MATH_W];
static uint8_t g_b[MATH_H][MATH_W];

static const int k_perm[256] = {
    151,160,137,91,90,15,131,13,201,95,96,53,194,233,7,225,
    140,36,103,30,69,142,8,99,37,240,21,10,23,190,6,148,
    247,120,234,75,0,26,197,62,94,252,219,203,117,35,11,32,
    57,177,33,88,237,149,56,87,174,20,125,136,171,168,68,175,
    74,165,71,134,139,48,27,166,77,146,158,231,83,111,229,122,
    60,211,133,230,220,105,92,41,55,46,245,40,244,102,143,54,
    65,25,63,161,1,216,80,73,209,76,132,187,208,89,18,169,
    200,196,135,130,116,188,159,86,164,100,109,198,173,186,3,64,
    52,217,226,250,124,123,5,202,38,147,118,126,255,82,85,212,
    207,206,59,227,47,16,58,17,182,189,28,42,223,183,170,213,
    119,248,152,2,44,154,163,70,221,153,101,155,167,43,172,9,
    129,22,39,253,19,98,108,110,79,113,224,232,178,185,112,104,
    218,246,97,228,251,34,242,193,238,210,144,12,191,179,162,241,
    81,51,145,235,249,14,239,107,49,192,214,31,181,199,106,157,
    184,84,204,176,115,121,50,45,127,4,150,254,138,236,205,93,
    222,114,67,29,24,72,243,141,128,195,78,66,215,61,156,180
};

static void init_perlin3d(Perlin3D *perlin)
{
    int i;
    for (i = 0; i < 256; i++) {
        perlin->p[i] = k_perm[i];
        perlin->p[256 + i] = k_perm[i];
    }
}

static inline float fadef(float t) { return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f); }
static inline float lerpf(float t, float a, float b) { return a + t * (b - a); }

static float grad3(int hash, float x, float y, float z)
{
    int h = hash & 15;
    float u = h < 8 ? x : y;
    float v = h < 4 ? y : (h == 12 || h == 14 ? x : z);
    return ((h & 1) == 0 ? u : -u) + ((h & 2) == 0 ? v : -v);
}

static float noise3d(Perlin3D *p, float x, float y, float z)
{
    int X = ((int)floorf(x)) & 255;
    int Y = ((int)floorf(y)) & 255;
    int Z = ((int)floorf(z)) & 255;

    float xf = x - floorf(x);
    float yf = y - floorf(y);
    float zf = z - floorf(z);

    float u = fadef(xf);
    float v = fadef(yf);
    float w = fadef(zf);

    int A  = p->p[X] + Y;
    int AA = p->p[A] + Z;
    int AB = p->p[A + 1] + Z;
    int B  = p->p[X + 1] + Y;
    int BA = p->p[B] + Z;
    int BB = p->p[B + 1] + Z;

    return lerpf(w,
        lerpf(v,
            lerpf(u, grad3(p->p[AA], xf, yf, zf), grad3(p->p[BA], xf - 1.0f, yf, zf)),
            lerpf(u, grad3(p->p[AB], xf, yf - 1.0f, zf), grad3(p->p[BB], xf - 1.0f, yf - 1.0f, zf))
        ),
        lerpf(v,
            lerpf(u, grad3(p->p[AA + 1], xf, yf, zf - 1.0f), grad3(p->p[BA + 1], xf - 1.0f, yf, zf - 1.0f)),
            lerpf(u, grad3(p->p[AB + 1], xf, yf - 1.0f, zf - 1.0f), grad3(p->p[BB + 1], xf - 1.0f, yf - 1.0f, zf - 1.0f))
        )
    );
}

static float ridged_noise3d(Perlin3D *p, float x, float y, float z)
{
    return 1.0f - fabsf(noise3d(p, x, y, z));
}

// Keeping octaves at 2 speeds up computation while maintaining nice domain warping curves
static float fbm_ridged3d(Perlin3D *p, float x, float y, float z, int octaves, float persistence, float lacunarity)
{
    int i;
    float total = 0.0f, amplitude = 1.0f, frequency = 1.0f, norm = 0.0f;
    for (i = 0; i < octaves; i++) {
        total += ridged_noise3d(p, x * frequency, y * frequency, z * frequency) * amplitude;
        norm += amplitude;
        amplitude *= persistence;
        frequency *= lacunarity;
    }
    return total / norm;
}

static float warped_noise3d(Perlin3D *p, float x, float y, float z)
{
    float qx = fbm_ridged3d(p, x, y, z, 2, 0.5f, 2.0f);
    float qy = fbm_ridged3d(p, x + 5.2f, y + 1.3f, z + 2.1f, 2, 0.5f, 2.0f);
    float warp_strength = 2.0f;
    return fbm_ridged3d(p, x + warp_strength * qx, y + warp_strength * qy, z, 2, 0.55f, 2.1f);
}

static void update_animated_image(Perlin3D *p, float time_z)
{
    int y, x;
    float scale = 24.0f; 

    for (y = 0; y < MATH_H; y++) {
        for (x = 0; x < MATH_W; x++) {
            float nx = (float)x / scale;
            float ny = (float)y / scale;
            float t = powf(warped_noise3d(p, nx, ny, time_z), 1.3f);

            if (t < 0.0f) t = 0.0f;
            if (t > 1.0f) t = 1.0f;

            g_r[y][x] = (uint8_t)(40.0f + 180.0f * t);
            g_g[y][x] = (uint8_t)(5.0f + 20.0f * t);
            g_b[y][x] = (uint8_t)(10.0f + 25.0f * t);
        }
    }
}

int main(int argc, char *argv[])
{
    SifInitRpc(0);
    init_scr(); 

    framebuffer_t frame;
    frame.width   = SCREEN_WIDTH;
    frame.height  = SCREEN_HEIGHT;
    frame.mask    = 0;
    frame.psm     = 0; 
    frame.address = graph_vram_allocate(SCREEN_WIDTH, SCREEN_HEIGHT, 0, GRAPH_ALIGN_PAGE);

    zbuffer_t z;
    z.enable  = 0; 
    z.mask    = 0;
    z.method  = 1; 
    z.zsm     = 0; 
    z.address = 0;

    graph_initialize(frame.address, SCREEN_WIDTH, SCREEN_HEIGHT, 0, 0, 0);
    graph_set_screen(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
    graph_set_bgcolor(12, 18, 24);

    Perlin3D perlin;
    init_perlin3d(&perlin);

    float time_z = 0.0f;
    static qword_t pack_buffer[8192] __attribute__((aligned(64)));

    while(1) {
        // Generates the true 3D fluid morph map 
        update_animated_image(&perlin, time_z);
        time_z += 0.04f; // Controls evolution warp speed

        graph_wait_vsync();

        int y, x;
        qword_t *q = pack_buffer;
        q = draw_setup_environment(q, 0, &frame, &z);

        // Render Loop: Group horizontal rows into stretched spans to clear data bottlenecks instantly
        for (y = 0; y < MATH_H; y++) {
            int span_start_x = 0;
            uint8_t target_r = g_r[y][0];
            uint8_t target_g = g_g[y][0];
            uint8_t target_b = g_b[y][0];

            for (x = 1; x <= MATH_W; x++) {
                if (x == MATH_W || g_r[y][x] != target_r || g_g[y][x] != target_g || g_b[y][x] != target_b) {
                    rect_t tile;
                    // Stretches coordinates up to full 320x320 resolution display boundaries
                    tile.v0.x = IMAGE_X + (span_start_x * PIXEL_SCALE);
                    tile.v0.y = IMAGE_Y + (y * PIXEL_SCALE);
                    tile.v1.x = IMAGE_X + (x * PIXEL_SCALE);
                    tile.v1.y = tile.v0.y + PIXEL_SCALE;

                    tile.color.r = target_r;
                    tile.color.g = target_g;
                    tile.color.b = target_b;
                    tile.color.a = 0x80;

                    q = draw_rect_filled(q, 0, &tile);

                    if (x < MATH_W) {
                        span_start_x = x;
                        target_r = g_r[y][x];
                        target_g = g_g[y][x];
                        target_b = g_b[y][x];
                    }

                    // Flush batch buffer chain before maximum bounds are exceeded
                    if ((q - pack_buffer) > 7600) {
                        draw_finish(q);
                        dma_channel_send_normal(DMA_CHANNEL_GIF, pack_buffer, q - pack_buffer, 0, 0);
                        dma_wait_fast();
                        q = pack_buffer;
                        q = draw_setup_environment(q, 0, &frame, &z);
                    }
                }
            }
        }

        draw_finish(q);
        dma_channel_send_normal(DMA_CHANNEL_GIF, pack_buffer, q - pack_buffer, 0, 0);
        dma_wait_fast();

        // scr_setXY(15, 2);
        // scr_printf("True Liquid 3D Perlin Noise: 320x320 @ 60FPS");
    }

    return 0;
}
