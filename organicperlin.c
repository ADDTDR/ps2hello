#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <stdint.h>

#define WIDTH 800
#define HEIGHT 800

// --- PERLIN NOISE STATE STRUCT ---
typedef struct {
    int p[512];
} Perlin2D;

// Initialize and shuffle the permutation table
void init_perlin(Perlin2D *perlin, uint32_t seed) {
    for (int i = 0; i < 256; i++) {
        perlin->p[i] = i;
    }
    
    // Simple LCG pseudo-random number generator for cross-platform portability
    uint64_t state = seed;
    for (int i = 255; i > 0; i--) {
        state = state * 6364136223846793005ULL + 1442695040888963407ULL;
        int j = (int)(state % (i + 1));
        int temp = perlin->p[i];
        perlin->p[i] = perlin->p[j];
        perlin->p[j] = temp;
    }
    
    // Duplicate the array to easily handle indexing overflows
    for (int i = 0; i < 256; i++) {
        perlin->p[256 + i] = perlin->p[i];
    }
}

// Ken Perlin's modern smoothstep curve: 6t^5 - 15t^4 + 10t^3
inline double fade(double t) { 
    return t * t * t * (t * (t * 6.0 - 15.0) + 10.0); 
}

inline double lerp(double t, double a, double b) { 
    return a + t * (b - a); 
}

double grad(int hash, double x, double y) {
    int h = hash & 7;
    double u = (h < 4) ? x : y;
    double v = (h < 4) ? y : x;
    return (((h & 1) == 0) ? u : -u) + (((h & 2) == 0) ? v : -v);
}

double noise2d(Perlin2D *p, double x, double y) {
    int X = ((int)floor(x)) & 255;
    int Y = ((int)floor(y)) & 255;
    
    double xf = x - floor(x);
    double yf = y - floor(y);
    
    double u = fade(xf);
    double v = fade(yf);
    
    int aa = p->p[p->p[X] + Y];
    int ab = p->p[p->p[X] + Y + 1];
    int ba = p->p[p->p[X + 1] + Y];
    int bb = p->p[p->p[X + 1] + Y + 1];
    
    return lerp(v,
        lerp(u, grad(aa, xf, yf),     grad(ba, xf - 1.0, yf)),
        lerp(u, grad(ab, xf, yf - 1.0), grad(bb, xf - 1.0, yf - 1.0))
    );
}

double ridged_noise(Perlin2D *p, double x, double y) {
    return 1.0 - fabs(noise2d(p, x, y));
}

double fbm_ridged(Perlin2D *p, double x, double y, int octaves, double persistence, double lacunarity) {
    double total = 0.0;
    double amplitude = 1.0;
    double frequency = 1.0;
    double max_value = 0.0;
    
    for (int i = 0; i < octaves; i++) {
        total += ridged_noise(p, x * frequency, y * frequency) * amplitude;
        max_value += amplitude;
        amplitude *= persistence;
        frequency *= lacunarity;
    }
    return total / max_value;
}

// Domain Warping function to curl and twist the coordinate grid
double warped_noise(Perlin2D *p, double x, double y) {
    double qx = fbm_ridged(p, x, y, 4, 0.5, 2.0);
    double qy = fbm_ridged(p, x + 5.2, y + 1.3, 4, 0.5, 2.0);
    
    double warp_strength = 2.5;
    return fbm_ridged(p, x + warp_strength * qx, y + warp_strength * qy, 5, 0.55, 2.1);
}

void render_3d_organic_surface(uint32_t seed) {
    double scale = 200.0;
    double bump_height = 25.0;
    
    // Light Source Vector pointing from top-left-above (-1, -1, 1.5)
    double lx = -1.0, ly = -1.0, lz = 1.5;
    double l_len = sqrt(lx*lx + ly*ly + lz*lz);
    lx /= l_len; ly /= l_len; lz /= l_len;
    
    Perlin2D perlin;
    init_perlin(&perlin, seed);
    
    printf("Generating heightmap vectors...\n");
    
    // Allocate 2D buffer array on heap for cross-pixel slope checks
    double **h_map = (double **)malloc(HEIGHT * sizeof(double *));
    for (int i = 0; i < HEIGHT; i++) {
        h_map[i] = (double *)malloc(WIDTH * sizeof(double));
    }
    
    for (int y = 0; y < HEIGHT; y++) {
        for (int x = 0; x < WIDTH; x++) {
            double nx = (double)x / scale;
            double ny = (double)y / scale;
            h_map[y][x] = pow(warped_noise(&perlin, nx, ny), 1.3) * bump_height;
        }
    }
    
    // Open binary PPM file stream
    FILE *f = fopen("3d_organic_tissue.ppm", "wb");
    if (!f) {
        printf("Error: Could not open output file.\n");
        return;
    }
    
    // Write Netpbm binary format header (P6, Width, Height, Max Color Range)
    fprintf(f, "P6\n%d %d\n255\n", WIDTH, HEIGHT);
    
    printf("Computing 3D light vectors and writing pixels...\n");
    
    for (int y = 0; y < HEIGHT; y++) {
        for (int x = 0; x < WIDTH; x++) {
            int xp = (x + 1 >= WIDTH) ? WIDTH - 1 : x + 1;
            int xm = (x - 1 < 0) ? 0 : x - 1;
            int yp = (y + 1 >= HEIGHT) ? HEIGHT - 1 : y + 1;
            int ym = (y - 1 < 0) ? 0 : y - 1;
            
            // Central differences derivative slopes
            double dzdx = (h_map[y][xp] - h_map[y][xm]) / 2.0;
            double dzdy = (h_map[yp][x] - h_map[ym][x]) / 2.0;
            
            // Surface normal calculation
            double nx = -dzdx;
            double ny = -dzdy;
            double nz = 1.0;
            double n_len = sqrt(nx*nx + ny*ny + nz*nz);
            nx /= n_len; ny /= n_len; nz /= n_len;
            
            // Lambertian light check
            double intensity = nx*lx + ny*ly + nz*lz;
            if (intensity < 0.0) intensity = 0.0;
            
            // Blinn-phong specular glossiness
            double specular = pow(intensity, 16.0) * 0.4;
            
            double norm_h = h_map[y][x] / bump_height;
            double r_base = lerp(norm_h, 40.0, 220.0);
            double g_base = lerp(norm_h, 5.0, 25.0);
            double b_base = lerp(norm_h, 10.0, 35.0);
            
            double r = r_base * intensity + (specular * 255.0);
            double g = g_base * intensity + (specular * 255.0);
            double b = b_base * intensity + (specular * 255.0);
            
            uint8_t pixel[3];
            pixel[0] = (r > 255.0) ? 255 : (uint8_t)r;
            pixel[1] = (g > 255.0) ? 255 : (uint8_t)g;
            pixel[2] = (b > 255.0) ? 255 : (uint8_t)b;
            
            fwrite(pixel, 1, 3, f);
        }
    }
    
    fclose(f);
    
    // Free memory
    for (int i = 0; i < HEIGHT; i++) free(h_map[i]);
    free(h_map);
    
    printf("Success! Saved rendered map to: 3d_organic_tissue.ppm\n");
}

int main() {
    render_3d_organic_surface(1337);
    return 0;
}
