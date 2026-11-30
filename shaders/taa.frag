#version 330 core
// Temporal anti-aliasing: elk frame wordt het beeld een fractie van een pixel verschoven (jitter);
// het nieuwe beeld wordt gemengd met de vorige frames (herprojectie via de diepte), en de geschiedenis
// wordt begrensd door de kleuren rond de pixel (geen spookbeelden).
in vec2 vUv;
uniform sampler2D uCur;
uniform sampler2D uHist;
uniform sampler2D uDepth;
uniform mat4 uInvViewProj;     // huidig (met jitter)
uniform mat4 uPrevViewProj;    // vorig (zonder jitter)
uniform vec2 uTexel;
uniform float uReset;
out vec4 oColor;

vec3 rgb2ycocg(vec3 c) { return vec3(0.25 * c.r + 0.5 * c.g + 0.25 * c.b, 0.5 * c.r - 0.5 * c.b, -0.25 * c.r + 0.5 * c.g - 0.25 * c.b); }
vec3 ycocg2rgb(vec3 c) { return vec3(c.x + c.y - c.z, c.x + c.z, c.x - c.y - c.z); }
// in een "getonemapt" bereik middelen voorkomt flikkerende felle pixels
vec3 tm(vec3 c) { return c / (1.0 + max(c.r, max(c.g, c.b))); }
vec3 itm(vec3 c) { return c / max(1.0 - max(c.r, max(c.g, c.b)), 1e-3); }

void main() {
    vec3 cur = tm(texture(uCur, vUv).rgb);
    // dichtstbijzijnde diepte in 3x3 (randen bewegen goed mee)
    float d = 1.0;
    vec3 m1 = vec3(0.0), m2 = vec3(0.0);
    for (int y = -1; y <= 1; y++)
        for (int x = -1; x <= 1; x++) {
            vec2 o = vec2(x, y) * uTexel;
            d = min(d, texture(uDepth, vUv + o).r);
            vec3 c = rgb2ycocg(tm(texture(uCur, vUv + o).rgb));
            m1 += c;
            m2 += c * c;
        }
    vec4 wp = uInvViewProj * vec4(vUv * 2.0 - 1.0, d * 2.0 - 1.0, 1.0);
    wp /= wp.w;
    vec4 pc = uPrevViewProj * wp;
    vec2 puv = pc.xy / pc.w * 0.5 + 0.5;
    if (uReset > 0.5 || any(lessThan(puv, vec2(0.0))) || any(greaterThan(puv, vec2(1.0)))) {
        oColor = vec4(itm(cur), 1.0);
        return;
    }
    vec3 hist = rgb2ycocg(tm(texture(uHist, puv).rgb));
    // variantie-begrenzing
    vec3 mu = m1 / 9.0;
    vec3 sigma = sqrt(max(m2 / 9.0 - mu * mu, 0.0));
    vec3 lo = mu - sigma * 1.25, hi = mu + sigma * 1.25;
    hist = clamp(hist, lo, hi);
    // snelle beweging = minder geschiedenis
    float motion = length((puv - vUv) / uTexel);
    float a = mix(0.08, 0.25, clamp(motion / 30.0, 0.0, 1.0));
    vec3 res = mix(hist, rgb2ycocg(cur), a);
    oColor = vec4(itm(ycocg2rgb(res)), 1.0);
}
