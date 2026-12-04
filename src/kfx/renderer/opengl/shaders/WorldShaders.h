#ifndef RENDERER_OPENGL_WORLDSHADERS_H
#define RENDERER_OPENGL_WORLDSHADERS_H

/** @file WorldShaders.h
 *     World tile shaders.
 */

// World rendering shaders (tile geometry only, no sprites/shadows)
constexpr const char* WORLD_VERTEX_SHADER = R"glsl(
#version 330 core
layout(location = 0) in vec3  a_pos;
layout(location = 1) in vec2  a_uv;
layout(location = 2) in float a_shade;
layout(location = 3) in vec2  a_stl;       // subtile coords for lightmap (mode 1)
layout(location = 4) in float a_camera_z;  // camera-space Z for perspective correction
layout(location = 5) in float a_layer;     // texture array layer (atlas variation)
layout(location = 6) in vec3  aWorldPos;   // pre-projection world-space position
layout(location = 7) in float a_tile;      // tile index within the atlas layer
layout(location = 8) in vec4 a_wall;       // full-color UV, layer and packed material attributes
out vec2  v_uv;
out float v_shade;
out vec2  v_stl;
flat out float v_layer;
flat out int v_tile;
out vec2 v_wall_uv;
flat out int v_wall_layer;
flat out int v_wall_edges;
flat out int v_wall_connectors;
flat out int v_team_colour;
out vec3  vWorldPos;
void main()
{
    // Perspective-correct interpolation trick: multiply clip-space position by
    // camera_z (= gl_Position.w).  The rasterizer divides by w, restoring the
    // original NDC position, but now it also perspective-corrects all varyings
    // (v_uv, v_shade, v_stl) using the per-vertex w values.
    // When camera_z == 1.0 (unknown depth), this degrades to affine (no-op).
    float w = max(a_camera_z, 1.0);
    gl_Position = vec4(a_pos.xy * w, a_pos.z * w, w);
    v_uv        = a_uv;
    v_shade     = a_shade;
    v_stl       = a_stl;
    v_layer     = a_layer;
    v_tile      = int(a_tile + 0.5);
    v_wall_uv   = a_wall.xy;
    v_wall_layer = int(a_wall.z + 0.5);
    int attributes = int(a_wall.w + 0.5);
    v_wall_edges = attributes & 15;
    v_wall_connectors = (attributes >> 4) & 15;
    v_team_colour = attributes >> 8;
    vWorldPos   = aWorldPos;
}
)glsl";

constexpr const char* WORLD_FRAGMENT_SHADER = R"glsl(
#version 330 core
in vec2  v_uv;                          // texel coords within the tile, wrapped below
in float v_shade;
in vec2  v_stl;                         // subtile coords [0..511], mode 1 only
flat in float v_layer;                  // texture array layer (atlas variation)
flat in int v_tile;                     // tile index within the layer
in vec2 v_wall_uv;
flat in int v_wall_layer;
flat in int v_wall_edges;
flat in int v_wall_connectors;
flat in int v_team_colour;
in vec3  vWorldPos;                     // world position for ceiling projection and wall panels
uniform sampler2DArray u_tile_atlas;    // R8 palette-index atlas array (unit 0)
uniform int        u_set_layer[32];     // atlas layer of each tile set, -1 = none
uniform sampler2D  u_palette;           // RGBA8 256×1 palette (unit 1)
uniform usampler2D u_lightmap;          // R16UI subtile_lightness map (unit 2), mode 1
uniform sampler2D  u_fade_table;        // R8 256x64 fade/remap LUT (unit 3), palette mode
uniform sampler2DArray u_wall_albedo;    // RGBA8 material array (unit 4)
uniform bool u_wall_albedo_available;
uniform sampler2DArray u_model_albedo;   // RGBA8 creature model textures (unit 5)
uniform bool u_model_albedo_available;
uniform int u_model_base;                // Material layers above this select a model texture
uniform sampler2DArray u_lair_albedo;    // RGBA8 lair material array (unit 6)
uniform bool u_lair_albedo_available;
uniform int u_lair_base;
uniform ivec3 u_standard_wall_layers;  // Earth top, Standard facing, Standard inset
uniform ivec2 u_standard_connector_layers;  // Connector facing and top
uniform ivec2 u_standard_floor_layers;
uniform ivec2 u_dirt_path_layers;
uniform ivec2 u_water_layers;            // Surface and foam
uniform int u_lava_layer;
uniform ivec2 u_blood_toxic_layers;    // Blood shore texture, toxic waste surface
uniform ivec3 u_room_floor_layers;       // First floor layer of each room kit
uniform ivec3 u_work_room_floors;
uniform ivec2 u_treasury_wall_layers;
uniform ivec4 u_lair_pen_wall_layers;    // First and last wall layer for each kit
uniform int u_treasury_trim_layer;
uniform ivec2 u_treasury_gold_layers;
uniform int u_pen_prop_layer;
uniform int u_pen_prop_coverage_layer;
uniform float u_water_time;
uniform int u_reinforced_top_layer;
uniform vec3 u_team_colours[9];         // COLOURS_COUNT, indexed by player colour
uniform int u_heart_core_layer;
uniform int u_gateway_stone_layer;
uniform int u_ceiling_rock_layer;
uniform ivec2 u_wall_panel_layers;
uniform ivec2 u_work_room_panels;
uniform ivec2 u_extra_room_panels;
uniform ivec2 u_nexus_room_panels;
uniform ivec2 u_nexus_room_floors;
uniform ivec2 u_extra_room_floors;      // First interior layer of the first and last kit, four layers apart
uniform ivec2 u_foundry_cutouts;
uniform ivec2 u_casino_layers;
uniform mat3 u_wall_colour_matrix;      // Global screen fades and tints
uniform vec3 u_wall_colour_offset;
uniform float      u_fullbright;        // 0=normal shading, 1=bypass shade
uniform float      u_ambient;           // darkness floor added to shade [0,1]
uniform float      u_shade_scale;       // brightness multiplier (1.0=original)
uniform float      u_shade_gamma;       // shade curve exponent  (1.0=linear)
uniform int        u_lighting_mode;     // 0=software-accurate, 1=modern (Phase 3+)
uniform int        u_darkness_mode;     // 0=linear, 1=palette LUT, 2=animated fog
uniform int        u_tile_filter;       // 0=nearest, 1=palette-correct bilinear
uniform float      u_missing_tile;      // 1.0 = no valid atlas bound — show diagnostic
uniform float      u_time;             // seconds since start (fog animation)
uniform float      u_fog_speed;        // fog scroll speed multiplier
uniform float      u_fog_density;      // fog opacity [0,1]
out vec4 fragColor;

// Simple 2D hash for procedural noise (fog mode)
float hash21(vec2 p)
{
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

// Value noise with smooth interpolation
float noise2d(vec2 p)
{
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);  // smoothstep
    float a = hash21(i);
    float b = hash21(i + vec2(1.0, 0.0));
    float c = hash21(i + vec2(0.0, 1.0));
    float d = hash21(i + vec2(1.0, 1.0));
    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

// Fractal Brownian Motion — 3 octaves
float fbm(vec2 p)
{
    float v = 0.0;
    float a = 0.5;
    for (int i = 0; i < 3; i++)
    {
        v += a * noise2d(p);
        p *= 2.0;
        a *= 0.5;
    }
    return v;
}

vec3 apply_world_fog(vec3 colour, float raw_shade)
{
    float fog_mask = 1.0 - clamp(raw_shade, 0.0, 1.0);
    if (fog_mask <= 0.01)
        return colour;
    vec2 fog_uv = gl_FragCoord.xy * 0.008
        + vec2(u_time * u_fog_speed * 0.4, u_time * u_fog_speed * 0.25);
    float fog_alpha = smoothstep(0.25, 0.65, fbm(fog_uv)) * fog_mask * u_fog_density;
    return mix(colour, vec3(0.06, 0.10, 0.06), fog_alpha);
}

vec3 shade_wall_albedo(vec3 srgb, float brightness)
{
    vec3 linear_rgb = mix(pow((srgb + 0.055) / 1.055, vec3(2.4)), srgb / 12.92,
        lessThanEqual(srgb, vec3(0.04045))) * brightness;
    return mix(1.055 * pow(linear_rgb, vec3(1.0 / 2.4)) - 0.055, linear_rgb * 12.92,
        lessThanEqual(linear_rgb, vec3(0.0031308)));
}

// Each face uses half the connector's roughly 0.92-unit width, relative
// to a 1.2-unit subtile. The adjoining face or cap uses the other half.
const float standard_connector_radius = 0.38;

vec3 standard_connector_side(vec3 wall, vec2 face_uv, int ends)
{
    bool start = face_uv.x < 0.5;
    if ((ends & (start ? 1 : 2)) == 0)
        return wall;
    float offset = face_uv.x - (start ? 0.0 : 1.0);
    vec2 uv = vec2(0.5 + offset / (2.0 * standard_connector_radius), face_uv.y);
    vec4 join = texture(u_wall_albedo, vec3(uv, float(u_standard_connector_layers.x - 1)));
    float coverage = 1.0 - smoothstep(standard_connector_radius - 0.015, standard_connector_radius, abs(offset));
    return mix(wall, join.rgb, join.a * coverage);
}

vec3 team_accent(vec3 material, vec3 team, float coverage)
{
    float luminance = dot(material, vec3(0.2126, 0.7152, 0.0722));
    return mix(material, team * (0.35 + luminance * 0.65) + luminance * 0.16, coverage);
}

float diamond_inlay(vec2 uv, float radius)
{
    vec2 offset = abs(uv - 0.5);
    return 1.0 - smoothstep(radius - 0.012, radius, offset.x + offset.y);
}

vec2 exposed_edge_distance(vec2 subtile_uv)
{
    float back = (v_wall_edges & 1) != 0 ? subtile_uv.y : 2.0;
    float front = (v_wall_edges & 2) != 0 ? 1.0 - subtile_uv.y : 2.0;
    float left = (v_wall_edges & 4) != 0 ? subtile_uv.x : 2.0;
    float right = (v_wall_edges & 8) != 0 ? 1.0 - subtile_uv.x : 2.0;
    return vec2(min(back, front), min(left, right));
}

vec3 dirt_path(vec2 slab_uv)
{
    // Both WFTO tiles are used. Blend into the same repeatable material on
    // the perimeter so changing variants never creates a line along a slab.
    vec3 earth = texture(u_wall_albedo, vec3(slab_uv.yx, float(u_dirt_path_layers.x - 1))).rgb;
    if (v_wall_layer == u_dirt_path_layers.y)
    {
        vec2 edges = min(slab_uv, 1.0 - slab_uv);
        float interior = smoothstep(0.04, 0.22, min(edges.x, edges.y));
        vec3 alternate = texture(u_wall_albedo, vec3(1.0 - slab_uv.yx, float(u_dirt_path_layers.y - 1))).rgb;
        earth = mix(earth, alternate, interior);
    }
    return earth;
}

float liquid_shore_distance(vec2 uv)
{
    vec2 edges = exposed_edge_distance(uv);
    float distance = min(edges.x, edges.y);
    // At a land corner the shore gradient continues on the diagonal water
    // subtile. This is the distance to the same corner from either face.
    for (int i = 0; i < 4; ++i)
    {
        if ((v_wall_connectors & (1 << i)) != 0)
            distance = min(distance, length(uv - vec2(float(i & 1), float(i >> 1))));
    }
    return distance;
}

vec3 water_surface(vec2 map_uv, vec2 subtile_uv)
{
    // Frequencies are whole repeats across the shared map UV period.
    vec2 swell_uv = mat2(13.0, -5.0, 4.0, 19.0) * map_uv + u_water_time * vec2(0.034, -0.019);
    vec4 swell = texture(u_wall_albedo, vec3(swell_uv,
        float(u_water_layers.x - 1)));
    vec2 flow = mat2(23.0, 8.0, -9.0, 25.0) * map_uv
        + u_water_time * vec2(-0.013, 0.029) + (swell.rg - 0.5) * 0.10;
    vec4 ripple = texture(u_wall_albedo, vec3(flow, float(u_water_layers.x - 1)));
    float reflection = clamp(swell.r * 0.65 + ripple.r * 0.35 + (ripple.a - 0.5) * 0.14, 0.0, 1.0);
    vec3 deep = mix(vec3(0.12, 0.10, 0.055), vec3(0.42, 0.43, 0.25), reflection * reflection);
    // Reflections catch where the crossed bump patterns form shallow crests.
    float glint = smoothstep(0.025, 0.13, ripple.a - swell.a) * smoothstep(0.42, 0.67, ripple.r);
    deep += vec3(0.16, 0.16, 0.09) * glint;
    float shore = liquid_shore_distance(subtile_uv);
    if (shore >= 0.78)
        return deep;
    vec3 shallow = mix(vec3(0.29, 0.26, 0.14), deep, smoothstep(0.0, 0.78, shore));
    vec3 shore_tex = texture(u_wall_albedo, vec3(map_uv * 19.0 + (ripple.rg - 0.5) * 0.06
        + u_water_time * vec2(0.012, 0.022), float(u_water_layers.y - 1))).rgb;
    float wet_edge = shore + (swell.r - 0.5) * 0.11;
    float foam = smoothstep(0.26, 0.67, shore_tex.r) * (1.0 - smoothstep(0.04, 0.32, wet_edge));
    return mix(shallow, vec3(0.54, 0.53, 0.41), foam * 0.44);
}

vec3 lava_surface(vec2 map_uv, vec2 subtile_uv, out float heat)
{
    float layer = float(u_lava_layer - 1);
    vec2 flow = mat2(13.0, -4.0, 5.0, 16.0) * map_uv + u_water_time * vec2(0.025, 0.018);
    vec4 swirl = texture(u_wall_albedo, vec3(7.0 * map_uv - u_water_time * vec2(0.015, 0.010), layer));
    vec4 lava = texture(u_wall_albedo, vec3(flow + (swirl.rg - 0.5) * 0.16, layer));
    float shore = liquid_shore_distance(subtile_uv);
    float molten = smoothstep(0.13, 0.55, shore + (lava.a - 0.5) * 0.19);
    heat = molten * (0.18 + 0.42 * lava.a);
    return mix(lava.rgb * vec3(0.28, 0.24, 0.20), lava.rgb * vec3(1.0, 0.84, 0.75), molten);
}

vec3 blood_surface(vec2 map_uv, vec2 subtile_uv)
{
    // The water swell and ripple patterns, coloured as the WFTO blood tint.
    vec2 swell_uv = mat2(13.0, -5.0, 4.0, 19.0) * map_uv + u_water_time * vec2(0.022, -0.012);
    vec4 swell = texture(u_wall_albedo, vec3(swell_uv, float(u_water_layers.x - 1)));
    vec2 flow = mat2(23.0, 8.0, -9.0, 25.0) * map_uv
        + u_water_time * vec2(-0.008, 0.018) + (swell.rg - 0.5) * 0.08;
    vec4 ripple = texture(u_wall_albedo, vec3(flow, float(u_water_layers.x - 1)));
    float sheen = clamp(swell.r * 0.65 + ripple.r * 0.35 + (ripple.a - 0.5) * 0.14, 0.0, 1.0);
    vec3 deep = mix(vec3(0.10, 0.008, 0.008), vec3(0.42, 0.05, 0.04), sheen * sheen);
    float glint = smoothstep(0.025, 0.13, ripple.a - swell.a) * smoothstep(0.42, 0.67, ripple.r);
    deep += vec3(0.22, 0.06, 0.05) * glint;
    float shore = liquid_shore_distance(subtile_uv);
    if (shore >= 0.78)
        return deep;
    vec3 shallow = mix(vec3(0.24, 0.03, 0.025), deep, smoothstep(0.0, 0.78, shore));
    vec3 clot = texture(u_wall_albedo, vec3(map_uv * 19.0 + (ripple.rg - 0.5) * 0.06
        + u_water_time * vec2(0.008, 0.014), float(u_blood_toxic_layers.x - 1))).rgb;
    float edge = smoothstep(0.26, 0.67, dot(clot, vec3(0.6, 0.3, 0.1)))
        * (1.0 - smoothstep(0.04, 0.32, shore + (swell.r - 0.5) * 0.11));
    return mix(shallow, vec3(0.30, 0.02, 0.02), edge * 0.6);
}

float bubble_field(vec2 p, float time)
{
    // One bubble per cell, each with its own rise and burst phase.
    vec2 cell = floor(p);
    vec2 local = fract(p);
    vec2 seed = fract(sin(vec2(dot(cell, vec2(127.1, 311.7)), dot(cell, vec2(269.5, 183.3)))) * 43758.5453);
    float phase = fract(time * (0.18 + 0.22 * seed.x) + seed.y);
    vec2 centre = 0.25 + 0.5 * seed;
    float radius = 0.06 + 0.22 * phase;
    float d = length(local - centre);
    float ring = smoothstep(radius - 0.05, radius, d) * (1.0 - smoothstep(radius, radius + 0.025, d));
    float dome = 1.0 - smoothstep(0.0, radius, d);
    // Swell, then pop in the last tenth of the cycle.
    float alive = 1.0 - smoothstep(0.86, 0.96, phase);
    return (ring * 0.9 + dome * 0.35) * alive * step(0.35, seed.x);
}

vec3 toxic_surface(vec2 map_uv, vec2 subtile_uv, out float heat)
{
    float layer = float(u_blood_toxic_layers.y - 1);
    vec2 flow = mat2(13.0, -4.0, 5.0, 16.0) * map_uv + u_water_time * vec2(0.014, 0.010);
    vec4 swirl = texture(u_wall_albedo, vec3(7.0 * map_uv - u_water_time * vec2(0.009, 0.006), layer));
    vec4 sludge = texture(u_wall_albedo, vec3(flow + (swirl.rg - 0.5) * 0.16, layer));
    float shore = liquid_shore_distance(subtile_uv);
    float wet = smoothstep(0.13, 0.55, shore + (sludge.a - 0.5) * 0.19);
    float bubbles = bubble_field(map_uv * 96.0 + (swirl.rg - 0.5) * 0.6, u_water_time * 0.06)
        + 0.7 * bubble_field(map_uv * 61.0 + 17.3, u_water_time * 0.045);
    bubbles *= wet;
    heat = wet * (0.10 + 0.30 * sludge.a) + bubbles * 0.25;
    vec3 colour = mix(sludge.rgb * vec3(0.22, 0.28, 0.16), sludge.rgb, wet);
    return colour + vec3(0.30, 0.55, 0.10) * bubbles;
}

vec3 room_floor(vec2 uv, int interior_layer, float trim_width)
{
    // Array order is interior, straight edge, corner and isolated slab.
    float interior = float(interior_layer - 1);
    float edge_layer = interior + 1.0;
    float corner_layer = interior + 2.0;
    if (v_wall_edges == 15)
        return texture(u_wall_albedo, vec3(uv, interior + 3.0)).rgb;

    // The supplied edge runs down the left of its tile. The supplied corner
    // adds the top edge. Rotate those authored patterns around the room.
    vec2 around[4] = vec2[4](vec2(uv.y, 1.0 - uv.x), vec2(1.0 - uv.y, uv.x), uv, 1.0 - uv);
    vec2 corners[4] = vec2[4](uv, around[0], around[1], around[3]);
    int corner_edges[4] = int[4](5, 9, 6, 10);
    for (int side = 0; side < 4; ++side)
        if (v_wall_edges == (1 << side))
            return texture(u_wall_albedo, vec3(around[side], edge_layer)).rgb;
    for (int corner = 0; corner < 4; ++corner)
        if (v_wall_edges == corner_edges[corner])
            return texture(u_wall_albedo, vec3(corners[corner], corner_layer)).rgb;

    // Opposite sides and dead ends use the same authored trim over the
    // interior tile. Leave the centre of narrow branches clear.
    vec3 tile = texture(u_wall_albedo, vec3(uv, interior)).rgb;
    for (int side = 0; side < 4; ++side)
    {
        if ((v_wall_edges & (1 << side)) == 0)
            continue;
        vec2 edge_uv = around[side];
        vec3 edge = texture(u_wall_albedo, vec3(edge_uv, edge_layer)).rgb;
        tile = mix(tile, edge, 1.0 - smoothstep(trim_width, trim_width + 0.06, edge_uv.x));
    }
    for (int corner = 0; corner < 4; ++corner)
    {
        int edges = corner_edges[corner];
        if ((v_wall_edges & edges) != edges)
            continue;
        vec2 corner_uv = corners[corner];
        vec3 trim = texture(u_wall_albedo, vec3(corner_uv, corner_layer)).rgb;
        tile = mix(tile, trim, 1.0 - smoothstep(trim_width + 0.03, trim_width + 0.09, max(corner_uv.x, corner_uv.y)));
    }
    return tile;
}

vec3 standard_wall_top(vec2 slab_uv, vec2 subtile_uv, vec3 team)
{
    vec3 earth = texture(u_wall_albedo, vec3(slab_uv, float(u_standard_wall_layers.x - 1))).rgb;
    // A single inset per slab, slightly smaller than the central subtile.
    vec2 inset_uv = (slab_uv - 0.5) / 0.24 + 0.5;
    vec4 inset = texture(u_wall_albedo, vec3(inset_uv, float(u_standard_wall_layers.z - 1)));
    if (v_team_colour != 0)
        inset.rgb = team_accent(inset.rgb, team, diamond_inlay(inset_uv, 0.155));
    vec2 bounds = step(vec2(0.0), inset_uv) * step(inset_uv, vec2(1.0));
    vec3 surface = mix(earth, inset.rgb, inset.a * bounds.x * bounds.y);

    // Exposed edges in WallFaceDirection order. Leave earth continuous
    // between adjacent full-height columns.
    vec2 edge = exposed_edge_distance(subtile_uv);
    float distance = min(edge.x, edge.y);
    float along = edge.x < edge.y ? slab_uv.x : slab_uv.y;
    // Reuse the model's upper course as the narrow top of the masonry facing.
    vec2 stone_uv = vec2(along, mix(0.008, 0.032, clamp(distance / 0.13, 0.0, 1.0)));
    vec3 coping = texture(u_wall_albedo, vec3(stone_uv, float(u_standard_wall_layers.y - 1))).rgb;
    surface = mix(coping, surface, smoothstep(0.10, 0.13, distance));

    vec2 corner = step(vec2(0.5), subtile_uv);
    int corner_index = int(corner.x) + 2 * int(corner.y);
    if ((v_wall_connectors & (1 << corner_index)) != 0)
    {
        vec2 offset = subtile_uv - corner;
        vec2 uv = 0.5 + offset / (2.0 * standard_connector_radius);
        vec4 join = texture(u_wall_albedo, vec3(uv, float(u_standard_connector_layers.y - 1)));
        float corner_distance = max(abs(offset.x), abs(offset.y));
        float coverage = 1.0 - smoothstep(standard_connector_radius - 0.015, standard_connector_radius, corner_distance);
        surface = mix(surface, join.rgb, join.a * coverage);
    }
    return surface;
}

vec3 ceiling_rock()
{
    // Project from each axis so a tile's texture covers steep ceiling joins
    // at the same scale as the horizontal rock above.
    vec3 position = vWorldPos / 768.0; // one texture repeat per slab
    vec3 slope = abs(cross(dFdx(position), dFdy(position)));
    vec3 weight = slope / max(slope.x + slope.y + slope.z, 1e-12);
    float layer = float(u_ceiling_rock_layer - 1);
    return weight.x * texture(u_wall_albedo, vec3(position.yz, layer)).rgb
         + weight.y * texture(u_wall_albedo, vec3(position.xz, layer)).rgb
         + weight.z * texture(u_wall_albedo, vec3(position.xy, layer)).rgb;
}

// Palette index of a tile texel. The coordinates wrap within the 32x32 tile, as the
// software rasteriser masks them, so scrolled liquid textures repeat.
float tile_index(ivec2 texel)
{
    int cols = textureSize(u_tile_atlas, 0).x / 32;
    ivec2 origin = ivec2(v_tile % cols, v_tile / cols) * 32;
    int layer = u_set_layer[clamp(int(v_layer + 0.5), 0, 31)];
    if (layer < 0)
        return 0.0;
    return texelFetch(u_tile_atlas, ivec3(origin + (texel & 31), layer), 0).r;
}

void main()
{
    // --- Compute raw shade (fade table row) ---
    // v_shade = (S>>16) / 32.0 where S = shade_intensity<<8.
    // This directly maps to fade table rows: 0.0 = row 0 (black),
    // 1.0 = row 32 (full brightness).  Used as-is for palette LUT modes.
    float raw_shade;
    if (u_lighting_mode == 0) {
        raw_shade = mix(v_shade, 1.0, u_fullbright);
    } else {
        vec2 lm_uv  = v_stl / vec2(511.0, 511.0);
        uint lm_raw = texture(u_lightmap, lm_uv).r;
        raw_shade = float(lm_raw) / 8192.0;
        raw_shade = mix(raw_shade, 1.0, u_fullbright);
    }

    if (v_wall_layer > u_model_base)
    {
        // Creature model: full-colour texture, cut-out alpha, engine light shading.
        vec4 surface;
        if (v_wall_layer > u_lair_base)
        {
            if (!u_lair_albedo_available)
                discard;
            surface = texture(u_lair_albedo, vec3(v_wall_uv, float(v_wall_layer - u_lair_base - 1)));
        }
        else
        {
            if (!u_model_albedo_available)
                discard;
            surface = texture(u_model_albedo, vec3(v_wall_uv, float(v_wall_layer - u_model_base - 1)));
        }
        if (surface.a < 0.5)
            discard;
        // Screen-door coverage lets a spirit show the world through its mesh while retaining depth.
        // Flag values correspond to MODEL_MATERIAL_TRANSLUCENT and MODEL_MATERIAL_TEAM.
        if (v_team_colour >= 128)
        {
            const int bayer[16] = int[16](0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5);
            ivec2 pixel = ivec2(gl_FragCoord.xy) & ivec2(3);
            if (bayer[pixel.y * 4 + pixel.x] >= 11)
                discard;
        }
        // The engine lights model faces itself (subtile light and facing), so use
        // the vertex shade rather than the light map, which needs subtile coordinates.
        float model_shade = mix(v_shade, 1.0, u_fullbright);
        float brightness = pow(clamp(max(model_shade, u_ambient) * u_shade_scale, 0.0, 1.0), u_shade_gamma);
        vec3 colour = shade_wall_albedo(surface.rgb, brightness);
        if (v_team_colour >= 64 && v_team_colour < 128)
        {
            vec3 team = u_team_colours[clamp(v_team_colour - 65, 0, 8)];
            float cloth = smoothstep(0.07, 0.22, surface.r - max(surface.g, surface.b));
            colour = mix(colour, shade_wall_albedo(team * max(surface.r, 0.30), brightness), cloth);
        }
        if (v_team_colour > 0 && v_team_colour < 64) // glowing parts, e.g. the hand's ring while casting
            colour += surface.rgb * (0.16 * float(v_team_colour)) + vec3(0.30, 0.04, 0.16) * (0.035 * float(v_team_colour));
        if (u_darkness_mode == 2)
            colour = apply_world_fog(colour, model_shade);
        fragColor = vec4(clamp(u_wall_colour_matrix * colour + u_wall_colour_offset, 0.0, 1.0), 1.0);
        return;
    }
    if (u_wall_albedo_available && v_wall_layer > 0)
    {
        // Shade full-colour materials with their local accents and the global screen fade.
        vec3 team = u_team_colours[max(v_team_colour - 1, 0)];
        vec3 albedo;
        float lava_heat = 0.0;
        if (v_wall_layer == u_water_layers.x)
            albedo = water_surface(v_wall_uv, v_uv / 32.0);
        else if (v_wall_layer == u_lava_layer)
            albedo = lava_surface(v_wall_uv, v_uv / 32.0, lava_heat);
        else if (v_wall_layer == u_blood_toxic_layers.x)
            albedo = blood_surface(v_wall_uv, v_uv / 32.0);
        else if (v_wall_layer == u_blood_toxic_layers.y)
            albedo = toxic_surface(v_wall_uv, v_uv / 32.0, lava_heat);
        else if (v_wall_layer == u_dirt_path_layers.x || v_wall_layer == u_dirt_path_layers.y)
            albedo = dirt_path(v_wall_uv);
        else if (any(equal(ivec3(v_wall_layer), u_room_floor_layers)))
            albedo = room_floor(v_wall_uv, v_wall_layer, v_wall_layer == u_room_floor_layers.z ? 0.43 : 0.20);
        else if (any(equal(ivec3(v_wall_layer), u_work_room_floors)))
            albedo = room_floor(v_wall_uv, v_wall_layer, 0.28);
        else if (v_wall_layer >= u_extra_room_floors.x && v_wall_layer <= u_extra_room_floors.y
            && (v_wall_layer - u_extra_room_floors.x) % 4 == 0)
            albedo = room_floor(v_wall_uv, v_wall_layer, 0.28);
        else if (v_wall_layer >= u_nexus_room_floors.x && v_wall_layer <= u_nexus_room_floors.y
            && (v_wall_layer - u_nexus_room_floors.x) % 4 == 0)
            albedo = room_floor(v_wall_uv, v_wall_layer, 0.28);
        else if (v_wall_layer == u_room_floor_layers.z + 1)
        {
            // The exposed step from the boardwalk to the recessed pen uses
            // the timber portion of the edge tile and the mud at its base.
            float down = v_uv.y / 32.0;
            vec3 timber = texture(u_wall_albedo, vec3(0.06 + 0.28 * down, v_wall_uv.x, float(v_wall_layer - 1))).rgb;
            vec3 mud = texture(u_wall_albedo, vec3(v_wall_uv.x, down, float(u_room_floor_layers.z - 1))).rgb;
            albedo = mix(timber, mud, 0.78 * smoothstep(0.30, 1.0, down));
        }
        else if (v_wall_layer == u_standard_wall_layers.z)
            albedo = standard_wall_top(v_wall_uv, v_uv / 32.0, team);
        else if (v_wall_layer == u_ceiling_rock_layer)
            albedo = ceiling_rock();
        else
        {
            vec4 surface = texture(u_wall_albedo, vec3(v_wall_uv, float(v_wall_layer - 1)));
            albedo = surface.rgb;
            // The DK2 Casino payout symbols are masked cut-outs.
            if (v_wall_layer >= u_casino_layers.x && v_wall_layer <= u_casino_layers.y && surface.a < 0.5)
                discard;
            if (v_wall_layer == u_foundry_cutouts.x || v_wall_layer == u_foundry_cutouts.y
                || v_wall_layer == u_treasury_gold_layers.x || v_wall_layer == u_treasury_gold_layers.y)
            {
                float threshold = v_wall_layer == u_foundry_cutouts.y ? 0.14 : 0.5;
                if (surface.a < threshold)
                    discard;
                albedo = clamp(albedo / surface.a, 0.0, 1.0);
            }
            if (v_wall_layer == u_pen_prop_layer && textureSize(u_wall_albedo, 0).z >= u_pen_prop_coverage_layer)
            {
                float coverage = texture(u_wall_albedo, vec3(v_wall_uv, float(u_pen_prop_coverage_layer - 1))).r;
                if (coverage < 0.5)
                    discard;
                albedo = clamp(albedo / coverage, 0.0, 1.0);
            }
            if (v_wall_connectors != 0)
                albedo = standard_connector_side(albedo, vec2(v_uv.x / 32.0, v_wall_uv.y), v_wall_connectors);
        }
        if (v_team_colour != 0)
        {
            if ((v_wall_layer >= u_wall_panel_layers.x && v_wall_layer <= u_wall_panel_layers.y)
                || (v_wall_layer >= u_work_room_panels.x && v_wall_layer <= u_work_room_panels.y)
                || (v_wall_layer >= u_extra_room_panels.x && v_wall_layer <= u_extra_room_panels.y)
                || (v_wall_layer >= u_nexus_room_panels.x && v_wall_layer <= u_nexus_room_panels.y))
            {
                // Carry the owner course across the authored UV islands.
                float height = (vWorldPos.z - 256.0) / 1024.0;
                float start = v_wall_layer == u_wall_panel_layers.x ? 0.74 : 0.030;
                float width = v_wall_layer == u_wall_panel_layers.x ? 0.064 : 0.052;
                float course = smoothstep(start, start + 0.012, height)
                             * (1.0 - smoothstep(start + width, start + width + 0.014, height));
                albedo = team_accent(albedo, team, course * 0.65);
            }
            else if (v_wall_layer == u_standard_floor_layers.x || v_wall_layer == u_standard_floor_layers.y)
                albedo = team_accent(albedo, team, diamond_inlay(v_wall_uv, 0.106));
            else if (v_wall_layer == u_room_floor_layers.x)
            {
                vec2 offset = abs(v_wall_uv - 0.5);
                float metalwork = smoothstep(0.23, 0.46, dot(albedo, vec3(0.2126, 0.7152, 0.0722)));
                float inset = 1.0 - smoothstep(0.19, 0.225, max(offset.x, offset.y));
                albedo = team_accent(albedo, team, metalwork * inset * 0.72);
            }
            else if ((v_wall_layer >= u_treasury_wall_layers.x && v_wall_layer <= u_treasury_wall_layers.y)
                || (v_wall_layer >= u_lair_pen_wall_layers.x && v_wall_layer <= u_lair_pen_wall_layers.y)
                || (v_wall_layer >= u_lair_pen_wall_layers.z && v_wall_layer <= u_lair_pen_wall_layers.w))
            {
                float trim = smoothstep(0.91, 0.94, v_wall_uv.y) * (1.0 - smoothstep(0.97, 1.0, v_wall_uv.y));
                albedo = team_accent(albedo, team, trim * 0.56);
            }
            else if (v_wall_layer == u_reinforced_top_layer)
            {
                vec2 edge = exposed_edge_distance(v_uv / 32.0);
                albedo = team_accent(albedo, team, 0.75 * (1.0 - smoothstep(0.12, 0.18, min(edge.x, edge.y))));
            }
            else if (v_wall_layer != u_standard_wall_layers.z && v_wall_layer < u_standard_floor_layers.x)
            {
                // The upper masonry course marks ownership along a wall run.
                float course = smoothstep(0.17, 0.19, v_wall_uv.y) * (1.0 - smoothstep(0.25, 0.27, v_wall_uv.y));
                albedo = team_accent(albedo, team, 0.82 * course);
            }
        }
        float brightness = pow(clamp(max(raw_shade, u_ambient) * u_shade_scale, 0.0, 1.0), u_shade_gamma);
        vec3 colour = shade_wall_albedo(albedo, brightness);
        if (v_wall_layer == u_lava_layer)
            colour += albedo * lava_heat;
        if (v_wall_layer == u_foundry_cutouts.y)
            colour += 0.65 * albedo;
        if (v_wall_layer == u_heart_core_layer)
        {
            // The supplied core's emissive map follows the heartbeat.
            float emission = texture(u_wall_albedo, vec3(v_wall_uv, float(v_wall_layer - 1))).a;
            vec3 glow = v_team_colour != 0 ? mix(team, vec3(1.0), 0.12) : vec3(1.0, 0.67, 0.30);
            if (v_team_colour != 0)
                emission = min(emission * 2.0, 1.0);
            colour += glow * emission * (0.25 + 0.75 * clamp(v_shade, 0.0, 1.0));
        }
        else if (v_wall_layer == u_gateway_stone_layer)
        {
            float emission = texture(u_wall_albedo, vec3(v_wall_uv, float(v_wall_layer - 1))).a;
            vec3 glow = v_team_colour != 0 ? mix(team, vec3(1.0), 0.12) : vec3(0.94, 0.18, 0.08);
            if (v_team_colour != 0)
                emission = min(emission * 1.25, 1.0);
            colour = colour * vec3(0.59, 0.52, 0.50) + glow * emission * 0.85;
        }
        else if (v_wall_layer == u_treasury_trim_layer || v_wall_layer == u_pen_prop_layer)
        {
            float emission = texture(u_wall_albedo, vec3(v_wall_uv, float(v_wall_layer - 1))).a;
            colour += vec3(0.94, 0.65, 0.23) * emission * 0.8;
        }
        if (u_darkness_mode == 2)
            colour = apply_world_fog(colour, raw_shade);
        fragColor = vec4(clamp(u_wall_colour_matrix * colour + u_wall_colour_offset, 0.0, 1.0), 1.0);
        return;
    }

    // When the tile atlas slot is missing (atlas not yet loaded or variation out of
    // range), show a magenta/black checkerboard so the problem is immediately visible
    // rather than a silent black tile.
    if (u_missing_tile > 0.5)
    {
        ivec2 cell = ivec2(gl_FragCoord.xy / 8.0);
        fragColor  = ((cell.x + cell.y) & 1) == 0
                     ? vec4(1.0, 0.0, 1.0, 1.0)  // magenta
                     : vec4(0.0, 0.0, 0.0, 1.0);  // black
        return;
    }

    // Pre-compute fade_v for palette-mode darkness so bilinear path can use it
    // per-neighbour without repeating the arithmetic.
    // Only valid when u_darkness_mode != 0 (avoids unit-3 access before load).
    float fade_v = 0.0;
    if (u_darkness_mode != 0)
    {
        float fade_row = raw_shade * 32.0;
        // pixmap.fade_tables is 64 rows x 256 columns (not 256 rows) --
        // matches UI_REMAP_FRAGMENT_SHADER's identical /64.0 normalisation.
        fade_v = (clamp(fade_row, 0.0, 63.0) + 0.5) / 64.0;
    }

    // --- Sample palette index from atlas (always needed) ---
    float pal_idx;  // raw palette index [0,1] from R8 atlas (nearest or non-bilinear)
    vec4  col;      // decoded RGBA colour (after palette lookup + optional shading)

    if (u_tile_filter == 1) {
        // Palette-correct bilinear: sample 4 neighbours, decode each, then lerp.
        vec2 px    = v_uv - 0.5;
        vec2 f     = fract(px);
        ivec2 base = ivec2(floor(px));
        float idx00 = tile_index(base);
        float idx10 = tile_index(base + ivec2(1, 0));
        float idx01 = tile_index(base + ivec2(0, 1));
        float idx11 = tile_index(base + ivec2(1, 1));

        if (u_darkness_mode != 0) {
            // Palette-mode darkness: shade each neighbour through the fade table
            // independently before blending.  This prevents shading discontinuities
            // at tile boundaries (the "crawling" artifact seen when idx00 alone was
            // used for the LUT, snapping to a new palette row on each texel crossing).
            float r00 = texture(u_fade_table, vec2(idx00, fade_v)).r;
            float r10 = texture(u_fade_table, vec2(idx10, fade_v)).r;
            float r01 = texture(u_fade_table, vec2(idx01, fade_v)).r;
            float r11 = texture(u_fade_table, vec2(idx11, fade_v)).r;
            vec4 c00 = texture(u_palette, vec2(r00, 0.5));
            vec4 c10 = texture(u_palette, vec2(r10, 0.5));
            vec4 c01 = texture(u_palette, vec2(r01, 0.5));
            vec4 c11 = texture(u_palette, vec2(r11, 0.5));
            col = mix(mix(c00, c10, f.x), mix(c01, c11, f.x), f.y);
        } else {
            vec4 c00 = texture(u_palette, vec2(idx00, 0.5));
            vec4 c10 = texture(u_palette, vec2(idx10, 0.5));
            vec4 c01 = texture(u_palette, vec2(idx01, 0.5));
            vec4 c11 = texture(u_palette, vec2(idx11, 0.5));
            col = mix(mix(c00, c10, f.x), mix(c01, c11, f.x), f.y);
        }
        pal_idx = idx00;  // kept for LINEAR shade multiply below
    } else {
        pal_idx = tile_index(ivec2(floor(v_uv)));
        col = texture(u_palette, vec2(pal_idx, 0.5));
    }

    // --- Palette fade-table lookup (PALETTE and FOG modes, nearest path only) ---
    // In the bilinear path (u_tile_filter == 1) each neighbour is already shaded
    // above, so col already contains the fully shaded and blended colour.
    // In the nearest path we do the LUT lookup here.
    // Only sampled when darkness_mode != LINEAR: avoids reading unit 3 when the
    // fade-table texture may not yet be loaded, which would produce undefined colours.
    // Replicates the software renderer's pixmap.fade_tables[] exactly:
    //   fade_tables[row * 256 + palette_index] → remapped palette index.
    // Row 0 = fully dark, row 32 = full brightness (identity).
    // The texture is 256 wide x 64 tall -- all 64 rows are fade data.
    float remapped = pal_idx;      // fallback for LINEAR mode: identity remap
    vec3 pal_color = col.rgb;      // fallback for LINEAR mode: direct colour
    if (u_darkness_mode != 0 && u_tile_filter != 1)
    {
        remapped   = texture(u_fade_table, vec2(pal_idx, fade_v)).r;
        pal_color  = texture(u_palette,    vec2(remapped, 0.5)).rgb;
    }
    else if (u_darkness_mode != 0)
    {
        // Bilinear path: col already contains the blended shaded colour.
        // pal_color mirrors col for the fog/overlay code below.
        pal_color = col.rgb;
    }

    // --- Apply darkness mode ---
    if (u_darkness_mode == 1)
    {
        // Palette LUT: exact software renderer output — no further processing.
        fragColor = vec4(pal_color, 1.0);
    }
    else if (u_darkness_mode == 2)
    {
        fragColor = vec4(apply_world_fog(pal_color, raw_shade), 1.0);
    }
    else
    {
        // LINEAR: classic linear RGB multiply with tuning knobs.
        float shade = max(raw_shade, u_ambient);
        shade = pow(clamp(shade * u_shade_scale, 0.0, 1.0), u_shade_gamma);
        fragColor = vec4(col.rgb * shade, 1.0);
    }
}
)glsl";

#endif // RENDERER_OPENGL_WORLDSHADERS_H
