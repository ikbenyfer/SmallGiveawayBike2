/* Echte Nederlandse kaart: gegevens per tegel van 250 x 250 m (RD-raster), overgenomen uit Small Giveaway Bike 1.
 * Bronnen (open data, CC BY 4.0): 3D BAG (TU Delft / 3DGI): gebouwen met hoogte; PDOK BAG (Kadaster):
 * plattegronden zonder hoogte; PDOK TOP10NL (Kadaster): wegen met straatnamen, water, terrein;
 * PDOK Locatieserver: postcode -> RD-coordinaten. Lokale meters: x oost, y noord vanaf de zuidwest-hoek. */
#ifndef SGB_NLDATA_H
#define SGB_NLDATA_H

#define NL_HALF 250.0f   /* halve breedte van het gebied rond een punt (oude url-functies) */

#define TILE_M 250.0f
#define TILE_RASTER 128

enum { ROAD_CAR = 0, ROAD_BIKE = 1, ROAD_FOOT = 2, ROAD_MAIN = 3 };

/* v5.5 gebouwen: plat dak (doos), schuin dak als schilddak (3D BAG LoD 1.2 + nokhoogte), of een echt
 * dakvlak uit 3D BAG LoD 2.2 (helling + richting + laagste/hoogste punt) */
enum { BK_FLAT = 0, BK_HIP = 1, BK_FACE = 2 };

typedef struct {
    int n;
    float *x, *y;      /* lokaal, meters */
    float h;           /* gebouwen: hoogte (BK_HIP: nok, BK_FACE: hoogste punt van het vlak) */
    float w;           /* wegen: breedte */
    int code;          /* terrein: landgebruik; wegen: soort; gebouwen: BK_* */
    int name;          /* wegen: index in names, -1 = geen */
    float h0;          /* gebouwen: goothoogte (BK_HIP) of laagste punt van het vlak (BK_FACE) */
    float az, sl;      /* BK_FACE: richting (graden vanaf noord, met de klok mee) en helling (graden) */
    int year, grp;     /* bouwjaar (0 = onbekend) en pand-nummer (voor de kleur) */
} TFeat;

typedef struct {
    int nb, nr, nw, nt;
    TFeat *b, *r, *w, *t;
    char **names; int nnames;
    int heightsEstimated;
    int roofs;          /* 1 = nieuwe gebouwdata (v5.5: daken en bouwjaar) */
} TileData;

void td_free(TileData *td);
int td_decode(const unsigned char *raw, long len, TileData *out);
long td_encode(const TileData *td, unsigned char **out);
int td_from_json(double tminx, double tminy, char *bag, long bagLen, int bagPdok,
                 char *roads, long roadsLen, char *water, long waterLen, char *terrain, long terrainLen, TileData *out);

typedef struct { double cx, cy; char name[128]; } NLGeo;

/* "1012 js" -> "1012JS"; geeft 1 als het een geldige postcode is */
int nl_normalize_postcode(const char *in, char *out);
void nl_url_geocode(char *buf, int n, const char *pc);
void nl_url_bag3d(char *buf, int n, double cx, double cy);
void nl_url_bagpdok(char *buf, int n, double cx, double cy);
void nl_url_top10(char *buf, int n, const char *collection, double cx, double cy);
int nl_parse_geocode(char *json, long len, NLGeo *out);
void nl_url_bag3d_bbox(char *buf, int n, double x0, double y0, double x1, double y1);
void nl_url_bag3d_lod22_bbox(char *buf, int n, double x0, double y0, double x1, double y1);   /* v5.5: echte daken */
void nl_url_bagpdok_bbox(char *buf, int n, double x0, double y0, double x1, double y1);
void nl_url_top10_bbox(char *buf, int n, const char *collection, double x0, double y0, double x1, double y1);


#endif
