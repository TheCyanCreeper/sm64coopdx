#include "pc/utils/misc.h"

// Store the actual surface survey. Reloading a slot never needs to regenerate distant terrain.
static struct MapPatch *surveyBuckets[1024], *surveyHead;
enum {
    PREVIEW_STRIDE = 4,
    PREVIEW_SIDE = MAP_PATCH_SIDE / PREVIEW_STRIDE,
    PREVIEW_COUNT = PREVIEW_SIDE * PREVIEW_SIDE,
    SURVEY_DONE = PREVIEW_COUNT + MAP_PATCH_SIDE * MAP_PATCH_SIDE
};
static int selectedCourse = -1, settledLevel;
static s64 settledX, settledZ;
static const char *survey_file(int file, int backup) {
    char name[64];
    snprintf(name, sizeof(name), "expedition-chart-v1-%d-%d.txt", file + 1, backup);
    return fs_get_write_path(name);
}
static struct MapPatch *find_survey_patch(s64 x, s64 z) {
    unsigned bucket = hash(x, z, 77) % ARRAY_COUNT(surveyBuckets);
    for (struct MapPatch *p = surveyBuckets[bucket]; p; p = p->bucketNext)
        if (p->x == x && p->z == z)
            return p;
    return NULL;
}
const struct MapPatch *course_map_patch(s64 x, s64 z) {
    return find_survey_patch(x, z);
}
static struct MapPatch *survey_patch(s64 x, s64 z) {
    struct MapPatch *existing = find_survey_patch(x, z);
    if (existing)
        return existing;
    unsigned bucket = hash(x, z, 77) % ARRAY_COUNT(surveyBuckets);
    struct MapPatch *p = calloc(1, sizeof(*p));
    if (p) {
        p->x = x;
        p->z = z;
        p->next = surveyHead;
        surveyHead = p;
        p->bucketNext = surveyBuckets[bucket];
        surveyBuckets[bucket] = p;
    }
    return p;
}
static void load_survey(void) {
    while (surveyHead) {
        struct MapPatch *next = surveyHead->next;
        free(surveyHead);
        surveyHead = next;
    }
    memset(surveyBuckets, 0, sizeof(surveyBuckets));
    selectedCourse = -1;
    settledLevel = 0;
    FILE *f = fopen(survey_file(loadedFile, loadedBackup), "r");
    if (!f)
        return;
    enum { HEX_CHARS = 4 * MAP_PATCH_SIDE * MAP_PATCH_SIDE };
    char line[HEX_CHARS + 128];
    long long x, z;
    int level, offset;
    unsigned seed;
    while (fgets(line, sizeof(line), f)) {
        if (sscanf(line, "W %x %d", &seed, &level) == 2 && seed == routeSeed && level >= -1
            && level < COURSE_SITES) {
            selectedCourse = level;
            continue;
        }
        bool preview = line[0] == 'P' && line[1] == ' ';
        int side = preview ? PREVIEW_SIDE : MAP_PATCH_SIDE;
        char *record = line + (preview ? 2 : 0);
        if (sscanf(record, "%x %lld %lld %d %n", &seed, &x, &z, &level, &offset) != 4
            || seed != routeSeed
            || strspn(record + offset, "0123456789abcdef") != (size_t) (4 * side * side))
            continue;
        struct MapPatch *p = survey_patch(x, z);
        if (!p)
            break;
        p->level = level;
        p->samples = preview ? PREVIEW_COUNT : SURVEY_DONE;
        char *pixels = record + offset;
        int stride = MAP_PATCH_SIDE / side;
        for (int i = side * side - 1; i >= 0; i--) {
            pixels[4 * i + 4] = 0;
            u16 color = strtoul(pixels + 4 * i, NULL, 16);
            int x0 = (i % side) * stride, z0 = (i / side) * stride;
            for (int dz = 0; dz < stride; dz++)
                for (int dx = 0; dx < stride; dx++)
                    p->colors[z0 + dz][x0 + dx] = color;
        }
    }
    fclose(f);
}
static void copy_survey(int from, int to, int backup) {
    if (from == to)
        return;
    FILE *src = fopen(survey_file(from, backup), "rb");
    FILE *dst = fopen(survey_file(to, backup), "wb");
    if (src && dst) {
        char block[4096];
        size_t n;
        while ((n = fread(block, 1, sizeof(block), src)) && fwrite(block, 1, n, dst) == n) {
        }
    }
    if (src)
        fclose(src);
    if (dst)
        fclose(dst);
}
// Project the grounds' textured meshes, including the translated castle tower.
// Their paths and roof colors cannot be recovered from collision normals alone.
static void chart_ground_mesh(const Gfx *root, double x, double z, int lift, double *top, int *r,
                              int *g, int *b) {
    for (const Gfx *cmd = root; (cmd->words.w0 >> 24) != (u8) G_ENDDL; cmd++) {
        if ((cmd->words.w0 >> 24) != (u8) G_DL)
            continue;
        const Gfx *mesh = (const Gfx *) cmd->words.w1;
        if ((mesh->words.w0 >> 24) != G_SETTIMG)
            continue;
        double h = authored_skin_height(mesh, NULL, x, z, NULL);
        if (h <= -11000 || h + lift < *top)
            continue;
        *top = h + lift;
        const u8 *tex = (const u8 *) mesh->words.w1;
        int red = 0, green = 0, blue = 0;
        for (int i = 0; i < 512; i += 32) {
            u16 color = ((u16) tex[i] << 8) | tex[i + 1];
            red += (color >> 11) & 31;
            green += (color >> 6) & 31;
            blue += (color >> 1) & 31;
        }
        *r = red * 255 / (31 * 16);
        *g = green * 255 / (31 * 16);
        *b = blue * 255 / (31 * 16);
    }
}
static u16 survey_color(s64 wx, s64 wz) {
    static const u8 land[][3] = { { 99, 161, 82 },   { 148, 78, 66 },   { 146, 177, 84 },
                                  { 146, 143, 122 }, { 210, 232, 235 }, { 226, 193, 120 },
                                  { 55, 113, 75 },   { 74, 140, 76 },   { 122, 168, 80 } };
    s64 gx = (s64) floor((double) wx / CELL), gz = (s64) floor((double) wz / CELL);
    float lx = wx - originX * CELL, lz = wz - originZ * CELL;
    struct Surface *floorSurface = NULL;
    float h = find_floor(lx, 20000, lz, &floorSurface);
    struct Climate c = sample(gx, gz);
    int biome = biome_at(gx, gz);
    int r = land[biome][0], g = land[biome][1], b = land[biome][2];
    double shade = terrain_vertex(gx, gz)->shade;
    if (floorSurface) {
        shade = .83 + .25 * floorSurface->normal.y - .27 * floorSurface->normal.x
                - .19 * floorSurface->normal.z;
        if (floorSurface->type == SURFACE_BURNING) {
            r = 239;
            g = 89;
            b = 37;
        } else if (floorSurface->normal.y < .76) {
            r = 151;
            g = 145;
            b = 127;
        }
    } else
        h = c.height;
    if (landscape_active() && llabs(wx) <= 8192 && llabs(wz) <= 8192) {
        double top = h - 96;
        chart_ground_mesh(castle_grounds_seg7_dl_07006D70, wx, wz, 0, &top, &r, &g, &b);
        chart_ground_mesh(castle_grounds_seg7_dl_070095F0, wx, wz, 0, &top, &r, &g, &b);
        chart_ground_mesh(castle_grounds_seg7_dl_0700A290, wx, wz + 3924, 2867, &top, &r, &g, &b);
        h = fmax(h, top);
    }
    double water = find_water_level(lx, lz);
    if (water > h + 4) {
        double depth = fmin(1, (water - h) / 700);
        r = 66 - 31 * depth;
        g = 177 - 62 * depth;
        b = 191 - 27 * depth;
        shade = 1;
    } else {
        // Subtle elevation bands retain relief on plateaus and course roofs.
        shade += .045 * sin((h + terrain_origin_y()) / 260);
    }
    return GPACK_RGBA5551((int) fmin(255, r * shade), (int) fmin(255, g * shade),
                          (int) fmin(255, b * shade), 255);
}
static bool map_outdoors(void) {
    return gCurrAreaIndex == 1
           && (landscape_active() || gCurrLevelNum == LEVEL_CCM || regionLevel == gCurrLevelNum);
}
// Save both completed passes so a fast trip survives quitting before detail catches up.
static void save_survey_patch(const struct MapPatch *p) {
    static const char digits[] = "0123456789abcdef";
    char pixels[4 * MAP_PATCH_SIDE * MAP_PATCH_SIDE + 1];
    char *out = pixels;
    bool preview = p->samples == PREVIEW_COUNT;
    int stride = preview ? PREVIEW_STRIDE : 1;
    for (int z = 0; z < MAP_PATCH_SIDE; z += stride)
        for (int x = 0; x < MAP_PATCH_SIDE; x += stride) {
            u16 color = p->colors[z][x];
            for (int shift = 12; shift >= 0; shift -= 4)
                *out++ = digits[(color >> shift) & 15];
        }
    *out = 0;
    FILE *f = fopen(survey_file(loadedFile, loadedBackup), "a");
    if (f) {
        fprintf(f, "\n%s%08x %lld %lld %d %s", preview ? "P " : "", routeSeed, (long long) p->x,
                (long long) p->z, p->level, pixels);
        fclose(f);
    }
}

// A few real samples give the entire neighborhood a first pass. Refine those
// blocks in place, using the same surface and material sampler as the final map.
static void survey_sample(struct MapPatch *p) {
    unsigned i = p->samples++;
    bool preview = i < PREVIEW_COUNT;
    int x, z;
    if (preview) {
        x = (i % PREVIEW_SIDE) * PREVIEW_STRIDE;
        z = (i / PREVIEW_SIDE) * PREVIEW_STRIDE;
    } else {
        i -= PREVIEW_COUNT;
        x = i % MAP_PATCH_SIDE;
        z = i / MAP_PATCH_SIDE;
        if (x % PREVIEW_STRIDE == PREVIEW_STRIDE / 2 && z % PREVIEW_STRIDE == PREVIEW_STRIDE / 2)
            return;
    }
    int stride = preview ? PREVIEW_STRIDE : 1;
    int offset = (stride / 2) * MAP_SAMPLE + MAP_SAMPLE / 2;
    u16 color = survey_color(p->x * MAP_PATCH + x * MAP_SAMPLE + offset,
                             p->z * MAP_PATCH + z * MAP_SAMPLE + offset);
    for (int dz = 0; dz < stride; dz++)
        for (int dx = 0; dx < stride; dx++)
            p->colors[z + dz][x + dx] = color;
}
static void survey_surroundings(void) {
    double px = (originX * (double) CELL + gMarioState->pos[0]) / MAP_PATCH;
    double pz = (originZ * (double) CELL + gMarioState->pos[2]) / MAP_PATCH;
    s64 cx = floor(px), cz = floor(pz);
    if (settledLevel == gCurrLevelNum && settledX == cx && settledZ == cz)
        return;
    settledLevel = 0;
    // Look one second down the travel vector, including backward jumps and slides.
    double aheadX = px + fmax(-1.5, fmin(1.5, gMarioState->vel[0] * 30. / MAP_PATCH));
    double aheadZ = pz + fmax(-1.5, fmin(1.5, gMarioState->vel[2] * 30. / MAP_PATCH));
    double deadline = clock_elapsed_f64() + .0015;
    int budget = 128;
    while (budget > 0) {
        struct MapPatch *best = NULL;
        s64 bx = 0, bz = 0;
        double priority = 1e30;
        for (int dz = -3; dz <= 3; dz++)
            for (int dx = -3; dx <= 3; dx++) {
                s64 x = cx + dx, z = cz + dz;
                struct MapPatch *p = find_survey_patch(x, z);
                bool reuse = p && p->level == gCurrLevelNum;
                // Only the course can refine its own surfaces. Keep even a
                // partial course survey when viewing the site from the grounds.
                if (p && !reuse && landscape_active())
                    continue;
                if (reuse && p->samples == SURVEY_DONE)
                    continue;
                double ex = x + .5 - aheadX, ez = z + .5 - aheadZ;
                double score = ex * ex + ez * ez;
                if (reuse && p->samples >= PREVIEW_COUNT)
                    score += 64;
                if (score < priority) {
                    priority = score;
                    best = p;
                    bx = x;
                    bz = z;
                }
            }
        if (priority == 1e30) {
            settledLevel = gCurrLevelNum;
            settledX = cx;
            settledZ = cz;
            return;
        }
        if (!best)
            best = survey_patch(bx, bz);
        if (!best)
            return;
        if (best->level != gCurrLevelNum) {
            best->level = gCurrLevelNum;
            best->samples = 0;
            memset(best->colors, 0, sizeof(best->colors));
        }
        unsigned stop = best->samples < PREVIEW_COUNT ? PREVIEW_COUNT : SURVEY_DONE;
        do {
            survey_sample(best);
            budget--;
            if (best->samples == PREVIEW_COUNT || best->samples == SURVEY_DONE)
                save_survey_patch(best);
            if (!budget || ((budget & 7) == 0 && clock_elapsed_f64() >= deadline))
                return;
        } while (best->samples < stop);
    }
}
