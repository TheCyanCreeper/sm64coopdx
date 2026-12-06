#pragma once
#include "types.h"

enum { MAP_PATCH_SIDE = 16, MAP_SAMPLE = 128, MAP_PATCH = MAP_PATCH_SIDE * MAP_SAMPLE };
struct MapPatch {
    s64 x, z;
    int level;
    unsigned samples;
    u16 colors[MAP_PATCH_SIDE][MAP_PATCH_SIDE];
    struct MapPatch *next, *bucketNext;
};
struct CourseMapPoint {
    double x, z;
    const char *name;
    bool visible, next, target;
};
struct CourseMap {
    struct CourseMapPoint points[24];
    double x, z;
    int count;
    s16 yaw;
    const char *nearby;
    bool caveWarning;
    const struct MapPatch *patches;
};
const struct MapPatch *course_map_patch(s64 x, s64 z);
bool course_painting_locked(int level);
bool course_painting_hint(void);
bool course_navigation_map(struct CourseMap *map);
void course_navigation_select(int index);
extern bool gCourseAtlasOpen;
bool course_atlas_input(bool available);
void course_navigation_erase(int file, int backup);
void course_navigation_copy(int from, int to);
Gfx *geo_hazy_entrance(s32 context, struct GraphNode *node, Mat4 matrix);
Gfx *geo_course_landmarks(s32 context, struct GraphNode *node, Mat4 matrix);
