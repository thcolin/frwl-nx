// 16:9 (game::g_wide). The game still lays its picture out on 640x480, which the renderer then draws 4/3 wider: a camera
// that draws to the screen sees that much more at its sides, its height of view kept, and what is flat is squeezed back.
// Each HUD widget keeps its shape, anchored left, centre or right by where it sits in its view; the Flash menus and
// the films stay 4:3 in the middle. From 007FRWL-XBERecomp by TGP482 (view.cpp, hud.cpp), split screen added.
#include <algorithm>
#include <cmath>
#include <cstring>
#include <mutex>
#include <vector>

#include "game/match.h"
#include "game/options.h"
#include "xdk/d3d8.h"
#include "xdk/hle.h"

using namespace kernel;

namespace {

constexpr float kWider = 4.0f / 3.0f;  // 16:9 over 4:3
constexpr float kNarrow = 1 / kWider;

// RwCamera and RwRaster
constexpr uint32_t kCameraProjection = 0x14;  // 1 perspective, 2 parallel
constexpr uint32_t kCameraRaster = 0x60;
constexpr uint32_t kCameraViewWindow = 0x68;  // x, y half extents at distance 1
constexpr uint32_t kCameraRecipViewWindow = 0x70;
constexpr uint32_t kRasterWidth = 0x0C, kRasterHeight = 0x10;
constexpr uint32_t kPerspective = 1;

// UI widget, told apart by its Draw
constexpr uint32_t kVtableDraw = 0x04;
constexpr uint32_t kImageDraw = 0x3581E0;
constexpr uint32_t kImageWidth = 0x28;  // share of the screen
constexpr uint32_t kImageScale = 0x4C;
constexpr uint32_t kImagePivotX = 0x50;  // share of the width left of the position
constexpr uint32_t kMeterDraw = 0x399B20;
constexpr uint32_t kMeterWidth = 0x94;
constexpr uint32_t kBarDraw = 0x359080;

// Im2D vertex: x, y, z, rhw, colour, u, v
constexpr uint32_t kVertexStride = 0x1C;
constexpr uint32_t kVertexColour = 0x10;
constexpr uint32_t kIm2DRenderPrimitive = 0x278AB0;
constexpr uint32_t kMaxBarVertices = 256;

constexpr float kScreenWidth = 640;
constexpr float kOff = -1, kLeft = 0, kCentre = 0.5f, kRight = 1;

thread_local float g_anchor = kOff;
thread_local bool g_film = false, g_menu = false, g_bar = false;

// the whole screen's views, or split screen's: 640x480, 640x240, 320x240. Shadow maps and the like are smaller
bool DrawsToScreen(uint32_t camera) {
    if (R32(camera + kCameraProjection) != kPerspective) return false;
    const uint32_t raster = R32(camera + kCameraRaster);
    if (!raster) return false;
    const uint32_t w = R32(raster + kRasterWidth), h = R32(raster + kRasterHeight);
    return (w == 640 && (h == 480 || h == 240)) || (w == 320 && h == 240);
}

// The markers over the players and the bomb, one object a view (0xE3522 to 0xE3D9B): their widgets follow a point of the
// scene, so they are squeezed about their own middle and not towards a side
constexpr uint32_t kPlayerMarkers = 0x1088, kPlayers = 4;  // a group of widgets each
constexpr uint32_t kBombIcon = 0x104C, kBombMarker = 0x1050;
constexpr uint32_t kWidgetX = 0x0C, kWidgetChild = 0x18, kWidgetNext = 0x1C;

thread_local float g_pivot = 0;  // with kPivot: a share of the view
constexpr float kPivot = -2, kOwnMiddle = -3;
// Their groups, by object. Only compared with the widgets being drawn, never read: the game frees them with the level
struct Markers {
    uint32_t object, groups[kPlayers + 2];
};
Markers g_markers[4] = {};
// the group just met in the tree walk, and whether the walk is inside one
thread_local bool g_marker_next = false, g_in_marker = false;

void NoteMarkers(uint32_t object) {
    static uint32_t next = 0;
    Markers* m = std::find_if(std::begin(g_markers), std::end(g_markers), [&](const Markers& k) { return k.object == object; });
    if (m == std::end(g_markers)) m = &g_markers[next++ % std::size(g_markers)];
    m->object = object;
    for (uint32_t i = 0; i < kPlayers; i++) m->groups[i] = R32(object + kPlayerMarkers + 4 * i);
    m->groups[kPlayers] = R32(object + kBombIcon);
    m->groups[kPlayers + 1] = R32(object + kBombMarker);
}

bool IsMarker(uint32_t widget) {
    for (const Markers& m : g_markers)
        if (std::find(std::begin(m.groups), std::end(m.groups), widget) != std::end(m.groups)) return true;
    return false;
}

// the first image of a marker is its background
uint32_t FirstImage(uint32_t widget, int depth = 0) {
    if (R32(R32(widget) + kVtableDraw) == kImageDraw) return widget;
    if (depth > 3) return 0;
    for (uint32_t c = R32(widget + kWidgetChild); c; c = R32(c + kWidgetNext))
        if (uint32_t found = FirstImage(c, depth + 1)) return found;
    return 0;
}

struct Span {
    float left, right;
};

// a widget's share of its view, from its position's
Span WidgetSpan(uint32_t widget, float x) {
    const uint32_t draw = R32(R32(widget) + kVtableDraw);
    if (draw == kMeterDraw) return {x, x + G<float>(widget + kMeterWidth)};
    if (draw != kImageDraw && draw != kBarDraw) return {x, x};
    const float width = G<float>(widget + kImageWidth) * G<float>(widget + kImageScale);
    const float left = draw == kBarDraw ? x : x - G<float>(widget + kImagePivotX) * width;
    return {left, left + width};
}

float AnchorFor(Span span) {
    constexpr float kMiddleBand = 0.125f;  // a widget this near the middle stays centred
    if (span.left <= 0 && span.right >= 1) return kOff;
    const float middle = (span.left + span.right) / 2;
    if (std::fabs(middle - kCentre) < kMiddleBand) return kCentre;
    return middle < kCentre ? kLeft : kRight;
}

// the width of the view being drawn, 0 for a smaller target, such as the radar's map
float ViewWidth() {
    constexpr uint32_t kSmallestView = 272;  // four views, inside the TV's safe area
    std::lock_guard<std::recursive_mutex> lock(d3d::Lock());
    const uint32_t w = d3d::State().viewport.w;
    return w >= kSmallestView ? float(w) : 0;
}

float& X(uint32_t vertices, uint32_t i) { return G<float>(vertices + i * kVertexStride); }

// A menu shape that reaches a 4:3 side, the backdrop, is drawn again in black over the room beside it, with its own
// alpha, so that a fade darkens it too
void DrawSideBar(X86Context& ctx, uint32_t type, uint32_t vertices, uint32_t count, float edge) {
    static const uint32_t bar = mem::AllocSystem(kMaxBarVertices * kVertexStride);
    if (count > kMaxBarVertices) return;
    const auto reaches = [&](float x) { return edge == 0 ? x < 0.5f : x > edge - 0.5f; };
    float end = edge;  // backdrops go a little past the side
    for (uint32_t i = 0; i < count; i++) end = edge == 0 ? std::min(end, X(vertices, i)) : std::max(end, X(vertices, i));
    if (!reaches(end)) return;
    bool any = false;
    std::memcpy(HostPtr(bar), HostPtr(vertices), count * kVertexStride);
    for (uint32_t i = 0; i < count; i++) {
        float& x = X(bar, i);
        any |= reaches(x);
        x = reaches(x) ? edge : kScreenWidth / 2 + (end - kScreenWidth / 2) * kNarrow;
        const uint32_t colour = bar + i * kVertexStride + kVertexColour;
        W32(colour, R32(colour) & 0xFF000000);
    }
    if (!any) return;
    g_bar = true;
    CallGuest(ctx, kIm2DRenderPrimitive, {type, bar, count});
    g_bar = false;
}

// The Flash player also draws each player's own panels, such as who killed them, over their view: these stay in its
// middle. While a menu pauses the match, all is the menu's.
float MenuMiddle(float left, float right, float y) {
    constexpr uint32_t kPauses = 0x8375C0, kPlayerCount = 0x54, kOptions = 0x77F708;
    constexpr float kHalf = kScreenWidth / 2;
    const unsigned ports = game::MatchPorts();
    if (!ports || !game::MatchPlayed() || R32(kPauses) || (left < kHalf && right > kHalf)) return kHalf;
    const uint32_t players = R32(R32(kOptions) + kPlayerCount);
    if (players < 3 || (players == 3 && y > 240)) return kHalf;
    return left < kHalf ? kHalf / 2 : kHalf * 3 / 2;
}

}  // namespace

// RwCameraSetViewWindow(camera, window), cdecl. The width comes from the height: a window set twice stays the same
X86_EXTERN_FUNC(__imp__sub_00264900);
X86_FUNC(sub_00264900) {
    const uint32_t camera = R32(ctx.esp + 4);
    __imp__sub_00264900(ctx, base);
    if (!DrawsToScreen(camera)) return;
    float& x = G<float>(camera + kCameraViewWindow);
    const float y = G<float>(camera + kCameraViewWindow + 4);
    if (x <= 0 || y <= 0) return;
    // the game's own shape for this raster, or one already widened here
    const uint32_t raster = R32(camera + kCameraRaster);
    const float shape = float(R32(raster + kRasterWidth)) / float(R32(raster + kRasterHeight));
    const auto near = [&](float r) { return std::fabs(x / y / r - 1) < 0.02f; };
    if (!near(shape) && !near(shape * kWider)) return;
    x = y * shape * (game::g_wide ? kWider : 1);
    G<float>(camera + kCameraRecipViewWindow) = 1 / x;
}

// where a marker's point falls on its view, thiscall on the markers' object
X86_EXTERN_FUNC(__imp__sub_00014ED0);
X86_FUNC(sub_00014ED0) {
    NoteMarkers(ctx.ecx);
    __imp__sub_00014ED0(ctx, base);
}

// a marker's arrow, thiscall on the same
X86_EXTERN_FUNC(__imp__sub_00017ADB);
X86_FUNC(sub_00017ADB) {
    if (game::g_wide) g_anchor = kOwnMiddle;
    __imp__sub_00017ADB(ctx, base);
    g_anchor = kOff;
}

// the walk of a list of widgets, thiscall; after a widget's Draw it calls itself for the widget's children
X86_EXTERN_FUNC(__imp__sub_003583B0);
X86_FUNC(sub_003583B0) {
    const bool was = g_in_marker;
    g_in_marker |= g_marker_next;
    g_marker_next = false;
    __imp__sub_003583B0(ctx, base);
    g_in_marker = was;
}

// in the walk, before a widget's Draw: esi the widget, [esp] its position in shares of the view
void WideWidgetBegin(X86Context& ctx, uint8_t*) {
    if (!game::g_wide) return;
    g_marker_next = false;
    if (!g_in_marker && IsMarker(ctx.esi)) {
        const uint32_t image = FirstImage(ctx.esi);
        const float width = image ? G<float>(image + kImageWidth) * G<float>(image + kImageScale) : 0;
        g_pivot = G<float>(ctx.esi + kWidgetX) + width / 2;
        g_marker_next = true;
    }
    if (g_marker_next || g_in_marker) {
        g_anchor = kPivot;
        return;
    }
    g_anchor = AnchorFor(WidgetSpan(ctx.esi, G<float>(R32(ctx.esp))));
}

void WideWidgetEnd(X86Context&, uint8_t*) { g_anchor = kOff; }

// the Flash player's render, the menus
X86_EXTERN_FUNC(__imp__sub_002DDE7B);
X86_FUNC(sub_002DDE7B) {
    if (game::g_wide) g_anchor = kCentre, g_menu = true;
    __imp__sub_002DDE7B(ctx, base);
    g_anchor = kOff;
    g_menu = false;
}

// a film's quad over the frame, thiscall; a menu's may come inside the Flash render
X86_EXTERN_FUNC(__imp__sub_00438370);
X86_FUNC(sub_00438370) {
    g_film = game::g_wide;
    __imp__sub_00438370(ctx, base);
    g_film = false;
}

// Im2DRenderPrimitive(type, vertices, count), cdecl: the vertices moved for the call and put back after
X86_EXTERN_FUNC(__imp__sub_00278AB0);
X86_FUNC(sub_00278AB0) {
    const uint32_t type = R32(ctx.esp + 4), vertices = R32(ctx.esp + 8), count = R32(ctx.esp + 12);
    const float width = !g_bar && count && (g_film || g_anchor != kOff) ? ViewWidth() : 0;
    if (!width) return __imp__sub_00278AB0(ctx, base);
    if (g_menu && !g_film) {
        DrawSideBar(ctx, type, vertices, count, 0);
        DrawSideBar(ctx, type, vertices, count, kScreenWidth);
    }
    static thread_local std::vector<float> saved;
    saved.resize(count);
    for (uint32_t i = 0; i < count; i++) saved[i] = X(vertices, i);
    // the point that does not move
    float still = g_anchor * width;
    if (g_film || g_anchor == kOwnMiddle) {
        const auto [low, high] = std::minmax_element(saved.begin(), saved.end());
        still = (*low + *high) / 2;
    } else if (g_anchor == kPivot) {
        still = g_pivot * width;
    } else if (g_menu) {
        const auto [low, high] = std::minmax_element(saved.begin(), saved.end());
        still = MenuMiddle(*low, *high, G<float>(vertices + 4));
    }
    for (uint32_t i = 0; i < count; i++) X(vertices, i) = still + (saved[i] - still) * kNarrow;
    __imp__sub_00278AB0(ctx, base);
    for (uint32_t i = 0; i < count; i++) X(vertices, i) = saved[i];
}
