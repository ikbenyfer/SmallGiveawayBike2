// Gedeelde functies voor alle shaders (wordt via #include ingevoegd).
const float PI = 3.14159265;

vec2 oct_wrap(vec2 v) { return (1.0 - abs(v.yx)) * vec2(v.x >= 0.0 ? 1.0 : -1.0, v.y >= 0.0 ? 1.0 : -1.0); }

vec2 oct_encode(vec3 n) {
    n /= (abs(n.x) + abs(n.y) + abs(n.z));
    n.xy = n.z >= 0.0 ? n.xy : oct_wrap(n.xy);
    return n.xy;
}

vec3 oct_decode(vec2 e) {
    vec3 n = vec3(e, 1.0 - abs(e.x) - abs(e.y));
    float t = clamp(-n.z, 0.0, 1.0);
    n.x += n.x >= 0.0 ? -t : t;
    n.y += n.y >= 0.0 ? -t : t;
    return normalize(n);
}

vec3 world_from_depth(vec2 uv, float depth, mat4 inv_vp) {
    vec4 p = inv_vp * vec4(uv * 2.0 - 1.0, depth * 2.0 - 1.0, 1.0);
    return p.xyz / p.w;
}

float hash12(vec2 p) {
    vec3 p3 = fract(vec3(p.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}

float ign(vec2 px) { return fract(52.9829189 * fract(dot(px, vec2(0.06711056, 0.00583715)))); }

float vnoise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    float a = hash12(i), b = hash12(i + vec2(1, 0)), c = hash12(i + vec2(0, 1)), d = hash12(i + vec2(1, 1));
    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

float fbm(vec2 p) {
    float s = 0.0, a = 0.5;
    for (int i = 0; i < 4; i++) { s += a * vnoise(p); p *= 2.03; a *= 0.5; }
    return s;
}

// ------------------------------------------------------------------ lucht
// Fysieke atmosfeer (enkelvoudige verstrooiing, Rayleigh + Mie) met een paar stappen langs de kijkstraal,
// plus maan, sterren en een wolkenlaag die meebeweegt met de tijd.
uniform vec3 uSkyZenith;
uniform vec3 uSkyHorizon;
uniform vec3 uGround;
uniform vec3 uSunDir;
uniform vec3 uSunColor;
uniform float uSunSize;
uniform vec3 uMoonDir;
uniform float uCloud;        // bewolking 0..1
uniform float uSkyTime;      // voor wolkenbeweging
uniform float uNightSky;     // 0..1: sterren zichtbaar

const vec3 BR = vec3(5.8e-3, 13.5e-3, 33.1e-3);   // Rayleigh (per km)
const float BM = 21e-3;                            // Mie

float cloud_density(vec2 p) {
    vec2 q = p * 0.0009 + vec2(uSkyTime * 0.004, uSkyTime * 0.0015);
    float n = 0.0, a = 0.5;
    for (int i = 0; i < 5; i++) { n += a * vnoise(q); q *= 2.05; a *= 0.5; }
    return smoothstep(1.0 - uCloud * 0.85 - 0.12, 1.0 - uCloud * 0.85 + 0.25, n + 0.2 * uCloud);
}

vec3 atmosphere(vec3 d, vec3 sun) {
    // optische dikte: hoe lager de straal, hoe meer lucht (benadering van de kromming)
    float mu = max(d.y, 0.0) + 0.06;
    float zR = 8.0 / mu, zM = 1.2 / mu;
    float cs = dot(d, sun);
    float phR = 0.0596831 * (1.0 + cs * cs);
    float g = 0.76;
    float phM = 0.1193662 * (1.0 - g * g) * (1.0 + cs * cs) / ((2.0 + g * g) * pow(1.0 + g * g - 2.0 * g * cs, 1.5));
    float sun_mu = max(sun.y, 0.0) + 0.04;
    vec3 ext_sun = exp(-(BR * 8.0 + BM * 1.2) / sun_mu);
    vec3 ext_view = exp(-(BR * zR + BM * zM));
    vec3 inscatter = (BR * phR * zR + BM * phM * zM) * ext_sun * (1.0 - ext_view) / max(BR * zR + BM * zM, 1e-4);
    return inscatter * 22.0;
}

vec3 sky_color(vec3 d, bool with_sun) {
    float up = clamp(d.y, -1.0, 1.0);
    vec3 sunc = uSunColor / max(max(uSunColor.r, max(uSunColor.g, uSunColor.b)), 1e-3);
    float sun_int = max(max(uSunColor.r, uSunColor.g), uSunColor.b);
    vec3 c;
    if (uSunDir.y > -0.1) c = atmosphere(d, uSunDir) * sun_int * 0.12;
    else c = vec3(0.0);
    // nachtlucht (maanlicht) en het oude verloop als ondergrens
    c = max(c, mix(uSkyHorizon, uSkyZenith, pow(clamp(up, 0.0, 1.0), 0.45)) * 0.9);
    c = mix(c, uGround * 0.6, smoothstep(0.0, -0.08, up));
    float mu = max(dot(d, uSunDir), 0.0);
    if (with_sun) c += uSunColor * 30.0 * smoothstep(cos(uSunSize), cos(uSunSize * 0.7), mu);
    // maan en sterren
    if (with_sun && uNightSky > 0.01 && up > 0.0) {
        float mm = max(dot(d, uMoonDir), 0.0);
        c += vec3(0.9, 0.92, 1.0) * 1.6 * smoothstep(0.99975, 0.9998, mm) * uNightSky;
        c += vec3(0.5, 0.55, 0.7) * 0.05 * pow(mm, 400.0) * uNightSky;
        vec3 sd = d * 300.0;
        float st = hash12(floor(sd.xz + sd.y * 7.0));
        c += vec3(0.8, 0.85, 1.0) * step(0.9975, st) * (0.5 + 0.5 * sin(uSkyTime * 3.0 + st * 50.0)) * 0.12 * uNightSky * smoothstep(0.0, 0.2, up);
    }
    // wolken (vlakke laag op 1500 m)
    if (uCloud > 0.01 && up > 0.0) {
        vec2 cp = d.xz / max(up, 0.03) * 1500.0;
        float dens = cloud_density(cp) * smoothstep(0.0, 0.15, up);
        vec3 lit = (uSunColor * 0.08 * (0.6 + 0.4 * max(uSunDir.y, 0.0)) + mix(uSkyHorizon, uSkyZenith, 0.5) * 0.7);
        vec3 cc = mix(lit, lit * 0.45, dens * uCloud);   // dikke wolken van onderen donkerder
        c = mix(c, cc, dens);
    }
    return c;
}

// schaduw van wolken op de grond (0 = geheel in de schaduw)
float cloud_shadow(vec3 P) {
    if (uCloud < 0.01 || uSunDir.y < 0.02) return 1.0;
    vec2 cp = P.xz + uSunDir.xz / uSunDir.y * (1500.0 - P.y);
    return 1.0 - 0.75 * cloud_density(cp);
}
