#version 330 core
#include "common.glsl"
// Zon/maan met cascaded shadow maps, omgevingslicht, emissie, lucht en mist -> HDR.
in vec2 vUv;

uniform sampler2D uAlbedo;
uniform sampler2D uNormal;
uniform sampler2D uMat;
uniform sampler2D uEmis;
uniform sampler2D uDepth;
uniform sampler2D uAo;              // halve resolutie: r = AO, g = lineaire diepte
uniform sampler2DArrayShadow uShadow;   // vergelijkende sampler (hardware-PCF)
uniform sampler2DArray uShadowRaw;      // zelfde kaart, ruwe diepte (PCSS-blokkers)

uniform mat4 uInvViewProj;
uniform mat4 uView;
uniform vec3 uCamPos;
uniform int uUseAo;

uniform int uCascades;
uniform mat4 uCascadeVP[4];
uniform vec4 uCascadeSplit;         // verre grens (meter, kijkdiepte) per cascade
uniform vec4 uCascadeWidth;         // breedte van de cascade in meter
uniform vec4 uCascadeDepth;         // diepte-bereik van de cascade in meter
uniform float uShadowDist;
uniform float uShadowTexel;         // 1 / resolutie
uniform int uShadowSoft;            // 0 = 4 taps, 1 = 16 taps, 2 = PCSS

uniform vec3 uFogColor;
uniform float uFogDensity;
uniform float uFogFalloff;

out vec4 oColor;

const vec2 POISSON[16] = vec2[](
    vec2(-0.94201624, -0.39906216), vec2(0.94558609, -0.76890725), vec2(-0.09418410, -0.92938870),
    vec2(0.34495938, 0.29387760), vec2(-0.91588581, 0.45771432), vec2(-0.81544232, -0.87912464),
    vec2(-0.38277543, 0.27676845), vec2(0.97484398, 0.75648379), vec2(0.44323325, -0.97511554),
    vec2(0.53742981, -0.47373420), vec2(-0.26496911, -0.41893023), vec2(0.79197514, 0.19090188),
    vec2(-0.24188840, 0.99706507), vec2(-0.81409955, 0.91437590), vec2(0.19984126, 0.78641367),
    vec2(0.14383161, -0.14100790));

// ------------------------------------------------------------------ schaduw
float shadow_cascade(int c, vec3 P, vec3 N, float NoL) {
    // normal offset: verschuif een paar texels langs de normaal (geen "acne", weinig "peter panning")
    float texel_world = uCascadeWidth[c] * uShadowTexel;
    vec3 Po = P + N * texel_world * (1.5 + 2.0 * (1.0 - NoL));
    vec4 lp = uCascadeVP[c] * vec4(Po, 1.0);
    vec3 s = lp.xyz / lp.w * 0.5 + 0.5;
    if (any(lessThan(s.xy, vec2(0.0))) || any(greaterThan(s.xy, vec2(1.0))) || s.z > 1.0) return 1.0;
    float bias = 0.0004;
    float zr = s.z - bias;
    float layer = float(c);

    if (uShadowSoft == 0) {
        float r = 0.0;
        for (int i = 0; i < 4; i++) {
            vec2 o = (vec2(i & 1, i >> 1) - 0.5) * uShadowTexel * 1.5;
            r += texture(uShadow, vec4(s.xy + o, layer, zr));
        }
        return r * 0.25;
    }

    float radius_uv = uShadowTexel * 1.6;
    if (uShadowSoft == 2) {
        // PCSS: zoek blokkers, schat de halfschaduw uit de afstand blokker -> ontvanger
        float search = clamp(0.012 * uCascadeDepth[c] / uCascadeWidth[c], uShadowTexel * 2.0, uShadowTexel * 24.0);
        float sum = 0.0, cnt = 0.0;
        for (int i = 0; i < 16; i += 2) {
            float d = textureLod(uShadowRaw, vec3(s.xy + POISSON[i] * search, layer), 0.0).r;
            if (d < zr) { sum += d; cnt += 1.0; }
        }
        if (cnt < 0.5) return 1.0;
        float zb = sum / cnt;
        float dist_world = (zr - zb) * uCascadeDepth[c];
        float pen_world = dist_world * tan(uSunSize) * 2.0;
        radius_uv = clamp(pen_world / uCascadeWidth[c], uShadowTexel * 1.0, uShadowTexel * 20.0);
    }
    float r = 0.0;
    for (int i = 0; i < 16; i++) r += texture(uShadow, vec4(s.xy + POISSON[i] * radius_uv, layer, zr));
    return r / 16.0;
}

float shadow(vec3 P, vec3 N, float view_z, float NoL) {
    if (view_z > uShadowDist) return 1.0;
    int c = uCascades - 1;
    for (int i = 0; i < 4; i++) {
        if (i < uCascades && view_z < uCascadeSplit[i]) { c = i; break; }
    }
    float sh = shadow_cascade(c, P, N, NoL);
    // overvloeien naar de volgende cascade in de laatste 12% (geen zichtbare naad)
    float start = c == 0 ? 0.0 : uCascadeSplit[c - 1];
    float f = (view_z - start) / (uCascadeSplit[c] - start);
    if (c + 1 < uCascades && f > 0.88) sh = mix(sh, shadow_cascade(c + 1, P, N, NoL), (f - 0.88) / 0.12);
    // verdwijnt zacht aan het eind van de schaduwafstand
    return mix(sh, 1.0, smoothstep(uShadowDist * 0.85, uShadowDist, view_z));
}

// ------------------------------------------------------------------ BRDF (GGX)
float D_ggx(float NoH, float a) { float a2 = a * a; float d = NoH * NoH * (a2 - 1.0) + 1.0; return a2 / (PI * d * d); }
float V_smith(float NoV, float NoL, float a) {
    float k = a * 0.5;
    return 0.25 / ((NoV * (1.0 - k) + k) * (NoL * (1.0 - k) + k));
}
vec3 F_schlick(vec3 f0, float VoH) { return f0 + (1.0 - f0) * pow(1.0 - VoH, 5.0); }
vec3 env_brdf(vec3 f0, float rough, float NoV) {   // Karis, benadering voor mobiel
    const vec4 c0 = vec4(-1, -0.0275, -0.572, 0.022);
    const vec4 c1 = vec4(1, 0.0425, 1.04, -0.04);
    vec4 r = rough * c0 + c1;
    float a004 = min(r.x * r.x, exp2(-9.28 * NoV)) * r.x + r.y;
    vec2 ab = vec2(-1.04, 1.04) * a004 + r.zw;
    return f0 * ab.x + ab.y;
}

// ------------------------------------------------------------------ AO (diepte-bewuste upsample)
float ao_upsample(float lin_z) {
    vec2 hs = vec2(textureSize(uAo, 0));
    vec2 tc = vUv * hs - 0.5;
    vec2 base = floor(tc);
    float best = 1e9, sum = 0.0, wsum = 0.0;
    for (int i = 0; i < 4; i++) {
        vec2 o = vec2(i & 1, i >> 1);
        vec2 s = texelFetch(uAo, ivec2(clamp(base + o, vec2(0.0), hs - 1.0)), 0).rg;
        vec2 bw = mix(1.0 - fract(tc), fract(tc), o);
        float w = bw.x * bw.y * (1.0 / (1e-3 + abs(s.g - lin_z) / max(lin_z, 0.1) * 40.0));
        sum += s.r * w;
        wsum += w;
    }
    return wsum > 0.0 ? sum / wsum : 1.0;
}

// ------------------------------------------------------------------ mist (hoogte + afstand)
float fog_amount(vec3 cam, vec3 P) {
    vec3 d = P - cam;
    float dist = length(d);
    float k = uFogFalloff;
    float h = max(d.y, -1e4);
    float fh = abs(h) > 0.01 ? (1.0 - exp(-k * h)) / (k * h) : 1.0;
    float density = uFogDensity * exp(-k * max(cam.y, 0.0)) * fh;
    return 1.0 - exp(-density * dist);
}

vec3 fog_color(vec3 dir) {
    float mu = max(dot(dir, uSunDir), 0.0);
    return uFogColor + uSunColor * 0.04 * pow(mu, 6.0);
}

void main() {
    float depth = textureLod(uDepth, vUv, 0.0).r;
    vec3 P = world_from_depth(vUv, depth, uInvViewProj);
    vec3 V = normalize(uCamPos - P);
    if (depth >= 1.0) {
        vec3 dir = -V;
        vec3 sky = sky_color(dir, true);
        // horizon vervaagt in de mist
        float haze = exp(-max(dir.y, 0.0) * 6.0);
        sky = mix(sky, fog_color(dir), haze * clamp(uFogDensity * 60.0, 0.0, 0.9));
        oColor = vec4(sky, 1.0);
        return;
    }

    vec4 A = texture(uAlbedo, vUv);
    vec3 N = oct_decode(texture(uNormal, vUv).rg);
    vec4 M = texture(uMat, vUv);
    vec3 E = texture(uEmis, vUv).rgb;
    float rough = clamp(M.r, 0.04, 1.0), metal = M.g;
    float a = rough * rough;
    vec3 albedo = A.rgb;
    vec3 f0 = mix(vec3(0.04), albedo, metal);
    vec3 diff_c = albedo * (1.0 - metal);

    float view_z = -(uView * vec4(P, 1.0)).z;
    float ao = A.a;
    if (uUseAo != 0) ao *= ao_upsample(view_z);

    vec3 L = uSunDir;
    bool skin = M.a > 0.3 && M.a < 0.7;
    float NoLr = dot(N, L);
    float NoL = max(NoLr, 0.0);
    float NoV = max(dot(N, V), 1e-3);
    vec3 col = vec3(0.0);
    if (skin) {
        // licht "loopt door" de huid: zachtere overgang naar schaduw, met een warme rand
        float wrap = 0.45;
        float NoLw = max((NoLr + wrap) / (1.0 + wrap), 0.0);
        vec3 sss = vec3(1.0, 0.45, 0.35) * max(NoLw - NoL, 0.0) * 0.6;
        float shw = shadow(P, N, -(uView * vec4(P, 1.0)).z, max(NoL, 0.2));
        col += diff_c * uSunColor * (sss * shw) / PI;
    }
    if (NoL > 0.0) {
        vec3 H = normalize(L + V);
        float NoH = max(dot(N, H), 0.0), VoH = max(dot(V, H), 0.0);
        vec3 F = F_schlick(f0, VoH);
        vec3 spec = D_ggx(NoH, a) * V_smith(NoV, NoL, a) * F;
        vec3 kd = (1.0 - F) * diff_c / PI;
        float sh = shadow(P, N, view_z, NoL) * cloud_shadow(P);
        col += (kd + spec) * uSunColor * NoL * sh;
    }

    // omgevingslicht: halve bol lucht/grond (diffuus) + lucht in de reflectierichting (spiegelend)
    vec3 irr = mix(uGround, mix(uSkyHorizon, uSkyZenith, 0.5), N.y * 0.5 + 0.5);
    col += diff_c * irr * ao;
    vec3 R = reflect(-V, N);
    // naar beneden reflecteert de grond (donker, met het licht van de zon erop), naar boven de lucht
    vec3 ground_refl = uGround * (0.35 + 0.4 * max(uSunDir.y, 0.0));
    vec3 env = mix(ground_refl, sky_color(R, false), smoothstep(-0.15, 0.15, R.y));
    env = mix(env, irr, rough);
    float spec_occ = clamp(pow(NoV + ao, exp2(-16.0 * a - 1.0)) - 1.0 + ao, 0.0, 1.0);
    col += env * env_brdf(f0, rough, NoV) * spec_occ;

    col += E;

    float fog = fog_amount(uCamPos, P);
    col = mix(col, fog_color(-V), fog);
    oColor = vec4(col, 1.0);
}
