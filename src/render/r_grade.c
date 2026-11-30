#include "r_grade.h"
#include <math.h>

static float clamp01(float x) { return x < 0 ? 0 : (x > 1 ? 1 : x); }

void grade_build_lut(unsigned char *out, int n) {
    for (int b = 0; b < n; b++)
        for (int g = 0; g < n; g++)
            for (int r = 0; r < n; r++) {
                /* invoer is al gamma-gecodeerd (sRGB-achtig) */
                float c[3] = {(float)r / (n - 1), (float)g / (n - 1), (float)b / (n - 1)};
                float luma = 0.2126f * c[0] + 0.7152f * c[1] + 0.0722f * c[2];
                /* 1. minder verzadiging (vooral in de hooglichten) */
                float sat = 0.80f - 0.12f * luma;
                for (int i = 0; i < 3; i++) c[i] = luma + (c[i] - luma) * sat;
                /* 2. warm: middentonen iets naar oranje, schaduwen een vleugje groenblauw */
                float shadow_w = (1.0f - luma) * (1.0f - luma);
                float mid_w = 4.0f * luma * (1.0f - luma);
                c[0] += 0.035f * mid_w - 0.010f * shadow_w;
                c[1] += 0.012f * mid_w + 0.004f * shadow_w;
                c[2] += -0.030f * mid_w + 0.012f * shadow_w;
                /* 3. zachte S-curve + opgetilde zwarten (film) */
                for (int i = 0; i < 3; i++) {
                    float x = clamp01(c[i]);
                    float s = x * x * (3.0f - 2.0f * x);
                    x = x + (s - x) * 0.35f;
                    x = 0.018f + x * (0.975f - 0.018f);
                    c[i] = x;
                }
                unsigned char *o = out + ((b * n + g) * n + r) * 3;
                for (int i = 0; i < 3; i++) o[i] = (unsigned char)(clamp01(c[i]) * 255.0f + 0.5f);
            }
}
