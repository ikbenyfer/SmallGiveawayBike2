#version 330 core
// Temporal anti-aliasing: elk frame wordt het beeld een fractie van een pixel verschoven (jitter);
// het nieuwe beeld wordt gemengd met de vorige frames.
//  - Stilstaande wereld: herprojectie via de diepte en de camera van het vorige frame.
//  - Bewegende objecten (mensen, auto's; vlag in de G-buffer): die bewegen niet met de wereld mee
//    (je eigen auto rijdt met de camera mee), dus daar geen camera-herprojectie maar het vorige beeld
//    op dezelfde plek, strak begrensd en met meer van het nieuwe frame. Zo geen spookbeelden of
//    "verkleurende pixels" bij hard rijden.
//  - Geschiedenis met Catmull-Rom (scherper dan bilineair) en begrenzing door te knippen naar het
//    kleurgebied rond de pixel (YCoCg), niet door hard af te kappen.
in vec2 vUv;
uniform sampler2D uCur;
uniform sampler2D uHist;
uniform sampler2D uDepth;
uniform sampler2D uMat;        // b = 1: bewegend object
uniform mat4 uInvViewProj;     // huidig (met jitter)
uniform mat4 uPrevViewProj;    // vorig (zonder jitter)
uniform vec2 uTexel;
uniform float uReset;
out vec4 oColor;

vec3 rgb2ycocg(vec3 c) { return vec3(0.25 * c.r + 0.5 * c.g + 0.25 * c.b, 0.5 * c.r - 0.5 * c.b, -0.25 * c.r + 0.5 * c.g - 0.25 * c.b); }
vec3 ycocg2rgb(vec3 c) { return vec3(c.x + c.y - c.z, c.x + c.z, c.x - c.y - c.z); }
vec3 tm(vec3 c) { return c / (1.0 + max(c.r, max(c.g, c.b))); }
vec3 itm(vec3 c) { return c / max(1.0 - max(c.r, max(c.g, c.b)), 1e-3); }

// Catmull-Rom met 5 bilineaire samples
vec3 hist_cr(vec2 uv) {
    vec2 size = 1.0 / uTexel;
    vec2 pos = uv * size;
    vec2 c = floor(pos - 0.5) + 0.5;
    vec2 f = pos - c;
    vec2 w0 = f * (-0.5 + f * (1.0 - 0.5 * f));
    vec2 w1 = 1.0 + f * f * (-2.5 + 1.5 * f);
    vec2 w2 = f * (0.5 + f * (2.0 - 1.5 * f));
    vec2 w3 = f * f * (-0.5 + 0.5 * f);
    vec2 w12 = w1 + w2;
    vec2 t0 = (c - 1.0) * uTexel, t3 = (c + 2.0) * uTexel, t12 = (c + w2 / w12) * uTexel;
    vec3 r = texture(uHist, vec2(t12.x, t0.y)).rgb * (w12.x * w0.y)
           + texture(uHist, vec2(t0.x, t12.y)).rgb * (w0.x * w12.y)
           + texture(uHist, vec2(t12.x, t12.y)).rgb * (w12.x * w12.y)
           + texture(uHist, vec2(t3.x, t12.y)).rgb * (w3.x * w12.y)
           + texture(uHist, vec2(t12.x, t3.y)).rgb * (w12.x * w3.y);
    float wsum = w12.x * w0.y + w0.x * w12.y + w12.x * w12.y + w3.x * w12.y + w12.x * w3.y;
    return max(r / wsum, 0.0);
}

// knippen naar de kleurendoos (richting het midden), in plaats van per kanaal afkappen
vec3 clip_aabb(vec3 h, vec3 mn, vec3 mx) {
    vec3 c = 0.5 * (mx + mn), e = 0.5 * (mx - mn) + 1e-4;
    vec3 v = h - c;
    vec3 a = abs(v / e);
    float m = max(a.x, max(a.y, a.z));
    return m > 1.0 ? c + v / m : h;
}

void main() {
    vec3 cur = tm(max(texture(uCur, vUv).rgb, vec3(0.0)));
    float d = 1.0;
    float dyn = 0.0;
    vec3 m1 = vec3(0.0), m2 = vec3(0.0), mn = vec3(1e9), mx = vec3(-1e9);
    for (int y = -1; y <= 1; y++)
        for (int x = -1; x <= 1; x++) {
            vec2 o = vec2(x, y) * uTexel;
            d = min(d, texture(uDepth, vUv + o).r);
            dyn = max(dyn, step(0.75, texture(uMat, vUv + o).b));
            vec3 c = rgb2ycocg(tm(texture(uCur, vUv + o).rgb));
            m1 += c; m2 += c * c;
            mn = min(mn, c); mx = max(mx, c);
        }
    vec2 puv = vUv;
    if (dyn < 0.5) {   // stilstaande wereld: herprojecteren
        vec4 wp = uInvViewProj * vec4(vUv * 2.0 - 1.0, d * 2.0 - 1.0, 1.0);
        wp /= wp.w;
        vec4 pc = uPrevViewProj * wp;
        puv = pc.xy / pc.w * 0.5 + 0.5;
    }
    if (uReset > 0.5 || any(lessThan(puv, vec2(0.0))) || any(greaterThan(puv, vec2(1.0)))) {
        oColor = vec4(itm(cur), 1.0);
        return;
    }
    vec3 hist = rgb2ycocg(tm(hist_cr(puv)));
    vec3 mu = m1 / 9.0;
    vec3 sigma = sqrt(max(m2 / 9.0 - mu * mu, 0.0));
    float g = dyn > 0.5 ? 0.9 : 1.25;
    vec3 lo = max(mn, mu - sigma * g), hi = min(mx, mu + sigma * g);
    hist = clip_aabb(hist, lo, hi);
    float motion = length((puv - vUv) / uTexel);
    float a = dyn > 0.5 ? 0.3 : mix(0.07, 0.2, clamp(motion / 24.0, 0.0, 1.0));
    // minder flikkeren: bij een groot verschil in helderheid iets meer van het nieuwe frame
    vec3 cy = rgb2ycocg(cur);
    float lc = cy.x, lh = hist.x;
    a *= mix(1.0, 0.6, clamp(1.0 - abs(lc - lh) / max(max(lc, lh), 0.2), 0.0, 1.0));
    vec3 res = mix(hist, cy, a);
    vec3 outc = clamp(ycocg2rgb(res), vec3(0.0), vec3(0.995));   // binnen het getonemapte bereik blijven (geen uitschieters)
    if (any(isnan(outc))) outc = clamp(cur, vec3(0.0), vec3(0.995));
    oColor = vec4(itm(outc), 1.0);
}
