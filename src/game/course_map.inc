#include "course_navigation.h"
#include "pc/controller/controller_mouse.h"
#include "pc/djui/djui_chat_box.h"
#include "pc/djui/djui_console.h"
#include "pc/djui/djui_panel_pause.h"

#define CHART_INK GPACK_RGBA5551(28, 35, 54, 255)
#define CHART_FOG GPACK_RGBA5551(40, 53, 70, 255)
#define CHART_GOLD GPACK_RGBA5551(255, 207, 65, 255)
#define CHART_WHITE GPACK_RGBA5551(255, 249, 223, 255)
bool gCourseAtlasOpen;
static double atlasX, atlasZ;
static int atlasZoom, cursorX, cursorY, lastMouseX, lastMouseY;
static bool dragging, mapButtonHeld, usedMinimapZoom;
static u16 zoomButtons;
static const int minimapScales[] = { 32, 64, 96, 128, 192 };
static int minimapZoom = 2;
static const int atlasScales[] = { 32, 64, 128, 256, 512, 1024, 2048, 4096, 8192 };

struct ChartView {
    int left, top, right, bottom, scale;
    double x, z;
};
static struct ChartView chart_view(const struct CourseMap *map) {
    int left = GFX_DIMENSIONS_RECT_FROM_LEFT_EDGE(0);
    if (gCourseAtlasOpen)
        return (struct ChartView) { left,
                                    24,
                                    GFX_DIMENSIONS_RECT_FROM_RIGHT_EDGE(0),
                                    SCREEN_HEIGHT - 30,
                                    atlasScales[atlasZoom],
                                    atlasX,
                                    atlasZ };
    return (struct ChartView) {
        left + 5, SCREEN_HEIGHT - 67, left + 67, SCREEN_HEIGHT - 5, minimapScales[minimapZoom], map->x,
        map->z
    };
}
static double chart_x(const struct ChartView *v, double x) {
    return (v->left + v->right) * .5 + (x - v->x) / v->scale;
}
static double chart_y(const struct ChartView *v, double z) {
    return (v->top + v->bottom) * .5 + (z - v->z) / v->scale;
}
static int hovered_course(const struct CourseMap *map, const struct ChartView *v) {
    int hit = -1;
    double nearest = 9;
    if (cursorY < v->top || cursorY >= v->bottom)
        return -1;
    for (int i = 0; i < map->count; i++) {
        if (!map->points[i].visible)
            continue;
        double d =
            hypot(cursorX - chart_x(v, map->points[i].x), cursorY - chart_y(v, map->points[i].z));
        if (d < nearest) {
            hit = i;
            nearest = d;
        }
    }
    return hit;
}
bool course_atlas_input(bool available) {
    struct CourseMap map;
    struct Controller *c = gPlayer1Controller;
    if (!available || !c || gDjuiChatBoxFocus || gDjuiConsoleFocus || gDjuiPanelPauseCreated) {
        gCourseAtlasOpen = mapButtonHeld = usedMinimapZoom = false;
        zoomButtons = 0;
        return false;
    }
    if (!gCourseAtlasOpen && !mapButtonHeld && !zoomButtons && !(c->buttonPressed & D_JPAD))
        return false;
    if (!course_navigation_map(&map)) {
        gCourseAtlasOpen = mapButtonHeld = usedMinimapZoom = false;
        zoomButtons = 0;
        return false;
    }
    if (!gfx_current_dimensions.height)
        return false;
    double factor = (double) SCREEN_HEIGHT / gfx_current_dimensions.height;
    int mx = GFX_DIMENSIONS_RECT_FROM_LEFT_EDGE(0) + lround(mouse_window_x * factor);
    int my = lround(mouse_window_y * factor);
    if (!gCourseAtlasOpen) {
        if (c->buttonPressed & D_JPAD) {
            mapButtonHeld = true;
            usedMinimapZoom = false;
        }
        u16 buttons = c->buttonDown & (U_CBUTTONS | D_CBUTTONS);
        if (mapButtonHeld && (c->buttonDown & D_JPAD)) {
            u16 fresh = buttons & ~zoomButtons;
            if (fresh) {
                int change = !!(fresh & D_CBUTTONS) - !!(fresh & U_CBUTTONS);
                minimapZoom = MAX(0, MIN((int) ARRAY_COUNT(minimapScales) - 1, minimapZoom + change));
                usedMinimapZoom = true;
            }
            zoomButtons = buttons;
            c->extStickY = 0;
        } else {
            // Keep the camera from seeing a held C button as a new press after the chord.
            zoomButtons &= buttons;
        }
        if (zoomButtons) {
            c->buttonDown &= ~zoomButtons;
            c->buttonPressed &= ~zoomButtons;
            c->extStickY = 0;
        }
        if (!mapButtonHeld || (c->buttonDown & D_JPAD))
            return false;
        mapButtonHeld = false;
        if (usedMinimapZoom)
            return false;
        gCourseAtlasOpen = true;
        atlasX = map.x;
        atlasZ = map.z;
        // Frame the surveyed ground on first open, from a short walk to a regional journey.
        struct ChartView frame = chart_view(&map);
        double scale = atlasScales[0];
        for (const struct MapPatch *p = map.patches; p; p = p->next) {
            double dx = fabs((p->x + .5) * MAP_PATCH - atlasX) + MAP_PATCH * .5;
            double dz = fabs((p->z + .5) * MAP_PATCH - atlasZ) + MAP_PATCH * .5;
            scale = fmax(scale, fmax(dx * 2 / (frame.right - frame.left - 12),
                                     dz * 2 / (frame.bottom - frame.top - 12)));
        }
        atlasZoom = 0;
        while (atlasZoom + 1 < (int) ARRAY_COUNT(atlasScales) && atlasScales[atlasZoom] < scale)
            atlasZoom++;
        cursorX = SCREEN_WIDTH / 2;
        cursorY = (24 + SCREEN_HEIGHT - 30) / 2;
        lastMouseX = mx;
        lastMouseY = my;
        dragging = false;
        return true;
    }
    if (c->buttonPressed & (D_JPAD | B_BUTTON | START_BUTTON)) {
        gCourseAtlasOpen = false;
        return true;
    }
    struct ChartView v = chart_view(&map);
    if (mx != lastMouseX || my != lastMouseY || mouse_window_buttons || mouse_scroll_y) {
        cursorX = mx;
        cursorY = my;
    }
    bool drag = (mouse_window_buttons & R_MOUSE_BUTTON) != 0;
    if (drag && dragging) {
        atlasX -= (mx - lastMouseX) * (double) v.scale;
        atlasZ -= (my - lastMouseY) * (double) v.scale;
    }
    dragging = drag;
    lastMouseX = mx;
    lastMouseY = my;
    if (c->stickMag > 8) {
        atlasX += c->stickX * .09 * v.scale;
        atlasZ -= c->stickY * .09 * v.scale;
        cursorX = (v.left + v.right) / 2;
        cursorY = (v.top + v.bottom) / 2;
    }
    int zoom = atlasZoom;
    if ((c->buttonPressed & U_CBUTTONS) || mouse_scroll_y > 0)
        zoom--;
    if ((c->buttonPressed & D_CBUTTONS) || mouse_scroll_y < 0)
        zoom++;
    atlasZoom = MAX(0, MIN(zoom, (int) ARRAY_COUNT(atlasScales) - 1));
    int delta = v.scale - atlasScales[atlasZoom];
    atlasX += (cursorX - (v.left + v.right) * .5) * delta;
    atlasZ += (cursorY - (v.top + v.bottom) * .5) * delta;
    v = chart_view(&map);
    if ((c->buttonPressed & A_BUTTON) || (mouse_window_buttons_pressed & L_MOUSE_BUTTON)) {
        int hit = hovered_course(&map, &v);
        if (hit >= 0)
            course_navigation_select(hit);
    }
    return true;
}
static void map_rect(int x, int y, int w, int h, u16 color) {
    if (w <= 0 || h <= 0)
        return;
    gDPSetFillColor(gDisplayListHead++, ((u32) color << 16) | color);
    gDPFillRectangle(gDisplayListHead++, x, y, x + w - 1, y + h - 1);
}
static void chart_patch(const struct MapPatch *p, const struct ChartView *v) {
    double px = chart_x(v, p->x * (double) MAP_PATCH), py = chart_y(v, p->z * (double) MAP_PATCH);
    double cell = (double) MAP_SAMPLE / v->scale;
    if (px + cell * MAP_PATCH_SIDE < v->left || px >= v->right || py + cell * MAP_PATCH_SIDE < v->top
        || py >= v->bottom)
        return;
    int step = MAX(1, MIN(v->scale / MAP_SAMPLE, MAP_PATCH_SIDE));
    for (int z = 0; z < MAP_PATCH_SIDE; z += step) {
        int top = floor(py + z * cell),
            bottom = MIN(v->bottom, MAX(top + 1, (int) floor(py + (z + step) * cell)));
        top = MAX(top, v->top);
        if (top >= bottom)
            continue;
        for (int x = 0; x < MAP_PATCH_SIDE;) {
            u16 color = p->colors[z][x];
            int start = x;
            do {
                x += step;
            } while (x < MAP_PATCH_SIDE && color == p->colors[z][x]);
            if (!color)
                continue;
            int left = floor(px + start * cell);
            int right = MIN(v->right, MAX(left + 1, (int) floor(px + x * cell)));
            left = MAX(left, v->left);
            map_rect(left, top, right - left, bottom - top, color);
        }
    }
}
static void chart_terrain(const struct CourseMap *map, const struct ChartView *v) {
    map_rect(v->left, v->top, v->right - v->left, v->bottom - v->top, CHART_FOG);
    // Align the uncharted grid to world coordinates so it stays fixed while panning.
    int grid = 32;
    int x0 = (int) fmod(chart_x(v, 0) - v->left, grid);
    int y0 = (int) fmod(chart_y(v, 0) - v->top, grid);
    for (int x = v->left + (x0 + grid) % grid; x < v->right; x += grid)
        for (int y = v->top + (y0 + grid) % grid; y < v->bottom; y += grid)
            map_rect(x, y, 1, 1, GPACK_RGBA5551(77, 93, 109, 255));
    if (gCourseAtlasOpen) {
        for (const struct MapPatch *p = map->patches; p; p = p->next)
            chart_patch(p, v);
    } else {
        // A local HUD view touches only a handful of hash buckets, even after a long expedition.
        double half = (v->right - v->left) * .5 * v->scale;
        s64 x0 = floor((v->x - half) / MAP_PATCH), x1 = floor((v->x + half) / MAP_PATCH);
        s64 z0 = floor((v->z - half) / MAP_PATCH), z1 = floor((v->z + half) / MAP_PATCH);
        for (s64 z = z0; z <= z1; z++)
            for (s64 x = x0; x <= x1; x++) {
                const struct MapPatch *p = course_map_patch(x, z);
                if (p)
                    chart_patch(p, v);
            }
    }
}
static void chart_star(int x, int y, u16 color) {
    map_rect(x - 1, y - 4, 3, 8, CHART_INK);
    map_rect(x - 4, y - 2, 9, 4, CHART_INK);
    map_rect(x - 3, y + 1, 7, 3, CHART_INK);
    map_rect(x, y - 3, 1, 7, color);
    map_rect(x - 3, y - 1, 7, 2, color);
    map_rect(x - 2, y + 1, 5, 1, color);
    map_rect(x - 2, y + 2, 1, 1, color);
    map_rect(x + 2, y + 2, 1, 1, color);
}
static void render_course_map(void) {
    struct CourseMap map;
    if (course_painting_hint()) {
        gSPDisplayList(gDisplayListHead++, dl_ia_text_begin);
        gDPSetEnvColor(gDisplayListHead++, 255, 244, 190, 255);
        print_generic_ascii_string(16, 24,
                                   "Earn a star at the overworld entrance to use this painting.");
        gSPDisplayList(gDisplayListHead++, dl_ia_text_end);
    }
    if (!course_navigation_map(&map))
        return;
    struct ChartView v = chart_view(&map);
    const int l = v.left, r = v.right, t = v.top, b = v.bottom;
    const char *target = NULL;
    gDPPipeSync(gDisplayListHead++);
    gDPSetCycleType(gDisplayListHead++, G_CYC_FILL);
    map_rect(l - 2, gCourseAtlasOpen ? 0 : t - 2, r - l + 4,
             gCourseAtlasOpen ? SCREEN_HEIGHT : b - t + 4, CHART_INK);
    map_rect(l - 1, t - 1, r - l + 2, b - t + 2, CHART_GOLD);
    chart_terrain(&map, &v);
    int playerX = lround(chart_x(&v, map.x)), playerY = lround(chart_y(&v, map.z));
    static const u32 pins[] = { 0xeb6558, 0xa5a9cf, 0x66cffa, 0xd0f5ff, 0xf39ad2, 0x51dcd0,
                                0xf58e72, 0xb198d8, 0x9ddb72, 0xb79977, 0xb2efdf, 0xfb7748,
                                0xdda469, 0x588adf, 0xa5a2fe, 0xc7505c, 0x99bbf2, 0x5fa7ab,
                                0x90ad60, 0x76dd8c, 0xcf8c52, 0xecabd0, 0xa4caf7, 0xab6ed8 };
    for (int i = 0; i < map.count; i++) {
        struct CourseMapPoint p = map.points[i];
        if (!p.visible)
            continue;
        double x = chart_x(&v, p.x), y = chart_y(&v, p.z);
        if (p.target)
            target = p.name;
        if (p.target && !gCourseAtlasOpen) {
            double dx = x - playerX, dy = y - playerY;
            double clip = fmax(1, fmax(fabs(dx), fabs(dy)) / ((r - l) * .5 - 5));
            x = playerX + dx / clip;
            y = playerY + dy / clip;
            double len = hypot(x - playerX, y - playerY);
            for (int d = 6; d < len - 3; d += 5)
                map_rect(lround(playerX + (x - playerX) * d / len),
                         lround(playerY + (y - playerY) * d / len), 2, 1, CHART_WHITE);
        }
        if (x < l + 4 || x > r - 4 || y < t + 4 || y > b - 4)
            continue;
        u32 rgb = pins[i];
        u16 color = p.next ? CHART_GOLD : GPACK_RGBA5551(rgb >> 16, (rgb >> 8) & 255, rgb & 255, 255);
        if (p.target) {
            map_rect(x - 5, y - 5, 3, 1, CHART_WHITE);
            map_rect(x + 3, y + 5, 3, 1, CHART_WHITE);
        }
        chart_star(lround(x), lround(y), color);
    }
    if (playerX >= l + 4 && playerX <= r - 4 && playerY >= t + 4 && playerY <= b - 4) {
        map_rect(playerX - 2, playerY - 2, 5, 5, CHART_INK);
        map_rect(playerX - 1, playerY - 1, 3, 3, CHART_WHITE);
        map_rect(playerX - 1 + lround(3 * sins(map.yaw)), playerY - 1 + lround(3 * coss(map.yaw)), 3, 3,
                 GPACK_RGBA5551(244, 65, 54, 255));
    }
    if (gCourseAtlasOpen && cursorY >= t && cursorY < b) {
        map_rect(cursorX - 4, cursorY, 3, 1, CHART_WHITE);
        map_rect(cursorX + 2, cursorY, 3, 1, CHART_WHITE);
        map_rect(cursorX, cursorY - 4, 1, 3, CHART_WHITE);
        map_rect(cursorX, cursorY + 2, 1, 3, CHART_WHITE);
    }
    if (gCourseAtlasOpen)
        chart_star(l + 11, 12, CHART_GOLD);
    gDPPipeSync(gDisplayListHead++);
    gDPSetCycleType(gDisplayListHead++, G_CYC_1CYCLE);
    gSPDisplayList(gDisplayListHead++, dl_ia_text_begin);
    gDPSetEnvColor(gDisplayListHead++, 255, 226, 142, 255);
    if (gCourseAtlasOpen) {
        print_generic_ascii_string(l + 22, SCREEN_HEIGHT - 18, "Expedition Atlas");
        char coords[96];
        if (cursorY >= t && cursorY < b) {
            snprintf(coords, sizeof(coords), "X %.0f   Z %.0f",
                     v.x + (cursorX - (l + r) * .5) * v.scale,
                     v.z + (cursorY - (t + b) * .5) * v.scale);
            print_generic_ascii_string(r - 8 - ceilf(get_generic_ascii_string_width(coords)),
                                       SCREEN_HEIGHT - 18, coords);
        }
        int hit = hovered_course(&map, &v);
        char label[96];
        if (hit >= 0)
            snprintf(label, sizeof(label), "%s   %s", map.points[hit].name,
                     map.points[hit].next ? "Next discovery" : "Visited");
        else
            snprintf(label, sizeof(label), "Waypoint   %s", target ? target : "None");
        print_generic_ascii_string(l + 8, 16, label);
        gDPSetEnvColor(gDisplayListHead++, 214, 226, 233, 255);
        print_generic_ascii_string(l + 8, 3,
                                   "Right drag   Pan       Wheel   Zoom       Click   Waypoint");
    } else if (map.caveWarning || map.nearby) {
        print_generic_ascii_string(l, SCREEN_HEIGHT - t + 4,
                                   map.caveWarning ? "Poison gas below" : map.nearby);
    }
    gSPDisplayList(gDisplayListHead++, dl_ia_text_end);
}
