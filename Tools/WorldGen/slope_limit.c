// Lipschitz envelopes of a heightmap with 8-neighbour chamfer distances.
// lower: largest surface <= h whose slope never exceeds d per cell
// upper: smallest surface >= h with the same limit
#include <math.h>
static void sweep_lower(float* h, int n, float d) {
    const float dd = d * 1.41421356f;
    for (int pass = 0; pass < 2; ++pass) {
        for (int y = 0; y < n; ++y) for (int x = 0; x < n; ++x) {
            float v = h[y*n+x];
            if (x > 0)            v = fminf(v, h[y*n+x-1] + d);
            if (y > 0) {
                v = fminf(v, h[(y-1)*n+x] + d);
                if (x > 0)     v = fminf(v, h[(y-1)*n+x-1] + dd);
                if (x < n-1)   v = fminf(v, h[(y-1)*n+x+1] + dd);
            }
            h[y*n+x] = v;
        }
        for (int y = n-1; y >= 0; --y) for (int x = n-1; x >= 0; --x) {
            float v = h[y*n+x];
            if (x < n-1)          v = fminf(v, h[y*n+x+1] + d);
            if (y < n-1) {
                v = fminf(v, h[(y+1)*n+x] + d);
                if (x > 0)     v = fminf(v, h[(y+1)*n+x-1] + dd);
                if (x < n-1)   v = fminf(v, h[(y+1)*n+x+1] + dd);
            }
            h[y*n+x] = v;
        }
    }
}
void lower_envelope(float* h, int n, float d) { sweep_lower(h, n, d); }
void upper_envelope(float* h, int n, float d) {
    for (int i = 0; i < n*n; ++i) h[i] = -h[i];
    sweep_lower(h, n, d);
    for (int i = 0; i < n*n; ++i) h[i] = -h[i];
}
