#version 330 core
#include "common.glsl"
in vec3 vWorld;
in vec3 vNormal;
in vec4 vTangent;
in vec2 vUv;
in vec2 vUv1;
flat in vec4 vAlbedoRough;
flat in vec4 vMat;      // metal, emissive, pattern, ao
flat in vec4 vEmis;     // emissie-kleur, seed
flat in float vLayer;   // materiaal-laag van de vertex (-1 = van de instantie, 999 = raam)

uniform float uNight;
uniform float uTime;
uniform float uWet;      // 0 droog .. 1 kletsnat
uniform vec3 uCamPos;
uniform sampler2DArray uMatA;
uniform sampler2DArray uMatN;
uniform sampler2DArray uMatM;
uniform sampler2D uDetail;
uniform float uTile[64];
uniform int uGlassLayer;
uniform int uHasMats;
uniform int uHairLayer;
uniform int uLeafLayer;
uniform ivec4 uClothLayers;   // huid, katoen, denim, leer

layout(location = 0) out vec4 oAlbedo;   // rgb albedo, a = materiaal-AO
layout(location = 1) out vec2 oNormal;   // octahedral
layout(location = 2) out vec4 oMat;      // rough, metal, spec, flags
layout(location = 3) out vec3 oEmis;

// ------------------------------------------------------------------ nep-kamer achter het raam
// De kijkstraal loopt de kamer in (4 m diep); waar hij muur, vloer, plafond of achterwand raakt,
// krijgt het raam die kleur. Elke kamer heeft eigen kleuren, meubels, gordijnen en licht.
vec3 interior(vec2 uv, vec3 V, vec3 T, vec3 B, vec3 N, out float lit) {
    vec2 room = vec2(1.4, 1.9);              // ongeveer de maat van een raam: de straal wordt per raam geschaald
    vec2 cell = floor(uv);                   // geheel deel van de UV = welk raam (uit Blender)
    vec2 f = fract(uv);
    float h = hash12(cell + 0.37);
    vec3 d = vec3(dot(V, T), dot(V, B), -dot(V, N));       // de kamer in = +z
    d.xy /= room;
    d.z /= 4.0;
    d.z = max(d.z, 1e-3);
    d.x = abs(d.x) < 1e-4 ? 1e-4 : d.x;
    d.y = abs(d.y) < 1e-4 ? 1e-4 : d.y;
    vec3 q = vec3(f, 0.0);
    vec3 tx = vec3((d.x > 0.0 ? 1.0 - q.x : -q.x) / d.x, (d.y > 0.0 ? 1.0 - q.y : -q.y) / d.y, (1.0 - q.z) / d.z);
    float t = min(min(tx.x, tx.y), tx.z);
    vec3 hit = q + d * t;
    vec3 wallc = mix(vec3(0.55, 0.48, 0.38), vec3(0.42, 0.47, 0.5), step(0.5, fract(h * 7.3)));
    vec3 c;
    if (t == tx.z) {                         // achterwand, met een kast
        c = wallc * 0.9;
        float furn = step(abs(hit.x - 0.5 - (h - 0.5) * 0.4), 0.18) * step(0.55, hit.y);
        c = mix(c, vec3(0.25, 0.17, 0.1), furn);
    } else if (t == tx.y) {                  // plafond of vloer
        c = d.y < 0.0 ? vec3(0.75, 0.73, 0.7) : mix(vec3(0.28, 0.18, 0.11), vec3(0.4, 0.38, 0.36), step(0.6, h));  // B wijst omlaag
    } else {
        c = wallc;
    }
    c *= 0.55 + 0.45 * (1.0 - hit.z);        // dieper = donkerder
    lit = step(0.55, hash12(cell * 1.7 + 3.1)) * uNight;
    // gordijnen: aan de zijkanten, bij sommige kamers
    float cw = 0.15 + 0.25 * fract(h * 13.0);
    float curtain = step(0.6, h) * step(0.5 - cw, abs(f.x - 0.5));
    c = mix(c, vec3(0.5, 0.42, 0.36), curtain * 0.85);
    return c;
}

// Winkel achter de etalage: 7 m diep, lichte vloer, schappen met producten, lampen aan het plafond.
vec3 shop_interior(vec2 uv, vec3 V, vec3 T, vec3 B, vec3 N, out float lit) {
    vec2 room = vec2(6.0, 3.0);
    vec2 cell = floor(uv);
    vec2 f = fract(uv);
    float h = hash12(cell + 4.2);
    vec3 d = vec3(dot(V, T), dot(V, B), -dot(V, N));
    d.xy /= room;
    d.z /= 7.0;
    d.z = max(d.z, 1e-3);
    d.x = abs(d.x) < 1e-4 ? 1e-4 : d.x;
    d.y = abs(d.y) < 1e-4 ? 1e-4 : d.y;
    vec3 q = vec3(f, 0.0);
    vec3 tx = vec3((d.x > 0.0 ? 1.0 - q.x : -q.x) / d.x, (d.y > 0.0 ? 1.0 - q.y : -q.y) / d.y, (1.0 - q.z) / d.z);
    // schappen: verticale vlakken op 1/3 en 2/3 van de diepte (halve hoogte)
    float t = min(min(tx.x, tx.y), tx.z);
    vec3 hit = q + d * t;
    vec3 c;
    float shelf_t = 1e9;
    for (int i = 1; i <= 2; i++) {
        float z = float(i) * 0.3;
        float ts = (z - q.z) / d.z;
        vec3 hp = q + d * ts;
        if (ts > 0.0 && ts < t && hp.y > 0.45 && abs(hp.x - 0.5) < 0.38) { shelf_t = ts; hit = hp; break; }
    }
    vec3 accent = 0.5 + 0.5 * cos(6.2831 * (h + vec3(0.0, 0.33, 0.67)));
    if (shelf_t < 1e8 || t == tx.z) {
        // producten: rijen gekleurde blokjes
        vec2 g = vec2(hit.x * 24.0, hit.y * 9.0);
        float prod = hash12(floor(g) + cell);
        float rowline = step(0.85, fract(g.y));
        c = mix(0.35 + 0.6 * vec3(prod, fract(prod * 7.1), fract(prod * 3.3)), vec3(0.7), rowline);
        if (t == tx.z && shelf_t > 1e8) c = mix(c, accent * 0.8, 0.3);
    } else if (t == tx.y) {
        if (d.y > 0.0) {   // vloer: lichte tegels
            vec2 tl = floor(vec2(hit.x * 10.0, hit.z * 12.0));
            c = vec3(0.7, 0.68, 0.64) * (0.9 + 0.1 * mod(tl.x + tl.y, 2.0));
        } else {           // plafond met lichtbalken
            c = vec3(0.8) + vec3(3.0) * step(0.9, fract(hit.z * 5.0)) * step(abs(hit.x - 0.5), 0.35);
        }
    } else {
        c = mix(vec3(0.82, 0.8, 0.76), accent, 0.25);
    }
    c *= 0.65 + 0.35 * (1.0 - hit.z);
    lit = 1.0;   // winkels zijn verlicht (overdag en 's nachts)
    return c;
}

// ------------------------------------------------------------------ mensen
// Instantie (patroon 7): albedo = kleur shirt, rough = huidtint (0 licht .. 1 donker), metal = haarkleur,
// emissive = kledingcode (shirt + 3 x broek + 9 x oogkleur + 36 x stoppels), emis_color = kleur broek, seed = bot-rij.
vec3 skin_tone(float t) {
    vec3 a = vec3(0.92, 0.72, 0.62), b = vec3(0.68, 0.47, 0.35), c = vec3(0.32, 0.20, 0.14);
    return t < 0.5 ? mix(a, b, t * 2.0) : mix(b, c, t * 2.0 - 1.0);
}
vec3 hair_color(float t) {
    vec3 pal[6] = vec3[](vec3(0.022, 0.019, 0.017), vec3(0.07, 0.043, 0.027), vec3(0.17, 0.10, 0.055),
                         vec3(0.52, 0.40, 0.24), vec3(0.33, 0.12, 0.05), vec3(0.42, 0.41, 0.40));
    return pal[int(clamp(t, 0.0, 0.999) * 6.0)];
}
vec4 tex_layer(int layer, vec2 uv, out vec3 nm, out vec3 orm) {
    vec3 tc = vec3(uv / uTile[layer], float(layer));
    nm = texture(uMatN, tc).rgb * 2.0 - 1.0;
    orm = texture(uMatM, tc).rgb;
    return texture(uMatA, tc);
}

void main() {
    vec3 n = normalize(vNormal);
    if (!gl_FrontFacing) n = -n;
    vec3 albedo = vAlbedoRough.rgb;
    float rough = vAlbedoRough.a;
    float metal = vMat.x;
    float ao = vMat.w;
    // negatieve emissie = nachtlicht (lantaarns, neon): sterkte -waarde x 20, alleen als het donker is
    vec3 emis = vEmis.rgb * (vMat.y < 0.0 ? -vMat.y * 20.0 * uNight : vMat.y);
    int pat = int(vMat.z + 0.5);
    vec3 p = vWorld;
    vec3 V = normalize(p - uCamPos);

    int layer = -1;
    vec2 uv = vUv;
    vec3 T = normalize(vTangent.xyz - n * dot(vTangent.xyz, n));
    vec3 B = cross(n, T) * vTangent.w;
    bool window = vLayer > 900.0;
    if (vLayer >= 0.0 && !window) {
        layer = int(vLayer + 0.5);
    } else if (pat >= 100) {
        // getextureerde instantie zonder eigen UV's: projectie in wereldmeters langs de grootste as
        layer = pat - 100;
        vec3 an = abs(n);
        if (an.y >= an.x && an.y >= an.z) { uv = vec2(p.x, p.z); T = vec3(1, 0, 0); B = vec3(0, 0, 1); }
        else if (an.x >= an.z) { uv = vec2(-p.z * sign(n.x), -p.y); T = vec3(0, 0, -sign(n.x)); B = vec3(0, -1, 0); }
        else { uv = vec2(p.x * sign(n.z), -p.y); T = vec3(sign(n.z), 0, 0); B = vec3(0, -1, 0); }
    }

    bool human = pat == 7;
    float skinflag = 0.0;
    if (human && uHasMats != 0) {
        vec2 Z = vec2(vUv1.x, 1.0 - vUv1.y);   // glTF spiegelt v (v -> 1 - v): terugdraaien
        emis = vec3(0.0);
        float code = vMat.y;
        int shirt = int(mod(code, 3.0));
        int pants = int(mod(floor(code / 3.0), 3.0));
        int eyec = int(mod(floor(code / 9.0), 4.0));
        bool stubble = code >= 36.0;
        vec3 nm = vec3(0.0, 0.0, 1.0), orm = vec3(1.0, 0.6, 0.0);
        if (vLayer > 996.5 && vLayer < 997.5) {
            // oog: oogwit, iris met strepen, pupil, natte glans
            vec2 e = vec2(Z.x - 20.0, Z.y);
            float r = length(e);
            vec3 irisc = eyec == 0 ? vec3(0.18, 0.10, 0.05) : eyec == 1 ? vec3(0.08, 0.16, 0.30) : eyec == 2 ? vec3(0.16, 0.20, 0.10) : vec3(0.05, 0.03, 0.02);
            float streak = 0.75 + 0.25 * sin(atan(e.y, e.x) * 23.0);
            albedo = r < 0.16 ? vec3(0.01) : r < 0.40 ? irisc * streak * (0.7 + 0.6 * r) : mix(vec3(0.78, 0.74, 0.72), vec3(0.75, 0.5, 0.48), smoothstep(0.7, 1.0, r));
            if (r > 1.5) albedo = vec3(0.6);
            rough = 0.06;
            metal = 0.0;
            ao = 1.0;
        } else if (vLayer > 997.5 && vLayer < 998.5) {
            // lichaam: zone kiest huid of kleding
            int zone = 0;   // 0 huid, 1 shirt, 2 broek, 3 schoenen
            bool face = Z.x > 9.5 && Z.x < 19.0;
            if (face) zone = 0;
            else if (Z.x >= 0.0) {                                  // arm
                float sleeve = shirt == 0 ? -1.0 : shirt == 1 ? 0.36 : 0.96;
                zone = Z.x < sleeve ? 1 : 0;
            } else if (Z.y >= 0.0) {                                // been
                float leg = pants == 0 ? 0.42 : 0.86;
                zone = Z.y > 0.87 ? 3 : (Z.y < leg ? 2 : 0);
            } else {                                                   // romp: shirt boven de riem
                float zn = -Z.y - 1.0;
                zone = zn < 0.585 ? 2 : (zn > 0.825 ? 0 : 1);
                if (shirt == 0 && zn > 0.79) zone = 0;
            }
            vec3 tone = skin_tone(vAlbedoRough.a);
            if (zone == 0) {
                vec4 A = tex_layer(uClothLayers.x, vUv, nm, orm);
                albedo = A.rgb * tone * 1.28;
                rough = orm.g;
                skinflag = 1.0;
                if (face) {
                    vec2 f = vec2(Z.x - 10.0, Z.y);
                    float ax = abs(f.x);
                    // wenkbrauwen
                    float brow = smoothstep(0.014, 0.0, abs(f.y - (0.245 - 3.0 * (ax - 0.105) * (ax - 0.105)))) * step(0.045, ax) * step(ax, 0.17);
                    albedo = mix(albedo, hair_color(vMat.x) * 0.8, brow * 0.85);
                    // lippen en mondlijn
                    float lips = smoothstep(0.085, 0.06, ax) * smoothstep(0.43, 0.41, -f.y) * smoothstep(0.31, 0.33, -f.y);
                    albedo = mix(albedo, albedo * vec3(0.95, 0.62, 0.6), lips * 0.8);
                    albedo *= 1.0 - 0.5 * smoothstep(0.007, 0.0, abs(-f.y - 0.372)) * step(ax, 0.075);
                    rough = mix(rough, 0.35, lips);
                    // stoppels
                    if (stubble) {
                        float beard = smoothstep(-0.22, -0.3, f.y) * smoothstep(0.42, 0.3, ax) * (1.0 - lips);
                        albedo = mix(albedo, albedo * vec3(0.55, 0.55, 0.6), beard * 0.55 * (0.7 + 0.3 * hash12(floor(vWorld.xz * 300.0))));
                    }
                    // blos op de wangen
                    albedo = mix(albedo, albedo * vec3(1.05, 0.88, 0.86), smoothstep(0.12, 0.0, length(vec2(ax - 0.17, f.y + 0.12))) * 0.6);
                }
            } else if (zone == 1) {
                vec4 A = tex_layer(uClothLayers.y, vUv, nm, orm);
                albedo = A.rgb * vAlbedoRough.rgb * 1.3;
                rough = orm.g;
            } else if (zone == 2) {
                bool jeans = pants != 2;
                vec4 A = tex_layer(jeans ? uClothLayers.z : uClothLayers.y, vUv, nm, orm);
                albedo = jeans ? A.rgb * mix(vec3(1.0), vEmis.rgb * 1.6, 0.35) : A.rgb * vEmis.rgb * 1.3;
                rough = orm.g;
            } else {
                vec4 A = tex_layer(uClothLayers.w, vUv, nm, orm);
                albedo = A.rgb * (eyec < 2 ? vec3(0.08, 0.06, 0.05) : vec3(0.35, 0.22, 0.12));
                rough = orm.g;
            }
            n = normalize(T * nm.x + B * nm.y + n * nm.z);
            ao = orm.r;
            metal = 0.0;
        } else if (uHairLayer >= 0) {
            // haar: kap (dekkend) of kaarten (alpha)
            vec3 hc = hair_color(vMat.x);
            if (Z.x > 30.5) {
                vec4 A = tex_layer(uHairLayer, vUv, nm, orm);
                if (A.a < 0.45) discard;
                albedo = A.rgb * hc * 1.6;
                rough = 0.42;
                n = normalize(T * nm.x * 0.5 + B * nm.y * 0.5 + n);
            } else {
                albedo = hc * (0.8 + 0.3 * fbm(vUv * 40.0 + vWorld.xz * 30.0));
                rough = 0.5;
            }
            metal = 0.0;
            ao = 0.85;
        }
    } else if ((pat == 8 || pat == 9) && vLayer > 969.5 && vLayer < 996.0) {
    // ------------------------------------------------ voertuigen (patroon 8)
    // instantie: albedo = lakkleur (r < 0: politie zwart/wit), rough = vuil, metal = schade,
    // emissive = lichtbits (1 koplampen, 2 remmen, 4 knipper links, 8 knipper rechts, 16 zwaailicht)
        int vm = int(vLayer - 969.5);
        float bits = vMat.y;
        bool headl = mod(bits, 2.0) >= 1.0, brake = mod(floor(bits / 2.0), 2.0) >= 1.0;
        bool indl = mod(floor(bits / 4.0), 2.0) >= 1.0, indr = mod(floor(bits / 8.0), 2.0) >= 1.0;
        bool siren = mod(floor(bits / 16.0), 2.0) >= 1.0;
        float blink = step(0.5, fract(uTime * 1.6));
        float dirt = vAlbedoRough.a, dmg = vMat.x;
        emis = vec3(0.0);
        metal = 0.0;
        ao = 1.0;
        if (vm == 0) {           // lak: metallic met flakes + blanke lak (benaderd), vuil en krassen
            vec3 paint = vAlbedoRough.rgb;
            if (paint.r < 0.0) paint = n.y > 0.55 ? vec3(0.02) : vec3(0.82);   // politie
            vec3 fl = vec3(hash12(floor(vWorld.xz * 900.0)), hash12(floor(vWorld.yz * 900.0)), hash12(floor(vWorld.xy * 900.0))) - 0.5;
            n = normalize(n + fl * 0.06);
            albedo = paint;
            metal = 0.45;
            rough = 0.16;
            float d = dirt * (0.6 + 0.4 * fbm(vWorld.xz * 2.0 + vWorld.y * 3.0)) * smoothstep(1.4, 0.2, vWorld.y + 0.0);
            albedo = mix(albedo, vec3(0.28, 0.25, 0.2), clamp(d, 0.0, 0.8));
            rough = mix(rough, 0.75, clamp(d * 1.3, 0.0, 1.0));
            float scr = step(0.985 - dmg * 0.06, vnoise(vUv * vec2(60.0, 4.0) + vEmis.a)) * step(0.2, dmg);
            albedo = mix(albedo, vec3(0.55), scr);
            rough = mix(rough, 0.5, scr);
        } else if (vm == 1) { albedo = vec3(0.012, 0.014, 0.016); rough = 0.04; }
        else if (vm == 2) { albedo = vec3(0.92); metal = 1.0; rough = 0.08; }
        else if (vm == 3) { albedo = vec3(0.025); rough = 0.88; }
        else if (vm == 4) { albedo = vec3(0.035); rough = 0.55; }
        else if (vm == 5) { albedo = vec3(0.09, 0.085, 0.08); rough = 0.92; }
        else if (vm == 6) { albedo = vec3(0.7); rough = 0.05; emis = headl ? vec3(9.0, 8.5, 7.5) : vec3(0.0); }
        else if (vm == 7) { albedo = vec3(0.35, 0.02, 0.02); rough = 0.1; emis = vec3(1.0, 0.03, 0.02) * ((headl ? 1.2 : 0.0) + (brake ? 5.0 : 0.0)); }
        else if (vm == 8) { albedo = vec3(0.6, 0.3, 0.02); rough = 0.1; emis = vec3(1.0, 0.45, 0.02) * 6.0 * blink * ((indl || indr) ? 1.0 : 0.0); }
        else if (vm == 9 && pat == 9) {   // verkeerslicht rood (cyclus: groen 45%, oranje 10%, rood 45%)
            float ph = fract(uTime / 24.0 + (vEmis.a > 0.5 ? 0.5 : 0.0));
            albedo = vec3(0.2, 0.01, 0.01); rough = 0.1; emis = ph >= 0.47 ? vec3(10.0, 0.4, 0.2) : vec3(0.05, 0.0, 0.0);
        }
        else if (vm == 9) { albedo = vec3(0.4, 0.02, 0.02); rough = 0.1; emis = siren ? vec3(12.0, 0.2, 0.1) * blink : vec3(0.0); }
        else if (vm == 10) { albedo = vec3(0.02, 0.05, 0.4); rough = 0.1; emis = siren ? vec3(0.1, 0.3, 14.0) * (1.0 - blink) : vec3(0.0); }
        else if (vm == 11) { albedo = vec3(0.9, 0.8, 0.3); rough = 0.3; emis = vec3(1.0, 0.85, 0.35) * (0.4 + 2.0 * uNight); }
        else if (vm == 12) { albedo = vec3(0.85, 0.83, 0.75); rough = 0.4; }
        else if (vm == 13) { albedo = vec3(0.09); metal = 0.6; rough = 0.35; }
        else if (vm == 14) { albedo = vec3(0.5); metal = 1.0; rough = 0.35; }
        else if (vm == 15) { albedo = vec3(0.5, 0.05, 0.03); rough = 0.35; }
        else if (vm == 16) { albedo = vec3(0.55, 0.05, 0.04); rough = 0.5; }
        else if (vm == 18) { albedo = vec3(0.8, 0.78, 0.7); rough = 0.1; emis = vec3(1.0, 0.78, 0.5) * 9.0 * uNight; }
        else if (vm == 19) { float ph = fract(uTime / 24.0 + (vEmis.a > 0.5 ? 0.5 : 0.0)); albedo = vec3(0.25, 0.12, 0.0); rough = 0.1; emis = (ph >= 0.40 && ph < 0.47) ? vec3(10.0, 5.0, 0.3) : vec3(0.04, 0.02, 0.0); }
        else if (vm == 20) { float ph = fract(uTime / 24.0 + (vEmis.a > 0.5 ? 0.5 : 0.0)); albedo = vec3(0.0, 0.15, 0.06); rough = 0.1; emis = ph < 0.40 ? vec3(0.3, 9.0, 4.0) : vec3(0.0, 0.04, 0.02); }
        else if (vm == 21) { albedo = vec3(0.32); metal = 1.0; rough = 0.32; }
        else if (vm == 22) { albedo = vec3(0.05); metal = 0.6; rough = 0.4; }
        else if (vm == 23) { albedo = vec3(0.045); rough = 0.75; }
        else if (vm == 24) { albedo = vec3(0.32, 0.17, 0.08) * (0.8 + 0.4 * fbm(vec2(vWorld.x + vWorld.z, vWorld.y) * 40.0)); rough = 0.55; }
        else if (vm == 25) { albedo = vec3(0.02, 0.04, 0.06); rough = 0.03; }
        else { albedo = vec3(0.25); metal = 0.8; rough = 0.45; }
    } else if (window) {
        float lit;
        bool shop = vUv.y < -0.5;   // Blender v 2..3 wordt in glTF -2..-1 (v -> 1 - v)
        vec3 room = shop ? shop_interior(vUv, V, T, B, n, lit) : interior(vUv, V, T, B, n, lit);
        float h = hash12(floor(vUv) + 9.1);
        // overdag zie je de kamer gedempt door het glas; 's nachts geeft een bewoonde kamer licht
        albedo = room * 0.22;
        rough = 0.05;
        metal = 0.0;
        ao = 1.0;
        vec3 warm = mix(vec3(1.0, 0.68, 0.38), vec3(0.72, 0.82, 1.0), step(0.88, h));
        emis += shop ? min(room, vec3(1.0)) * vec3(1.0, 0.93, 0.84) * (0.03 + 0.06 * uNight) : room * warm * lit * (0.6 + 1.2 * h);
        if (uHasMats != 0) rough = texture(uMatM, vec3(fract(vUv) * 1.4 / uTile[uGlassLayer], float(uGlassLayer))).g;
    } else if (!human && layer >= 0 && uHasMats != 0) {
        vec3 tc = vec3(uv / uTile[layer], float(layer));
        vec4 A = texture(uMatA, tc);
        if (layer == uLeafLayer && A.a < 0.5) discard;
        vec3 nm = texture(uMatN, tc).rgb * 2.0 - 1.0;
        vec3 M = texture(uMatM, tc).rgb;
        // detail-normal dichtbij (verdwijnt op afstand)
        float dist = length(p - uCamPos);
        float df = 1.0 - smoothstep(4.0, 18.0, dist);
        if (df > 0.0) {
            vec3 dn = texture(uDetail, uv * 2.3).rgb * 2.0 - 1.0;
            nm = normalize(vec3(nm.xy + dn.xy * 0.35 * df, nm.z));
        }
        albedo = A.rgb * (vLayer >= 0.0 ? vec3(1.0) : albedo * 2.0);   // instanties mogen de kleur tinten
        n = normalize(T * nm.x + B * nm.y + n * nm.z);
        ao *= M.r;
        rough = M.g;
        metal = M.b;
    } else if (pat == 3) {     // oude patronen, voor objecten zonder materiaal
        vec2 t = p.xz / 0.6;
        vec2 f = abs(fract(t) - 0.5);
        float joint = smoothstep(0.47, 0.49, max(f.x, f.y));
        albedo *= mix(0.85 + 0.25 * hash12(floor(t) + vEmis.a), 0.45, joint);
    } else if (pat == 4) {
        albedo *= 0.8 + 0.3 * fbm(p.xz * 1.3 + p.y * 0.7);
    }

    // nat: donkerder en gladder; op vlakke stukken plassen die spiegelen (SSR)
    if (uWet > 0.01 && !window && pat != 7) {
        float upf = smoothstep(0.6, 0.95, n.y);
        float puddle = smoothstep(0.55, 0.7, fbm(p.xz * 0.25 + 3.7) + 0.25 * uWet - 0.15) * upf * smoothstep(0.3, 0.8, uWet);
        float porous = 1.0 - metal;
        albedo *= mix(1.0, 0.55 + 0.25 * (1.0 - porous), uWet * porous);
        rough = mix(rough, rough * 0.35, uWet);
        rough = mix(rough, 0.02, puddle);
        albedo = mix(albedo, albedo * 0.35, puddle);
        n = normalize(mix(n, vec3(0.0, 1.0, 0.0), puddle));
        // regendruppels die in plassen kringen maken
        if (puddle > 0.1 && uWet > 0.5) {
            vec2 cell = floor(p.xz * 3.0);
            float t = fract(uTime * 1.3 + hash12(cell));
            float r = length(fract(p.xz * 3.0) - 0.5 - (vec2(hash12(cell + 1.3), hash12(cell + 2.1)) - 0.5) * 0.5);
            float ring = smoothstep(0.03, 0.0, abs(r - t * 0.45)) * (1.0 - t);
            n = normalize(n + vec3(ring * 0.3, 0.0, ring * 0.3));
        }
    }
    oAlbedo = vec4(albedo, ao);
    oNormal = oct_encode(n);
    float dynflag = (pat == 7 || pat == 8) ? 1.0 : 0.5;   // bewegend object (TAA, motion blur)
    oMat = vec4(rough, metal, dynflag, window ? 1.0 : (skinflag > 0.5 ? 0.5 : 0.0));
    oEmis = emis;
}
