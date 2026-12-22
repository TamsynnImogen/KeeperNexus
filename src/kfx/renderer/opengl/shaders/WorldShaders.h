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
uniform vec3 u_mist_view;
uniform vec4 u_mist[128];
void main()
{
    if (u_mist_view.x>0.0)
    {
        vec4 centre = u_mist[gl_InstanceID*2];
        vec4 state = u_mist[gl_InstanceID*2+1];
        v_uv = vec2(gl_VertexID&1,(gl_VertexID>>1)&1)*2.0-1.0;
        vec2 pixel = centre.xy+v_uv*centre.w;
        vec3 ndc = vec3(pixel,centre.z)/u_mist_view*2.0-1.0;
        gl_Position = vec4(ndc.x,-ndc.y,ndc.z,1.0);
        vWorldPos = state.xyz;
        v_wall_layer = -1;
        v_team_colour = int(state.w+.5);
        return;
    }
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
uniform sampler2DArray u_model_hd;       // 1024px model textures (unit 7)
uniform bool u_model_hd_available;
uniform int u_model_hd_base;
uniform int u_model_base;                // Material layers above this select a model texture
uniform sampler2DArray u_lair_albedo;    // RGBA8 lair material array (unit 6)
uniform bool u_lair_albedo_available;
uniform int u_lair_base;
uniform ivec3 u_standard_wall_layers;  // Earth top, Standard facing, Standard inset
uniform ivec2 u_standard_connector_layers;  // Connector facing and top
uniform ivec2 u_standard_floor_layers;
uniform ivec2 u_corridor_mesh;
uniform int u_lamp_count;
uniform vec3 u_lamp_view;
uniform vec4 u_lamp_anchors[72];  // glass, wall and floor for 24 visible lamps
uniform ivec2 u_dirt_path_layers;
uniform ivec2 u_water_layers;            // Surface and foam
uniform int u_lava_layer;
uniform ivec2 u_blood_toxic_layers;    // Blood shore texture, toxic waste surface
uniform ivec3 u_room_floor_layers;       // First floor layer of each room kit
uniform ivec3 u_work_room_floors;
uniform ivec2 u_chamber_layers;
uniform int u_workshop_gear;
uniform ivec2 u_graveyard_layers;
uniform ivec2 u_temple_layers;
uniform ivec2 u_barracks_layers;
uniform ivec2 u_alchemy_layers;
uniform ivec2 u_arena_layers;
uniform ivec2 u_den_layers;
uniform ivec2 u_spirit_layers;
uniform ivec2 u_tavern_layers;
uniform ivec2 u_casino_kit_layers;
uniform ivec2 u_bridge_layers;
uniform ivec2 u_scavenger_layers;
uniform int u_prison_gear;
uniform int u_training_gear;
uniform int u_library_shelf;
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
uniform float u_kit_time;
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

// Each set in the optional array tail has base colour, tangent normal and
// packed ambient occlusion / roughness / metalness / emission, in that order.
bool corridor_pbr()
{
    return textureSize(u_wall_albedo, 0).z >= u_casino_layers.y + 21;
}

// The falloff follows the mesh projection at every zoom. Reject receivers at
// unrelated depths so the light cannot shine through foreground masonry.
vec2 lamp_light(bool floorTile)
{
    if (u_lamp_count == 0) return vec2(0.0);
    vec2 pixel = (gl_FragCoord.xy-u_lamp_view.xy)*vec2(1,-1);
    float depth = gl_FragCoord.z*u_lamp_view.z;
    vec2 energy = vec2(0.0);
    for (int i=0; i<u_lamp_count; ++i)
    {
        vec4 core = u_lamp_anchors[i*3];
        vec4 receiver = u_lamp_anchors[i*3 + (floorTile ? 2 : 1)];
        if (abs(pixel.x-core.x) > 4.0*core.w)
            continue;
        float radius = u_lamp_anchors[i*3+1].w;
        if (radius > 0.0)
        {
            vec4 foot = u_lamp_anchors[i*3+2];
            vec2 d = (pixel-core.xy)/(radius*core.w);
            vec2 p = (pixel-foot.xy)*vec2(1.0,1.4)/(radius*core.w);
            float visible = 1.0-smoothstep(360.0,720.0,abs(depth-core.z));
            energy.x += foot.w * exp2(-dot(p,p)*.81) * .19 * (1.0-smoothstep(300.0,740.0,abs(depth-foot.z)));
            energy.y += visible * foot.w * exp2(-dot(d,d)*1.32)*.295;
            continue;
        }
        vec2 p = (pixel-receiver.xy)/core.w;
        if (floorTile) p.y *= 1.44;
        float r2 = dot(p,p);
        // A wall facing away can still light its floor. Avoid projecting its
        // halo over the back of the pier as the camera turns.
        float facing = smoothstep(-.09,.12,(core.y-u_lamp_anchors[i*3+1].y)/core.w);
        float visible = 1.0-smoothstep(385.0,720.0,abs(depth-receiver.z));
        energy.x += visible * exp2(-r2 * (floorTile ? .55 : 1.24)) * (floorTile ? .34 : facing);
        vec2 d = (pixel-core.xy)/core.w;
        float g2 = dot(d,d);
        float haze = 1.0-smoothstep(86.0,300.0,core.z-depth);
        energy.y += facing * haze * (.35*exp2(-g2*11.0) + .16*exp2(-g2*2.7));
    }
    return energy;
}

vec3 corridor_light(vec3 base, vec3 n, vec4 orm, float brightness, bool floorTile)
{
    // Soft overhead key and environment for the isometric dungeon. Work in
    // linear space. The game light map supplies irradiance, glass adds its own.
    vec3 c = pow(max(base, vec3(0.0)), vec3(2.2));
    vec3 v = normalize(vec3(0.0, -0.57, 0.82));
    vec3 l = normalize(vec3(-0.48, 0.36, 0.80));
    vec3 h = normalize(l + v);
    float nl = max(dot(n,l), 0.0);
    float nv = max(dot(n,v), 0.001);
    float nh = max(dot(n,h), 0.0);
    float rough = clamp(orm.g, 0.26, 1.0);
    float metal = orm.b;
    float alpha = rough * rough;
    float d = nh*nh*(alpha*alpha - 1.0) + 1.0;
    float ggx = alpha*alpha / max(3.141593*d*d, 0.00001);
    float k = (rough+1.0)*(rough+1.0)*0.125;
    float visibility = 0.25 / (mix(nv,1.0,k)*mix(nl,1.0,k));
    vec3 f0 = mix(vec3(0.04), c, metal);
    vec3 f = f0 + (1.0-f0)*pow(1.0-max(dot(v,h),0.0),5.0);
    vec3 spec = ggx * visibility * f;
    vec3 diffuse = (1.0-f)*(1.0-metal)*c;
    vec3 refl = reflect(-v,n);
    float sky = 0.30 + 0.54*max(refl.z,0.0);
    float strip = smoothstep(.82,.98, dot(refl, normalize(vec3(.56,.32,.78))));
    vec3 ambient = diffuse*.43 + f0*(sky + strip*(1.0-rough)*1.65);
    vec3 lit = (ambient*orm.r + (diffuse*.96+spec*.86)*nl) * brightness;
    lit *= mix(.69 * (.42 + .58*orm.r), 1.0, metal);
    vec2 lamp = lamp_light(floorTile);
    if (v_wall_layer == u_corridor_mesh.x)
        lamp *= vec2(.14,.52);  // retain the cage silhouette over the glass
    // Raking warm light catches chips, leaving the mortar in shade.
    float relief = max(0.0, dot(n, normalize(vec3(.38,.66,.56))));
    lit += vec3(1.0,.33,.075)*lamp.x*orm.r*(diffuse*6.4+spec*1.8+metal*.18)*(.34+relief);
    // Hot centre, amber glass edges and a soft halo over the ironwork.
    lit += vec3(1.0,.22,.012)*orm.a*1.28 + vec3(1.0,.89,.51)*pow(orm.a,4.0)*1.7;
    vec3 shaded = pow(clamp(lit,0.0,1.0),vec3(1.0/2.2));
    return shaded + (1.0-shaded)*vec3(1.0,.48,.125)*min(1.0,lamp.y);
}

// Select one continuous edge profile in the quadrant nearest this pixel.
// An isolated diagonal wall uses a mitred outside return. With two adjacent
// walls the authored inside corner covers both gutters incl. the corner bolt.
int corridor_tile(inout vec2 uv, out mat2 basis)
{
    basis = mat2(1.0);
    vec2 flip = step(vec2(0.5),uv);
    vec2 q = min(uv,1.0-uv);
    int x = int(flip.x), y = int(flip.y);
    bool onX = (v_wall_edges & (4 << x)) != 0;
    bool onY = (v_wall_edges & (1 << y)) != 0;
    bool diagonal = (v_wall_connectors & (1 << (x+2*y))) != 0;
    vec2 signUV = 1.0-2.0*flip;
    // Gold extends to 0.64 subtiles on a 3-subtile slab. Keep a small
    // apron for filtered edges where the two slab textures meet.
    const float apron = .223;
    if (onX && onY && min(q.x,q.y) < apron)
    {
        uv = q;
        basis = mat2(signUV.x,0,0,signUV.y);
        return 3;
    }
    if (diagonal && max(q.x,q.y) < apron)
    {
        onX = q.x > q.y;
        onY = !onX;
    }
    if (onX && q.x < apron)
    {
        uv.x = q.x;
        basis = mat2(signUV.x,0,0,1);
        return 2;
    }
    if (onY && q.y < apron)
    {
        uv = vec2(q.y,uv.x);
        basis = mat2(0, -signUV.y, -1, 0);
        return 2;
    }
    if (v_wall_layer == u_standard_floor_layers.y)
        return 4;
    return (v_wall_edges != 0 || v_wall_connectors != 0) ? 1 : 0;
}

vec3 corridor_surface(int tile, vec2 uv, mat2 basis, float brightness, vec3 colourScale, float lod)
{
    float first = float(u_casino_layers.y + 3*tile);
    uv = clamp(uv, .002, .998);
    vec3 base = textureLod(u_wall_albedo,vec3(uv,first),lod).rgb;
    vec3 normal = textureLod(u_wall_albedo,vec3(uv,first+1.0),lod).rgb*2.0-1.0;
    vec4 orm = textureLod(u_wall_albedo,vec3(uv,first+2.0),lod);
    normal.xy = basis * normal.xy;
    if (tile == 5 && v_wall_layer != u_corridor_mesh.x)
        orm.a = 0.0;
    if (tile == 6 && v_team_colour != 0)
    {
        // Match the two facets of the crown seal in tools/corridor/model.py.
        // Preserve the split between them and the surrounding bronze socket.
        vec2 q = abs(uv - 0.5) / .274;
        float inside = min(q.x - .09, .77 - q.x - .68*q.y);
        float feather = exp2(lod) / (512.0 * .274);
        float coverage = smoothstep(-feather, feather, inside);
        float value = dot(base, vec3(.2126,.7152,.0722));
        base = mix(base, colourScale * (.48 + .78*value), coverage);
        colourScale = vec3(1.0);
    }
    if (tile < 5)
    {
        // Contact shade falls on the wall side of the metal rail.
        vec2 edge = min(v_wall_uv,1.0-v_wall_uv);
        vec2 side = step(vec2(.5),v_wall_uv);
        float wall = 1.0;
        if ((v_wall_edges & (4 << int(side.x))) != 0) wall = edge.x;
        if ((v_wall_edges & (1 << int(side.y))) != 0) wall = min(wall,edge.y);
        if ((v_wall_connectors & (1 << int(side.x+2.0*side.y))) != 0) wall = length(edge);
        orm.r *= mix(.30+.70*smoothstep(0.0,.35,wall),1.0,orm.b);
    }
    if (v_wall_layer == u_wall_panel_layers.x)
    {
        float z = (vWorldPos.z - 256.0)/1024.0;
        vec2 q = fract(uv*4.0);
        q = min(q,1.0-q);
        float bevel = smoothstep(.068,.16,min(q.x,q.y));
        orm.r *= (.42+.58*smoothstep(.0,.35,z))*mix(.54+.46*bevel,1.0,orm.b);
    }
    return corridor_light(base*colourScale, normalize(normal), orm, brightness, tile<5);
}

// A recessed brass socket and a split enamel seal, centred in the source
// slab UVs before any edge or corner reflection. Keep fine cuts at all zooms.
vec3 corridor_seal(vec3 stone, vec2 uv, vec3 team, float brightness, float footprint)
{
    vec2 p = (uv-.5)/vec2(.075,.099);
    float d = abs(p.x)+abs(p.y);
    float aa = clamp(footprint*10.,.016,.32);
    if (d>1.43+aa) return stone;
    float bevel = smoothstep(.89,1.04,d)*(1.0-smoothstep(1.08,1.2,d));
    float gleam = clamp(.52-.37*sign(p.y)-.15*sign(p.x),.08,1.);
    vec3 socket = mix(vec3(.085,.066,.06),vec3(.58,.39,.21)*(.52+gleam),bevel);
    float split = smoothstep(.031-aa*.5,.063+aa*.5,abs(p.x));
    float gem = (1.-smoothstep(.813-aa,.813+aa,d))*split;
    float facet = .7+.29*smoothstep(-aa,aa,p.x)+.17*max(-p.y,0.);
    vec3 enamel = team*facet + vec3(.055,.057,.075)*(.25+gleam)
                  + vec3(.16,.15,.13)*smoothstep(.58,.86,d)*gleam;
    vec3 seal = mix(socket,enamel,gem)*(.48+.48*sqrt(brightness));
    seal *= .82+.45*clamp(dot(stone,vec3(.33)),0.,.60);
    return mix(seal,stone,smoothstep(1.24-aa,1.24+aa,d));
}

vec3 graveyard_surface(vec2 uv,float lod,vec3 team,float brightness)
{
    bool floorTile=v_wall_layer==u_graveyard_layers.x;
    bool marked=(v_team_colour & 64)!=0;
    int pattern=(v_team_colour >> 4) & 3;
    float layer=float(u_casino_layers.y+132)+(floorTile ? 3.*float(pattern) : 9.);
    vec2 tex=uv;
    if (floorTile && marked) tex.x=1.-tex.x;
    vec3 base=textureLod(u_wall_albedo,vec3(tex,layer),lod).rgb;
    vec3 n=normalize(textureLod(u_wall_albedo,vec3(tex,layer+1.),lod).rgb*2.-1.);
    vec3 orm=textureLod(u_wall_albedo,vec3(tex,layer+2.),lod).rgb;
    if (floorTile)
    {
        if (marked) n.x=-n.x;
        vec2 p=abs(uv-.5);
        float edge=1.;
        if ((v_wall_edges & 1)!=0) edge=min(edge,uv.y);
        if ((v_wall_edges & 2)!=0) edge=min(edge,1.-uv.y);
        if ((v_wall_edges & 4)!=0) edge=min(edge,uv.x);
        if ((v_wall_edges & 8)!=0) edge=min(edge,1.-uv.x);
        float shade=.5+.5*smoothstep(.01,.41,edge);
        vec2 extent=v_wall_connectors==3 ? vec2(.397) : v_wall_connectors==2 ? vec2(.084,.356) : vec2(.095,.036);
        shade*=.27+.73*smoothstep(.018,.205,length(max(vec2(0.),p-extent)));
        if (pattern>0 && abs(max(p.x,p.y)-.398)+min(p.x,p.y)<.026) base=team;
        vec3 lit=corridor_light(base,n,vec4(orm,0.),brightness,true);
        return shade*(lit*(.91+.52*dot(n,normalize(vec3(-.58,.75,.26))))+.083*base);
    }
    int slot=int(uv.x*4.)+4*int(uv.y*4.);
    if (slot==10) base=team;
    vec3 lit=corridor_light(base,n,vec4(orm,0.),brightness,false);
    vec3 colour=lit*clamp(.069+1.17*v_shade,.295,1.)+base*(.086+.17*orm.b);
    if (slot==10) colour+=.35*team;
    if (marked && (slot==3 || slot==11))
        colour=mix(colour,vec3(.35,1.,.82),.73+.16*sin(u_kit_time*2.84));
    if (slot==14)
        colour+=vec3(1.,.58,.15)*(1.13+.16*sin(u_kit_time*9.3+uv.x*46.));
    return colour;
}

// Barracks floors: 16 marks the muster star, 32 a parade edge. Parade boards
// turn to face the nearest exposed edge, so corners meet in a mitre.
vec3 barracks_surface(vec2 uv,float lod,vec3 team,float brightness)
{
    bool floorTile=v_wall_layer==u_barracks_layers.x;
    bool star=(v_team_colour & 16)!=0;
    bool parade=(v_team_colour & 32)!=0;
    float layer=float(u_casino_layers.y+144);
    vec2 tex=uv;
    mat2 basis=mat2(1.);
    if (!floorTile) layer+=9.;
    else if (star) layer+=6.;
    else if (parade)
    {
        layer+=3.;
        float best=2.;
        if ((v_wall_edges & 1)!=0 && uv.y<best) { best=uv.y; tex=vec2(uv.x,1.-uv.y); basis=mat2(1.,0.,0.,-1.); }
        if ((v_wall_edges & 2)!=0 && 1.-uv.y<best) { best=1.-uv.y; tex=vec2(1.-uv.x,uv.y); basis=mat2(-1.,0.,0.,1.); }
        if ((v_wall_edges & 4)!=0 && uv.x<best) { best=uv.x; tex=vec2(1.-uv.y,1.-uv.x); basis=mat2(0.,-1.,-1.,0.); }
        if ((v_wall_edges & 8)!=0 && 1.-uv.x<best) { best=1.-uv.x; tex=vec2(uv.y,uv.x); basis=mat2(0.,1.,1.,0.); }
    }
    vec3 base=textureLod(u_wall_albedo,vec3(tex,layer),lod).rgb;
    vec3 n=normalize(textureLod(u_wall_albedo,vec3(tex,layer+1.),lod).rgb*2.-1.);
    vec3 orm=textureLod(u_wall_albedo,vec3(tex,layer+2.),lod).rgb;
    if (floorTile)
    {
        n.xy=basis*n.xy;
        vec2 p=uv-.5;
        if (star && abs(p.x)/.052+abs(p.y)/.074<1.)
            base=team*(abs(p.x)<.006 ? .45 : .82+.3*step(0.,p.x));
        float edge=1.;
        if ((v_wall_edges & 1)!=0) edge=min(edge,uv.y);
        if ((v_wall_edges & 2)!=0) edge=min(edge,1.-uv.y);
        if ((v_wall_edges & 4)!=0) edge=min(edge,uv.x);
        if ((v_wall_edges & 8)!=0) edge=min(edge,1.-uv.x);
        float shade=.6+.4*smoothstep(.01,.36,edge);
        if (v_wall_connectors!=0)
        {
            vec2 extent=v_wall_connectors==3 ? vec2(.255) : vec2(.1,.075);
            shade*=.3+.7*smoothstep(.02,.2,length(max(vec2(0.),abs(p)-extent)));
        }
        vec3 lit=corridor_light(base,n,vec4(orm,0.),brightness,true);
        return shade*(lit*(.91+.5*dot(n,normalize(vec3(-.56,.74,.25))))+(.09+.18*orm.b)*base);
    }
    int slot=int(uv.x*4.)+4*int(uv.y*4.);
    if (slot==10) base=team;
    vec3 lit=corridor_light(base,n,vec4(orm,0.),brightness,false);
    vec3 colour=lit*clamp(.075+1.16*v_shade,.31,1.)+base*(.09+.17*orm.b);
    if (slot==10) colour+=.33*team;
    return colour;
}

// Guard post: Garrison layers with bit 64. The floor uses pavers, or the eye
// badge with bit 16, and a battlemented band along every exposed edge.
vec3 guardpost_surface(vec2 uv,float lod,vec3 team,float brightness)
{
    bool floorTile=v_wall_layer==u_barracks_layers.x;
    float layer=float(u_casino_layers.y+177);
    vec2 tex=uv;
    mat2 basis=mat2(1.);
    if (!floorTile) layer+=9.;
    else
    {
        if ((v_team_colour & 16)!=0) layer+=6.;
        // Within the band, sample the rampart texture turned towards the nearest exposed edge.
        float best=.2;
        if ((v_wall_edges & 1)!=0 && uv.y<best) { best=uv.y; tex=vec2(uv.x,1.-uv.y); basis=mat2(1.,0.,0.,-1.); }
        if ((v_wall_edges & 2)!=0 && 1.-uv.y<best) { best=1.-uv.y; tex=vec2(1.-uv.x,uv.y); basis=mat2(-1.,0.,0.,1.); }
        if ((v_wall_edges & 4)!=0 && uv.x<best) { best=uv.x; tex=vec2(1.-uv.y,1.-uv.x); basis=mat2(0.,-1.,-1.,0.); }
        if ((v_wall_edges & 8)!=0 && 1.-uv.x<best) { best=1.-uv.x; tex=vec2(uv.y,uv.x); basis=mat2(0.,1.,1.,0.); }
        if (best<.2) layer=float(u_casino_layers.y+180);
    }
    vec3 base=textureLod(u_wall_albedo,vec3(tex,layer),lod).rgb;
    vec3 n=normalize(textureLod(u_wall_albedo,vec3(tex,layer+1.),lod).rgb*2.-1.);
    vec3 orm=textureLod(u_wall_albedo,vec3(tex,layer+2.),lod).rgb;
    float t=u_kit_time;
    if (floorTile)
    {
        n.xy=basis*n.xy;
        vec2 p=uv-.5;
        float shade=1.;
        if (v_wall_connectors!=0)
            shade*=.35+.65*smoothstep(.02,.18,length(max(vec2(0.),abs(p)-vec2(.2,.19))));
        vec3 lit=corridor_light(base,n,vec4(orm,0.),brightness,true);
        return shade*(lit*(.91+.5*dot(n,normalize(vec3(-.56,.74,.25))))+(.09+.18*orm.b)*base);
    }
    int slot=int(uv.x*4.)+4*int(uv.y*4.);
    if (slot==10) base=team;
    vec3 lit=corridor_light(base,n,vec4(orm,0.),brightness,false);
    vec3 colour=lit*clamp(.075+1.16*v_shade,.31,1.)+base*(.09+.17*orm.b);
    if (slot==10) colour+=.33*team;
    if (slot==13) colour+=vec3(1.,.38,.08)*(1.+.25*sin(6.1*t+uv.y*40.));
    if (slot==14) colour+=vec3(1.,.66,.25)*(1.2+.2*sin(9.3*t)+.1*cos(14.*t));
    return colour;
}

// Alchemy Lab: sage tiles, or the amber grate with bit 16, and a copper drain
// along every exposed edge, out to the first grout line. Glazed glass, the brew
// and the coals glow.
vec3 alchemy_surface(vec2 uv,float lod,vec3 team,float brightness)
{
    bool floorTile=v_wall_layer==u_alchemy_layers.x;
    float layer=float(u_casino_layers.y+189);
    vec2 tex=uv;
    mat2 basis=mat2(1.);
    if (!floorTile) layer+=9.;
    else
    {
        if ((v_team_colour & 16)!=0) layer+=6.;
        // Within the band, sample the drain texture turned towards the nearest exposed edge.
        const float band=1./3.;
        float best=band;
        if ((v_wall_edges & 1)!=0 && uv.y<best) { best=uv.y; tex=vec2(uv.x,1.-uv.y); basis=mat2(1.,0.,0.,-1.); }
        if ((v_wall_edges & 2)!=0 && 1.-uv.y<best) { best=1.-uv.y; tex=vec2(1.-uv.x,uv.y); basis=mat2(-1.,0.,0.,1.); }
        if ((v_wall_edges & 4)!=0 && uv.x<best) { best=uv.x; tex=vec2(1.-uv.y,1.-uv.x); basis=mat2(0.,-1.,-1.,0.); }
        if ((v_wall_edges & 8)!=0 && 1.-uv.x<best) { best=1.-uv.x; tex=vec2(uv.y,uv.x); basis=mat2(0.,1.,1.,0.); }
        if (best<band) layer=float(u_casino_layers.y+192);
    }
    vec3 base=textureLod(u_wall_albedo,vec3(tex,layer),lod).rgb;
    vec3 n=normalize(textureLod(u_wall_albedo,vec3(tex,layer+1.),lod).rgb*2.-1.);
    vec3 orm=textureLod(u_wall_albedo,vec3(tex,layer+2.),lod).rgb;
    float t=u_kit_time;
    if (floorTile)
    {
        n.xy=basis*n.xy;
        vec2 p=uv-.5;
        float shade=1.;
        if (v_wall_connectors!=0)
            shade*=.45+.55*smoothstep(.02,.2,length(max(vec2(0.),abs(p)-vec2(.2,.2))));
        vec3 lit=corridor_light(base,n,vec4(orm,0.),brightness,true);
        vec3 colour=shade*(lit*(.91+.5*dot(n,normalize(vec3(-.56,.74,.25))))+(.09+.18*orm.b)*base);
        // The amber glass is the only glossy non-metal on the floor. Coals under
        // the cauldron light it from below.
        float glass=(1.-smoothstep(.06,.14,orm.g))*(1.-orm.b);
        float heat=v_wall_connectors!=0 ? 1.1+.25*sin(3.1*t+p.x*7.) : .45+.1*sin(1.3*t);
        return colour+base*glass*heat*vec3(1.,.62,.25);
    }
    int slot=int(uv.x*4.)+4*int(uv.y*4.);
    if (slot==10) base=team;
    vec3 lit=corridor_light(base,n,vec4(orm,0.),brightness,false);
    vec3 colour=lit*clamp(.075+1.16*v_shade,.31,1.)+base*(.09+.17*orm.b);
    if (slot==10) colour+=.33*team;
    if (slot==11) colour+=vec3(.55,.95,.12)*(.75+.18*sin(2.3*t+uv.y*30.)+.08*sin(7.*t+uv.x*40.));
    if (slot==12) colour+=vec3(.1,.55,.6)*.45;
    if (slot==15) colour+=vec3(.55,.15,.6)*.45;
    if (slot==13) colour+=vec3(1.,.36,.08)*(1.+.25*sin(6.1*t+uv.y*40.));
    if (slot==14) colour+=vec3(1.,.66,.25)*(1.2+.2*sin(9.3*t)+.1*cos(14.*t));
    return colour;
}

// Arena: sand, or the chalk sun with bit 16, and a stone kerb along exposed
// room edges. Bit 32 marks a pit slab, whose edge bits face the rim: a red
// ring is painted there, rounded where two edges meet. Bit 64 marks the pit's
// masonry walls.
vec3 arena_surface(vec2 uv,float lod,vec3 team,float brightness)
{
    bool floorTile=v_wall_layer==u_arena_layers.x;
    bool pitWall=floorTile && (v_team_colour & 64)!=0;
    bool ring=(v_team_colour & 32)!=0;
    float layer=float(u_casino_layers.y+201);
    vec2 tex=uv;
    mat2 basis=mat2(1.);
    if (!floorTile) layer+=12.;
    else if (pitWall) layer+=9.;
    else
    {
        if ((v_team_colour & 16)!=0) layer+=6.;
        if (!ring)
        {
            // Within the band, sample the kerb turned towards the nearest exposed edge.
            float best=.2;
            if ((v_wall_edges & 1)!=0 && uv.y<best) { best=uv.y; tex=vec2(uv.x,1.-uv.y); basis=mat2(1.,0.,0.,-1.); }
            if ((v_wall_edges & 2)!=0 && 1.-uv.y<best) { best=1.-uv.y; tex=vec2(1.-uv.x,uv.y); basis=mat2(-1.,0.,0.,1.); }
            if ((v_wall_edges & 4)!=0 && uv.x<best) { best=uv.x; tex=vec2(1.-uv.y,1.-uv.x); basis=mat2(0.,-1.,-1.,0.); }
            if ((v_wall_edges & 8)!=0 && 1.-uv.x<best) { best=1.-uv.x; tex=vec2(uv.y,uv.x); basis=mat2(0.,1.,1.,0.); }
            if (best<.2) layer=float(u_casino_layers.y+204);
        }
    }
    vec3 base=textureLod(u_wall_albedo,vec3(tex,layer),lod).rgb;
    vec3 n=normalize(textureLod(u_wall_albedo,vec3(tex,layer+1.),lod).rgb*2.-1.);
    vec3 orm=textureLod(u_wall_albedo,vec3(tex,layer+2.),lod).rgb;
    if (floorTile && !pitWall)
    {
        n.xy=basis*n.xy;
        if (ring)
        {
            float far=9.;
            float dy=min((v_wall_edges & 1)!=0 ? uv.y : far,(v_wall_edges & 2)!=0 ? 1.-uv.y : far);
            float dx=min((v_wall_edges & 4)!=0 ? uv.x : far,(v_wall_edges & 8)!=0 ? 1.-uv.x : far);
            const float o=.2, R=.45, w=.032;
            float d=(dx<o+R && dy<o+R) ? abs(length(vec2(o+R)-vec2(dx,dy))-R) : abs(min(dx,dy)-o);
            float paint=(1.-smoothstep(w-.01,w,d))*step(min(dx,dy),far-1.);
            base=mix(base,vec3(.66,.09,.07)*(.75+.5*base.r),.92*paint);
        }
        vec3 lit=corridor_light(base,n,vec4(orm,0.),brightness,true);
        return lit*(.91+.5*dot(n,normalize(vec3(-.56,.74,.25))))+(.09+.18*orm.b)*base;
    }
    vec3 lit=corridor_light(base,n,vec4(orm,0.),brightness,false);
    if (pitWall)
        return lit*clamp(.12+1.1*v_shade,.35,1.)+base*(.1+.15*orm.b);
    int slot=int(uv.x*4.)+4*int(uv.y*4.);
    if (slot==10) { base=team; lit=corridor_light(base,n,vec4(orm,0.),brightness,false); }
    vec3 colour=lit*clamp(.075+1.16*v_shade,.31,1.)+base*(.09+.17*orm.b);
    if (slot==10) colour+=.33*team;
    if (slot==9) colour+=.12*base;
    return colour;
}

// Casino: green and jet checker marble, or the eight-spoke wheel mosaic with
// bit 16, and a gilt border of ruby and ivory diamonds along exposed room
// edges. Meshes share the casino atlas: slot 10 takes the owner's colour;
// ruby glass glows and bright gold catches the light.
vec3 casino_surface(vec2 uv,float lod,vec3 team,float brightness)
{
    bool floorTile=v_wall_layer==u_casino_kit_layers.x;
    float layer=float(u_casino_layers.y+252);
    vec2 tex=uv;
    mat2 basis=mat2(1.);
    float t=u_kit_time;
    if (!floorTile) layer+=9.;
    else
    {
        if ((v_team_colour & 16)!=0) layer+=6.;
        // Within the band, sample the border turned towards the nearest exposed edge.
        float best=.18;
        if ((v_wall_edges & 1)!=0 && uv.y<best) { best=uv.y; tex=vec2(uv.x,1.-uv.y); basis=mat2(1.,0.,0.,-1.); }
        if ((v_wall_edges & 2)!=0 && 1.-uv.y<best) { best=1.-uv.y; tex=vec2(1.-uv.x,uv.y); basis=mat2(-1.,0.,0.,1.); }
        if ((v_wall_edges & 4)!=0 && uv.x<best) { best=uv.x; tex=vec2(1.-uv.y,1.-uv.x); basis=mat2(0.,-1.,-1.,0.); }
        if ((v_wall_edges & 8)!=0 && 1.-uv.x<best) { best=1.-uv.x; tex=vec2(uv.y,uv.x); basis=mat2(0.,1.,1.,0.); }
        if (best<.18) layer=float(u_casino_layers.y+255);
    }
    vec3 base=textureLod(u_wall_albedo,vec3(tex,layer),lod).rgb;
    vec3 n=normalize(textureLod(u_wall_albedo,vec3(tex,layer+1.),lod).rgb*2.-1.);
    vec3 orm=textureLod(u_wall_albedo,vec3(tex,layer+2.),lod).rgb;
    if (floorTile)
    {
        n.xy=basis*n.xy;
        vec3 lit=corridor_light(base,n,vec4(orm,0.),brightness,true);
        // Polished marble: a soft sheen that follows the view across the floor.
        float sheen=pow(max(0.,dot(n,normalize(vec3(-.3,.5,.81)))),24.)*(1.-orm.g);
        return lit*(.91+.5*dot(n,normalize(vec3(-.56,.74,.25))))+(.07+.14*orm.b)*base+.12*sheen;
    }
    int slot=int(uv.x*4.)+4*int(uv.y*4.);
    if (slot==10) base=team;
    vec3 lit=corridor_light(base,n,vec4(orm,0.),brightness,false);
    vec3 colour=lit*clamp(.075+1.16*v_shade,.31,1.)+base*(.09+.17*orm.b);
    if (slot==10) colour+=.33*team;
    if (slot==8) colour+=vec3(.75,.06,.1)*(.75+.15*sin(2.3*t)+.06*cos(7.1*t));
    if (slot==7) colour+=vec3(.12,.09,.03)*(1.+.5*sin(3.*t+uv.x*40.));
    return colour;
}

// Tavern: herringbone oak, or the slate barley inset with bit 16, and a
// copper sill over plank ends along exposed room edges. Meshes share the
// tavern atlas: slot 10 takes the owner's colour; lamps and fire glow.
vec3 tavern_surface(vec2 uv,float lod,vec3 team,float brightness)
{
    bool floorTile=v_wall_layer==u_tavern_layers.x;
    float layer=float(u_casino_layers.y+240);
    vec2 tex=uv;
    mat2 basis=mat2(1.);
    float t=u_kit_time;
    if (!floorTile) layer+=9.;
    else
    {
        if ((v_team_colour & 16)!=0) layer+=6.;
        // Within the band, sample the sill turned towards the nearest exposed edge.
        float best=.18;
        if ((v_wall_edges & 1)!=0 && uv.y<best) { best=uv.y; tex=vec2(uv.x,1.-uv.y); basis=mat2(1.,0.,0.,-1.); }
        if ((v_wall_edges & 2)!=0 && 1.-uv.y<best) { best=1.-uv.y; tex=vec2(1.-uv.x,uv.y); basis=mat2(-1.,0.,0.,1.); }
        if ((v_wall_edges & 4)!=0 && uv.x<best) { best=uv.x; tex=vec2(1.-uv.y,1.-uv.x); basis=mat2(0.,-1.,-1.,0.); }
        if ((v_wall_edges & 8)!=0 && 1.-uv.x<best) { best=1.-uv.x; tex=vec2(uv.y,uv.x); basis=mat2(0.,1.,1.,0.); }
        if (best<.18) layer=float(u_casino_layers.y+243);
    }
    vec3 base=textureLod(u_wall_albedo,vec3(tex,layer),lod).rgb;
    vec3 n=normalize(textureLod(u_wall_albedo,vec3(tex,layer+1.),lod).rgb*2.-1.);
    vec3 orm=textureLod(u_wall_albedo,vec3(tex,layer+2.),lod).rgb;
    if (floorTile)
    {
        n.xy=basis*n.xy;
        vec3 lit=corridor_light(base,n,vec4(orm,0.),brightness,true);
        // A warm lamplit cast over the boards.
        return lit*(.91+.5*dot(n,normalize(vec3(-.56,.74,.25))))+(.07+.14*orm.b)*base*vec3(1.08,1.,.9);
    }
    int slot=int(uv.x*4.)+4*int(uv.y*4.);
    if (slot==10) base=team;
    vec3 lit=corridor_light(base,n,vec4(orm,0.),brightness,false);
    vec3 colour=lit*clamp(.075+1.16*v_shade,.31,1.)+base*(.09+.17*orm.b);
    if (slot==10) colour+=.33*team;
    if (slot==11) colour+=vec3(1.,.62,.22)*(.85+.1*sin(5.1*t)+.05*cos(13.*t));
    if (slot==12) colour+=vec3(1.,.5,.15)*(1.1+.25*sin(9.3*t)+.12*cos(14.*t));
    return colour;
}

// Spirit Chamber: polished rhombi, or the moon-phase disc with bit 16, and a
// silver thread border along exposed room edges. Meshes share the spirit
// atlas: slot 10 takes the owner's colour; the wisp, glass, flames and cold
// light glow.
vec3 spirit_surface(vec2 uv,float lod,vec3 team,float brightness)
{
    bool floorTile=v_wall_layer==u_spirit_layers.x;
    float layer=float(u_casino_layers.y+228);
    vec2 tex=uv;
    mat2 basis=mat2(1.);
    float t=u_kit_time;
    if (!floorTile) layer+=9.;
    else
    {
        if ((v_team_colour & 16)!=0) layer+=6.;
        // Within the band, sample the border turned towards the nearest exposed edge.
        float best=.18;
        if ((v_wall_edges & 1)!=0 && uv.y<best) { best=uv.y; tex=vec2(uv.x,1.-uv.y); basis=mat2(1.,0.,0.,-1.); }
        if ((v_wall_edges & 2)!=0 && 1.-uv.y<best) { best=1.-uv.y; tex=vec2(1.-uv.x,uv.y); basis=mat2(-1.,0.,0.,1.); }
        if ((v_wall_edges & 4)!=0 && uv.x<best) { best=uv.x; tex=vec2(1.-uv.y,1.-uv.x); basis=mat2(0.,-1.,-1.,0.); }
        if ((v_wall_edges & 8)!=0 && 1.-uv.x<best) { best=1.-uv.x; tex=vec2(uv.y,uv.x); basis=mat2(0.,1.,1.,0.); }
        if (best<.18) layer=float(u_casino_layers.y+231);
    }
    vec3 base=textureLod(u_wall_albedo,vec3(tex,layer),lod).rgb;
    vec3 n=normalize(textureLod(u_wall_albedo,vec3(tex,layer+1.),lod).rgb*2.-1.);
    vec3 orm=textureLod(u_wall_albedo,vec3(tex,layer+2.),lod).rgb;
    if (floorTile)
    {
        n.xy=basis*n.xy;
        vec3 lit=corridor_light(base,n,vec4(orm,0.),brightness,true);
        vec3 colour=lit*(.91+.5*dot(n,normalize(vec3(-.56,.74,.25))))+(.07+.14*orm.b)*base;
        // The pale cold light at the heart of the moon disc breathes.
        if ((v_team_colour & 16)!=0)
            colour+=vec3(.55,.75,1.)*exp(-pow(length(uv-.5)/.1,2.))*(.35+.15*sin(1.1*t));
        return colour;
    }
    int slot=int(uv.x*4.)+4*int(uv.y*4.);
    if (slot==10) base=team;
    vec3 lit=corridor_light(base,n,vec4(orm,0.),brightness,false);
    vec3 colour=lit*clamp(.075+1.16*v_shade,.31,1.)+base*(.09+.17*orm.b);
    if (slot==10) colour+=.33*team;
    if (slot==6) colour+=vec3(.45,.6,.9)*(.45+.15*sin(2.1*t+uv.y*40.));
    if (slot==15) colour+=vec3(.45,.65,1.)*(.6+.25*sin(1.7*t+uv.x*30.));
    if (slot==5) colour+=vec3(.25,.35,.5)*(.8+.2*sin(1.3*t));
    if (slot==8) colour+=vec3(.08,.16,.3);
    if (slot==12) colour+=vec3(1.,.66,.25)*(1.1+.2*sin(9.3*t)+.1*cos(14.*t));
    return colour;
}

// Beast Den: packed dirt, or the moss sleeping hollow with bit 16, and a
// sunken log along exposed room edges. Meshes share the den atlas: slot 10
// takes the owner's colour and slot 15 is trough water.
vec3 den_surface(vec2 uv,float lod,vec3 team,float brightness)
{
    bool floorTile=v_wall_layer==u_den_layers.x;
    float layer=float(u_casino_layers.y+216);
    vec2 tex=uv;
    mat2 basis=mat2(1.);
    if (!floorTile) layer+=9.;
    else
    {
        if ((v_team_colour & 16)!=0) layer+=6.;
        // Within the band, sample the log edge turned towards the nearest exposed edge.
        float best=.18;
        if ((v_wall_edges & 1)!=0 && uv.y<best) { best=uv.y; tex=vec2(uv.x,1.-uv.y); basis=mat2(1.,0.,0.,-1.); }
        if ((v_wall_edges & 2)!=0 && 1.-uv.y<best) { best=1.-uv.y; tex=vec2(1.-uv.x,uv.y); basis=mat2(-1.,0.,0.,1.); }
        if ((v_wall_edges & 4)!=0 && uv.x<best) { best=uv.x; tex=vec2(1.-uv.y,1.-uv.x); basis=mat2(0.,-1.,-1.,0.); }
        if ((v_wall_edges & 8)!=0 && 1.-uv.x<best) { best=1.-uv.x; tex=vec2(uv.y,uv.x); basis=mat2(0.,1.,1.,0.); }
        if (best<.18) layer=float(u_casino_layers.y+219);
    }
    if (floorTile && (v_team_colour & 64)!=0)
    {
        // Burrow shaft walls: the dirt, darkened, with roots and deepening shadow.
        vec3 dirt=textureLod(u_wall_albedo,vec3(uv,float(u_casino_layers.y+216)),lod).rgb;
        float root=smoothstep(.035,.0,abs(fract(uv.x*3.+.35*sin(uv.y*9.+uv.x*4.))-.5)-.43);
        vec3 wall=mix(dirt*.42,vec3(.2,.13,.07),.75*root);
        return wall*clamp(.12+.8*v_shade,.18,.65)*(.45+.55*uv.y);
    }
    if (floorTile && (v_team_colour & 32)!=0)
    {
        // The bottom of the burrow: near black, with eyes glinting in the
        // owner's colour that blink at their own pace.
        vec3 dirt=textureLod(u_wall_albedo,vec3(uv,float(u_casino_layers.y+216)),lod).rgb;
        vec3 colour=dirt*.12*(.4+.6*smoothstep(.0,.17,length(uv-.5)));
        vec3 glow=mix(team,vec3(1.,.82,.3),.45)*2.2;
        // Floor UVs span the slab: the mouth is its middle third.
        vec4 eyes[3]=vec4[3](vec4(.42,.45,.47,.45),vec4(.53,.55,.58,.54),vec4(.4,.6,.44,.61));
        for (int i=0;i<3;++i)
        {
            float lid=step(.05,fract(u_kit_time*(.17+.06*float(i))+.37*float(i)));
            float e=0.;
            e+=smoothstep(.012,.005,length((uv-eyes[i].xy)*vec2(1.,1.6)));
            e+=smoothstep(.012,.005,length((uv-eyes[i].zw)*vec2(1.,1.6)));
            colour+=glow*e*lid*(.7+.3*sin(u_kit_time*1.3+float(i)));
        }
        return colour;
    }
    vec3 base=textureLod(u_wall_albedo,vec3(tex,layer),lod).rgb;
    vec3 n=normalize(textureLod(u_wall_albedo,vec3(tex,layer+1.),lod).rgb*2.-1.);
    vec3 orm=textureLod(u_wall_albedo,vec3(tex,layer+2.),lod).rgb;
    if (floorTile)
    {
        n.xy=basis*n.xy;
        vec3 lit=corridor_light(base,n,vec4(orm,0.),brightness,true);
        return lit*(.91+.5*dot(n,normalize(vec3(-.56,.74,.25))))+(.08+.16*orm.b)*base;
    }
    int slot=int(uv.x*4.)+4*int(uv.y*4.);
    if (slot==10) base=team;
    vec3 lit=corridor_light(base,n,vec4(orm,0.),brightness,false);
    vec3 colour=lit*clamp(.075+1.16*v_shade,.31,1.)+base*(.09+.17*orm.b);
    if (slot==10) colour+=.33*team;
    if (slot==15) colour+=vec3(.05,.12,.11)*(.7+.3*sin(1.9*u_kit_time+uv.x*60.));
    return colour;
}

// Bridge meshes: 64 marks the deck and bits 16 and 32 select its surface.
// The fittings share one atlas. Slot 13 holds embers, slot 14 lamp glass.
vec3 bridge_surface(vec2 uv,float lod,vec3 team,float brightness)
{
    bool stone=v_wall_layer==u_bridge_layers.y;
    bool deck=(v_team_colour & 64)!=0;
    int surface=(v_team_colour >> 4) & 3;
    float layer=float(u_casino_layers.y+156)+(deck ? 3.*float(3*int(stone)+min(surface,2)) : 18.);
    vec2 tex=clamp(uv,.002,.998);
    vec3 base=textureLod(u_wall_albedo,vec3(tex,layer),lod).rgb;
    vec3 n=normalize(textureLod(u_wall_albedo,vec3(tex,layer+1.),lod).rgb*2.-1.);
    vec3 orm=textureLod(u_wall_albedo,vec3(tex,layer+2.),lod).rgb;
    float t=u_kit_time;
    if (deck)
    {
        vec3 lit=corridor_light(base,n,vec4(orm,0.),brightness,true);
        vec3 colour=lit*(.92+.48*dot(n,normalize(vec3(-.56,.74,.25))))+(.1+.18*orm.b)*base;
        // Heat from the lava picks out the basalt joints.
        if (stone) colour+=vec3(.5,.16,.04)*(1.-orm.r)*.35*(.8+.2*sin(1.7*t+uv.x*9.));
        return colour*clamp(.25+1.1*v_shade,.45,1.);
    }
    int slot=int(uv.x*4.)+4*int(uv.y*4.);
    if (slot==10) base=team;
    vec3 lit=corridor_light(base,n,vec4(orm,0.),brightness,false);
    vec3 colour=lit*clamp(.075+1.16*v_shade,.31,1.)+base*(.09+.17*orm.b);
    if (slot==10) colour+=.33*team;
    if (slot==12) colour+=.22*base;
    if (slot==13) colour+=vec3(1.,.42,.1)*(1.05+.2*sin(5.3*t+uv.y*30.)+.1*cos(11.*t));
    if (slot==14) colour+=vec3(1.,.62,.22)*(1.1+.08*sin(9.*t));
    return colour;
}

// Periodic interference keeps the caustics continuous across adjacent slabs.
float temple_caustics(vec2 uv,float t)
{
    vec2 p=uv*6.2831853;
    vec2 q=3.*p+1.08*sin(2.*p.yx+vec2(t,-t))+.71*cos(p+1.7*t);
    float a=sin(q.x+.65*cos(q.y+t))+cos(q.y+.73*sin(q.x-t));
    return exp(-4.7*abs(a));
}

vec3 temple_surface(vec2 uv,float lod,vec3 team,float brightness)
{
    bool floorTile=v_wall_layer==u_temple_layers.x;
    bool pool=(v_team_colour & 16)!=0;
    bool framed=(v_team_colour & 32)!=0;
    bool praying=(v_team_colour & 64)!=0;
    float t=u_kit_time;
    float layer=float(u_casino_layers.y+120);
    vec2 p=uv-.5;
    vec2 sampleUV=uv;
    float edge=1.;
    int mask=pool ? v_wall_connectors : v_wall_edges;
    if ((mask & 1)!=0) edge=min(edge,uv.y);
    if ((mask & 2)!=0) edge=min(edge,1.-uv.y);
    if ((mask & 4)!=0) edge=min(edge,uv.x);
    if ((mask & 8)!=0) edge=min(edge,1.-uv.x);
    bool rim=pool && edge<.116;
    if (!floorTile) layer+=9.;
    else if (rim)
    {
        // Fluted stone coping only on the outer bank of the water.
        float along=abs(abs(p.y)-(.5-edge))<.0001 ? uv.x : uv.y;
        sampleUV=vec2(clamp(along,.16,.84),edge*1.382);
        layer+=3.;
    }
    else if (pool)
    {
        sampleUV+=.007*sin(18.84956*uv.yx+vec2(t,-t))+.004*cos(31.41593*uv+1.3*t);
        layer+=6.;
    }
    else if (framed) layer+=3.;
    vec3 base=textureLod(u_wall_albedo,vec3(sampleUV,layer),lod).rgb;
    vec3 n=normalize(textureLod(u_wall_albedo,vec3(sampleUV,layer+1.),lod).rgb*2.-1.);
    vec3 orm=textureLod(u_wall_albedo,vec3(sampleUV,layer+2.),lod).rgb;
    if (floorTile && pool && !rim)
    {
        float bank=smoothstep(.115,.228,edge);
        float stepEdge=exp(-260.*abs(edge-.147))+.65*exp(-240.*abs(edge-.192));
        float sun=temple_caustics(uv,.53*t);
        float foam=temple_caustics(uv*2.,-.38*t);
        vec3 water=base*(.48+.54*bank+.23*n.y+.23*brightness)
            +vec3(.088,.62,.52)*(.11*foam+.26*sun+.42*stepEdge+.21*foam*sun);
        if (framed)
        {
            // A submerged trident surrounded by a pair of votive rings.
            vec2 q=p+.006*sin(p.yx*25.+t*1.9);
            float r=length(q);
            float d=min(abs(r-.328),abs(r-.297));
            float x=abs(q.x);
            float stem=max(x-.018,abs(q.y)-.159);
            float point=abs(q.y+.163)+1.65*x-.072;
            float prong=max(abs(x-.118-.069*pow(max(0.,.5-q.y*4.),3.))-.016,abs(q.y)-.117);
            float foot=max(abs(q.y-.127)-.018,x-.136);
            float seal=min(d-.005,min(min(stem,point),min(foot,prong)));
            float pulse=praying ? .78+.22*sin(2.6*t) : .37;
            water+=vec3(.27,.82,.64)*pulse*exp(-44.*max(0.,seal));
            water=mix(water,vec3(.97,.74,.35),(.41+.44*pulse)*(1.-smoothstep(-.003,.004,seal)));
        }
        return water;
    }
    if (floorTile)
    {
        vec2 badge=abs(sampleUV-.5);
        if ((framed || rim) && abs(max(badge.x,badge.y)-.419)+1.54*min(badge.x,badge.y)<.032)
            base=team;
        float shade=pool ? 1. : .5+.5*smoothstep(.018,.35,edge);
        if (!pool && v_wall_connectors!=0)
        {
            vec2 local=p,halfSpan=vec2(0.);
            if (v_wall_connectors>=10)
            {
                int side=v_wall_connectors-10;
                if (side>=2) local=local.yx;
                local.y-=((side&1)==0 ? -1. : 1.)*.253;
                halfSpan.x=.32;
            }
            else
            {
                int cell=v_wall_connectors-1;
                local-=(vec2(cell%3,cell/3)-1.)/3.;
            }
            shade*=.23+.77*smoothstep(.075,.258,length(max(abs(local)-halfSpan,vec2(0.))));
        }
        vec3 lit=corridor_light(base,n,vec4(orm,0.),brightness,true);
        return shade*(lit*(.91+.48*dot(n,normalize(vec3(-.54,.7,.22))))+(.112+.21*orm.b)*base);
    }
    int slot=int(uv.x*4.)+4*int(uv.y*4.);
    if (slot==10) base=team;
    vec3 lit=corridor_light(base,n,vec4(orm,0.),brightness,false);
    vec3 colour=lit*clamp(.08+1.15*v_shade,.33,1.)+base*(.11+.18*orm.b);
    if (slot==10) colour+=.37*base;
    if (slot==12) colour+=vec3(.025,.33,.28)*(.44+temple_caustics(uv*4.,.65*t));
    if (slot==13) colour+=vec3(.37,.83,.79)*(.64+.27*sin(uv.y*422.-10.*t));
    if (slot==14) colour+=vec3(1.,.49,.093)*(1.+.14*sin(7.*t)+.08*cos(17.*t));
    return colour;
}

vec3 scavenger_surface(vec2 uv, float lod, vec3 team, float brightness)
{
    bool floorTile = v_wall_layer == u_scavenger_layers.x;
    bool singing = (v_team_colour & 64)!=0;
    float power = singing ? .88+.12*sin(u_kit_time*3.6) : .24;
    vec3 violet = vec3(.56,.145,1.);
    float layer = float(u_casino_layers.y + 108);
    int pattern = (v_team_colour >> 4) & 3;
    layer += floorTile ? 3.*float(pattern) : 9.;
    vec3 base = textureLod(u_wall_albedo,vec3(uv,layer),lod).rgb;
    vec3 n = normalize(textureLod(u_wall_albedo,vec3(uv,layer+1.),lod).rgb*2.-1.);
    vec3 orm = textureLod(u_wall_albedo,vec3(uv,layer+2.),lod).rgb;
    if (floorTile)
    {
        vec2 p=uv-.5;
        float r=length(p);
        float edge=1.;
        if ((v_wall_edges & 1)!=0) edge=min(edge,uv.y);
        if ((v_wall_edges & 2)!=0) edge=min(edge,1.-uv.y);
        if ((v_wall_edges & 4)!=0) edge=min(edge,uv.x);
        if ((v_wall_edges & 8)!=0) edge=min(edge,1.-uv.x);
        float shade=.44+.56*smoothstep(.03,.37,edge);
        if (v_wall_connectors!=0)
        {
            vec2 contact=vec2(max(0.,abs(p.x)-(v_wall_connectors==2 ? .275 : .0)),p.y);
            shade *= .23+.77*smoothstep(.074,.253,length(contact));
        }
        if (pattern!=0 && dot(abs(abs(p)-.453),vec2(1.53,1.)) < .031)
            base=team;
        vec3 lit=corridor_light(base,n,vec4(orm,0.),brightness,true);
        float rake=dot(n,normalize(vec3(-.5,.75,.35)));
        vec3 colour=lit*(.72+.56*rake)+(.081+.224*orm.b)*base;
        if (pattern==2)
        {
            float angle=atan(p.y,p.x);
            float wave=.5+.5*cos(2.*angle-30.*sqrt(r/.267)-u_kit_time*4.);
            float amethyst=smoothstep(.045,.265,base.b-base.r)*(1.-smoothstep(.251,.271,r));
            colour+=power*(amethyst*(.44*base+wave*wave*violet*.65)+violet*.2*exp(-10.*r*r));
        }
        return colour*shade;
    }
    int slot=int(uv.x*4.)+4*int(uv.y*4.);
    if (slot==10) base=team*(.47+.53*base.r);
    vec3 lit=corridor_light(base,n,vec4(orm,0.),brightness,false);
    vec3 colour=lit*clamp(.1+1.11*v_shade,.32,1.)+base*(.105+.19*orm.b);
    if (slot==10) colour+=base*.37;
    if (pattern==2 && (slot==13 || slot==14))
    {
        vec2 q=fract(uv*4.)-.5;
        float r=length(q);
        float wave=.5+.5*cos(atan(q.y,q.x)*2.+r*20.-u_kit_time*2.6);
        float glint=wave*wave*wave;
        return .24*base+violet*(.22+power*(.42+.65*glint))
            +vec3(.75,.56,.94)*power*(.38*glint+exp(-64.*r*r));
    }
    if (slot==13 || slot==14)
        colour+=power*(.36+.76*v_shade)*base+(slot==14 ? violet*.55 : vec3(.0));
    if (pattern==1)
    {
        // Wall UVs run across the complete bay, keeping the sound waves
        // continuous across individual stones as the camera rotates.
        vec2 wall=(fract(uv*4.)-vec2(.5,.938))*vec2(3.57,-4.63);
        vec2 p=vec2(abs(wall.x)-.927,wall.y-2.45);
        float r=length(p);
        float arc=abs(fract((r-.361)*5.2)-.5);
        float lines=(1.-smoothstep(.018,.056+fwidth(arc),arc))*smoothstep(.38,.46,r)
            *(1.-smoothstep(.92,1.07,r))*(1.-smoothstep(.49,.72,abs(p.y)));
        float wave=.5+.5*cos(7.*r-u_kit_time*4.2);
        if (slot<=4 && abs(wall.x)>.205)
            colour+=violet*power*(lines*(.55+.41*wave)+.16*wave*exp(-2.*r*r));
    }
    return colour;
}

vec3 workshop_surface(vec2 uv, float lod, vec3 team, float brightness)
{
    bool floorTile = v_wall_layer == u_work_room_floors.z;
    float layer = float(u_casino_layers.y + 96);
    vec2 local = uv-.5;
    vec2 mirror = vec2((v_team_colour & 32)!=0 ? -1. : 1.,(v_team_colour & 64)!=0 ? -1. : 1.);
    float edge = 1.;
    bool vent = false;
    bool vertical = false;
    const float band = .107;
    if (floorTile)
    {
        vec2 dist = vec2(1.);
        if ((v_wall_edges & 1)!=0) dist.y = uv.y;
        if ((v_wall_edges & 2)!=0) dist.y = min(dist.y,1.-uv.y);
        if ((v_wall_edges & 4)!=0) dist.x = uv.x;
        if ((v_wall_edges & 8)!=0) dist.x = min(dist.x,1.-uv.x);
        edge = min(dist.x,dist.y);
        if (edge < band)
        {
            vertical = dist.x < dist.y;
            uv = vec2(vertical ? uv.y : uv.x,clamp(edge/band,.01,.99));
            layer += 6.;
        }
        else
        {
            vent = (v_team_colour & 16)!=0;
            if (vent) layer += 3.;
            uv = .5+mirror*local;
        }
    }
    else layer += 9.;
    vec3 base = textureLod(u_wall_albedo,vec3(uv,layer),lod).rgb;
    vec3 n = textureLod(u_wall_albedo,vec3(uv,layer+1.),lod).rgb*2.-1.;
    vec3 orm = textureLod(u_wall_albedo,vec3(uv,layer+2.),lod).rgb;
    if (floorTile)
    {
        if (edge >= band) n.xy *= mirror;
        else
        {
            n.y *= (vertical ? local.x : local.y) > 0. ? -1. : 1.;
            if (vertical) n.xy = n.yx;
        }
        float shade = mix(.52,1.,smoothstep(.0,.31,edge));
        if (v_wall_connectors!=0) shade *= mix(.27,1.,smoothstep(.122,.267,length(local)));
        vec3 lit = corridor_light(base,normalize(n),vec4(orm,0.),brightness,true);
        float rake = dot(normalize(n),normalize(vec3(-.48,.72,.36)));
        vec3 colour = lit*(.74+.61*rake)+.055*base;
        if (vent)
        {
            float ember = smoothstep(.06,.31,base.r-base.g)*(1.-smoothstep(.13,.57,orm.b));
            vec2 coal = (uv-vec2(.51,.64))*vec2(3.9,3.6);
            float heat = exp(-1.36*dot(coal,coal))*(.92+.12*sin(u_kit_time*3.1+local.x*14.+local.y*8.));
            colour *= 1.-.82*ember;
            colour += vec3(.19,.026,.002)*ember+vec3(1.,.253+.2*heat,.013)*heat*(1.18*ember+.14);
        }
        return colour*shade;
    }

    int slot = int(uv.x*4.) + 4*int(uv.y*4.);
    vec2 p = (fract(uv*4.)-vec2(.5,.938))*vec2(3.57,-4.63);
    float fire = clamp(1.18-.4*p.y+.16*sin(p.x*15.+u_kit_time*4.)
        +.1*sin(p.y*14.-u_kit_time*6.3),0.,1.);
    if (slot == 14)
    {
        if ((v_team_colour & 32)!=0)
            fire=.49+.4*cos(4.2*p.x)*cos(3.1*(p.y-1.86))+.09*sin(7.*u_kit_time+6.*p.x);
        return mix(vec3(.87,.083,.005),vec3(1.,.81,.164),fire*fire);
    }
    if (slot == 10) base = team*(.53+.47*base.r);
    vec3 lit = corridor_light(base,normalize(n),vec4(orm,0.),brightness,false);
    vec3 colour = lit*clamp(.076+1.14*v_shade,.32,1.) + base*(slot==10 ? .36 : .115);
    if (slot==9 || slot==11 || slot==12) colour += .205*base;
    if ((v_team_colour & 16)!=0)
    {
        vec2 d = p-vec2(0.,1.16);
        colour += vec3(1.,.29,.025)*(.31+.18*fire)*exp(-1.49*dot(d,d));
    }
    return colour;
}

vec3 chamber_surface(vec2 uv, float lod, vec3 team, float brightness)
{
    bool floorTile = v_wall_layer == u_chamber_layers.x;
    float layer = float(u_casino_layers.y + 84);
    vec2 local = uv - .5;
    float edge = 1.;
    const float band = .126;
    vec2 mirror = vec2((v_team_colour & 32)!=0 ? -1. : 1.,(v_team_colour & 64)!=0 ? -1. : 1.);
    if (floorTile)
    {
        vec2 dist = vec2(1.);
        if ((v_wall_edges & 1)!=0) dist.y = uv.y;
        if ((v_wall_edges & 2)!=0) dist.y = min(dist.y,1.-uv.y);
        if ((v_wall_edges & 4)!=0) dist.x = uv.x;
        if ((v_wall_edges & 8)!=0) dist.x = min(dist.x,1.-uv.x);
        edge = min(dist.x,dist.y);
        if (edge < band)
        {
            layer += 6.;
            uv = vec2(dist.x < dist.y ? uv.y : uv.x,clamp(edge/band,.01,.99));
        }
        else
        {
            if ((v_team_colour & 16)!=0)
            {
                // Depth-test the moving tile and shaft through a fixed opening.
                if (length(local) < .299) discard;
                layer += 3.;
            }
            uv = .5 + local*mirror;
        }
    }
    else layer += 9.;
    vec3 base = textureLod(u_wall_albedo,vec3(uv,layer),lod).rgb;
    vec3 n = textureLod(u_wall_albedo,vec3(uv,layer+1.),lod).rgb*2.-1.;
    vec3 orm = textureLod(u_wall_albedo,vec3(uv,layer+2.),lod).rgb;
    if (floorTile)
    {
        if (edge >= band) n.xy *= mirror;
        else if (abs(uv.x-.5)*22. + abs(uv.y-.691)*4.1 < 1.) base = team;
        float shade = mix(.54,1.,smoothstep(.012,.381,edge));
        if (v_wall_connectors != 0)
        {
            int cell = v_wall_connectors - 1;
            vec2 offset = vec2(cell%3-1,cell/3-1)/3.;
            shade *= .32+.68*smoothstep(.08,.211,length(local-offset));
        }
        vec3 lit = corridor_light(base,normalize(n),vec4(orm,0.),brightness,true);
        float rake = dot(normalize(n),normalize(vec3(-.46,.76,.31)));
        return (lit*(.697+.72*rake)+.069*base)*shade;
    }
    int slot = int(uv.x*4.) + 4*int(uv.y*4.);
    if (slot == 14) return (v_team_colour & 32)!=0 ? vec3(1.,.39,.062)+.09*base : vec3(1.,.79,.38)+.19*base;
    if (slot == 10) base = team*(.46+.54*base.r);
    vec3 lit = corridor_light(base,normalize(n),vec4(orm,0.),brightness,false);
    vec3 colour = lit*clamp(.1+1.13*v_shade,.31,1.) + base*(slot==10 ? .355 : .131);
    if (slot==9 || slot==11 || slot==12) colour += .173*base;
    if ((v_team_colour & 16)!=0)
    {
        vec2 wall = (fract(uv*4.)-vec2(.5,.938))*vec2(3.57,-4.63);
        vec2 p = wall-vec2(0.,2.);
        colour += vec3(1.,.384,.07)*.55*exp(-2.5*dot(p,p));
    }
    return colour;
}

vec3 prison_surface(vec2 uv, float lod, vec3 team, float brightness)
{
    bool floorTile = v_wall_layer == u_extra_room_floors.x;
    float layer = float(u_casino_layers.y + 72);
    vec2 local = uv - .5;
    float edge = 1.;
    const float band = .107;
    int finish = (v_team_colour >> 4) & 7;
    vec2 mirror = vec2((finish & 2)!=0 ? -1. : 1.,(finish & 1)!=0 ? -1. : 1.);
    if (floorTile)
    {
        vec2 dist = vec2(1.);
        if ((v_wall_edges & 1)!=0) dist.y = uv.y;
        if ((v_wall_edges & 2)!=0) dist.y = min(dist.y,1.-uv.y);
        if ((v_wall_edges & 4)!=0) dist.x = uv.x;
        if ((v_wall_edges & 8)!=0) dist.x = min(dist.x,1.-uv.x);
        edge = min(dist.x,dist.y);
        if (edge < band)
        {
            layer += 6.;
            uv = vec2(dist.x < dist.y ? uv.y : uv.x,clamp(edge/band,.01,.99));
        }
        else
        {
            if (finish == 1) layer += 3.;
            uv = .5 + local*mirror;
        }
    }
    else layer += 9.;
    vec3 base = textureLod(u_wall_albedo,vec3(uv,layer),lod).rgb;
    vec3 n = textureLod(u_wall_albedo,vec3(uv,layer+1.),lod).rgb*2.-1.;
    vec3 orm = textureLod(u_wall_albedo,vec3(uv,layer+2.),lod).rgb;
    if (floorTile)
    {
        if (edge >= band) n.xy *= mirror;
        float shade = mix(.55,1.,smoothstep(.015,.37,edge));
        // Contact beneath the feet and a short shadow from each run of bars.
        if (v_wall_connectors != 0)
        {
            vec4 line = vec4(local.y, -local.y, local.x, -local.x) + .333;
            for (int side=0; side<4; ++side)
            {
                if ((v_wall_connectors & (1 << side))==0) continue;
                float along = side < 2 ? local.x : local.y;
                float across = line[side];
                float rail = abs(fract((along + across*.36)*11.125 + .5)-.5);
                shade *= .39+.61*smoothstep(.0,.142,abs(across));
                shade *= 1.-.235*(1.-smoothstep(.035,.152,abs(across)))*(1.-smoothstep(.12,.37,rail));
            }
        }
        if (finish >= 4)
        {
            bool pallet = finish == 4 || finish == 7;
            vec2 p = abs(local*mirror+vec2(pallet ? .167 : .333,.333));
            float d = pallet ? length(max(p-vec2(.278,.117),vec2(0.))) : length(p)-.084;
            shade *= .35+.65*smoothstep(.0,.108,d);
        }
        vec3 lit = corridor_light(base,normalize(n),vec4(orm,0.),brightness,true);
        float rake = dot(normalize(n),normalize(vec3(-.46,.76,.31)));
        return (lit*(.71+.73*rake)+.068*base)*shade*vec3(.943,.987,1.054);
    }
    int slot = int(uv.x*4.) + 4*int(uv.y*4.);
    if (slot == 14) return vec3(1.,.81,.47)+.17*base;
    if (slot == 10) base = team*(.52+.54*base.r);
    vec3 lit = corridor_light(base,normalize(n),vec4(orm,0.),brightness,false);
    vec3 colour = lit*clamp(.08+1.12*v_shade,.32,1.) + base*(slot==10 ? .37 : .128);
    if (slot == 9 || slot == 11 || slot == 12 || slot == 13) colour += .168*base;
    if (slot == 8) colour += .104*base;
    if (slot == 15) colour += vec3(.043,.116,.147);
    if ((v_team_colour & 16)!=0)
    {
        vec2 wall = (fract(uv*4.)-vec2(.5,.938))*vec2(3.57,-4.63);
        vec2 p = wall-vec2(.137,1.97);
        colour += vec3(1.,.393,.082)*.62*exp(-2.25*dot(p,p));
    }
    return colour;
}

// The Training Room uses one floor triplet per finish, a perimeter strip and a gear atlas.
vec3 training_surface(vec2 uv, float lod, vec3 team, float brightness)
{
    bool floorTile = v_wall_layer == u_work_room_floors.x;
    float layer = float(u_casino_layers.y + 60);
    vec2 local = uv - .5;
    float edge = 1.;
    const float band = .132;
    bool post = (v_team_colour & 16)!=0;
    vec2 mirror = vec2((v_team_colour & 32)!=0 ? -1. : 1.,(v_team_colour & 64)!=0 ? -1. : 1.);
    if (floorTile)
    {
        vec2 dist = vec2(1.);
        if ((v_wall_edges & 1)!=0) dist.y = uv.y;
        if ((v_wall_edges & 2)!=0) dist.y = min(dist.y,1.-uv.y);
        if ((v_wall_edges & 4)!=0) dist.x = uv.x;
        if ((v_wall_edges & 8)!=0) dist.x = min(dist.x,1.-uv.x);
        edge = min(dist.x,dist.y);
        if (edge < band)
        {
            layer += 6.;
            uv = vec2(dist.x < dist.y ? uv.y : uv.x,clamp(edge/band,.01,.99));
        }
        else
        {
            if (post) layer += 3.;
            uv = .5 + local*mirror;
        }
    }
    else layer += 9.;
    vec3 base = textureLod(u_wall_albedo,vec3(uv,layer),lod).rgb;
    vec3 n = textureLod(u_wall_albedo,vec3(uv,layer+1.),lod).rgb*2.-1.;
    vec3 orm = textureLod(u_wall_albedo,vec3(uv,layer+2.),lod).rgb;
    if (floorTile)
    {
        if (edge >= band) n.xy *= mirror;
        else if (uv.y > .403 && uv.y < .66) base = team*(.48+.54*base.r);
        float shade = mix(.63,1.,smoothstep(.015,.32,edge));
        if (post)
        {
            shade *= .36+.64*smoothstep(.11,.223,length(local));
            shade *= .64+.36*smoothstep(.018,.17,length(local-vec2(.074,.088)));
        }
        vec3 lit = corridor_light(base,normalize(n),vec4(orm,0.),brightness,true);
        float rake = dot(normalize(n),normalize(vec3(-.46,.76,.31)));
        float chalk = post ? smoothstep(.4,.69,base.g) : 0.;
        return (lit*(.71+.72*rake)+(.059+.216*chalk)*base)*shade;
    }
    int slot = int(uv.x*4.) + 4*int(uv.y*4.);
    if (slot == 14) return vec3(1.,.79,.39)+.17*base;
    if (slot == 10) base = team*(.45+.56*base.r);
    vec3 lit = corridor_light(base,normalize(n),vec4(orm,0.),brightness,false);
    vec3 colour = lit*clamp(.09+1.12*v_shade,.29,1.) + base*(slot==10 ? .31 : .119);
    if (slot == 12 || slot == 13 || slot == 11) colour += .184*base;
    if (slot == 9) colour += .095*base;
    if ((v_team_colour & 48)!=0)
    {
        vec2 wall = (fract(uv*4.)-vec2(.5,.938))*vec2(3.57,-4.63);
        float r = length(wall-vec2(0.,2.19));
        if (slot==6 || slot==7 || slot==10)
            colour *= .56+.44*smoothstep(.0,.35,min(1.16-abs(wall.x),wall.y-1.41));
        if ((v_team_colour & 16)!=0)
            colour += vec3(1.,.405,.083)*.62*exp(-2.5*r*r);
    }
    return colour;
}

// Library triplets follow the Lair in the terrain array.
vec3 library_surface(vec2 uv, float lod, vec3 team, float brightness)
{
    bool floorTile = v_wall_layer == u_work_room_floors.y;
    float layer = float(u_casino_layers.y + 48);
    vec2 local = uv - .5;
    float edge = 1.;
    if (floorTile)
    {
        vec2 dist = vec2(1.);
        if ((v_wall_edges & 1)!=0) dist.y = uv.y;
        if ((v_wall_edges & 2)!=0) dist.y = min(dist.y,1.-uv.y);
        if ((v_wall_edges & 4)!=0) dist.x = uv.x;
        if ((v_wall_edges & 8)!=0) dist.x = min(dist.x,1.-uv.x);
        edge = min(dist.x,dist.y);
        const float band = .119;
        if (edge < band)
        {
            layer += 6.;
            if (max(dist.x,dist.y) < band)
                uv = vec2(dist.x/band,.01+.48*dist.y/band);
            else
                uv = vec2(dist.x < dist.y ? uv.y : uv.x,.51+.48*edge/band);
        }
        else if ((v_team_colour & 112)==16) layer += 3.;
    }
    else layer += 9.;
    vec3 base = textureLod(u_wall_albedo,vec3(uv,layer),lod).rgb;
    vec3 n = textureLod(u_wall_albedo,vec3(uv,layer+1.),lod).rgb*2.-1.;
    vec3 orm = textureLod(u_wall_albedo,vec3(uv,layer+2.),lod).rgb;
    if (floorTile)
    {
        float shade = mix(.52,1.,smoothstep(.01,.41,edge));
        if ((v_team_colour & 64)!=0)
        {
            if ((v_team_colour & 32)!=0) local = vec2(local.y,-local.x);
            float desk = length(max(abs(local)-vec2(.31,.09),vec2(0.)));
            float stool = length(local-vec2(0.,.324));
            float shadow = length(max(abs(local-vec2(.055,.062))-vec2(.31,.10),vec2(0.)));
            shade *= .45+.55*smoothstep(.0,.14,min(desk,stool-.076));
            shade *= .65+.35*smoothstep(.01,.126,shadow);
        }
        else if ((v_team_colour & 32)!=0)
        {
            shade *= .34+.66*smoothstep(.105,.233,length(local));
            shade *= .63+.37*smoothstep(.025,.153,length(local-vec2(.078,.079)));
        }
        vec3 lit = corridor_light(base,normalize(n),vec4(orm,0.),brightness,true);
        float rake = dot(normalize(n),normalize(vec3(-.45,.71,.33)));
        return (lit*(.77+.71*rake)+.055*base)*shade;
    }
    int slot = int(uv.x*4.) + 4*int(uv.y*4.);
    if (slot == 14) return vec3(1.,.81,.43)+.16*base;
    if (slot == 10) base = team*(.82+.58*base.g);
    vec3 lit = corridor_light(base,normalize(n),vec4(orm,0.),brightness,false);
    vec3 colour = lit*clamp(.11+1.08*v_shade,.27,1.) + base*(slot==10 ? .36 : .13);
    vec2 panel = fract(uv*4.);
    if ((v_team_colour & 80)!=0)
    {
        // The spines sit behind the projecting oak ledges and arch stones.
        vec2 wall = (panel-vec2(.5,.938))*vec2(3.57,-4.63);
        float lip = min(abs(wall.y-1.21),abs(wall.y-1.94));
        float arch = length(vec2(wall.x,max(0.,wall.y-2.46)*1.36));
        float recess = smoothstep(.04,.19,lip)*smoothstep(.0,.21,1.06-arch);
        if (abs(wall.x)<1.01 && wall.y>.52 && wall.y<3.24 && slot!=7 && slot!=8 && slot!=9)
            colour *= .57+.43*recess;
    }
    if ((v_team_colour & 48)!=0)
    {
        vec2 centre = (v_team_colour & 16)!=0 ? vec2(.5,.60) : vec2(.347,.61);
        vec2 d = (panel-centre)*vec2(3.57,4.63);
        colour += (base+.12)*vec3(.72,.37,.13)*exp(-3.05*dot(d,d));
    }
    return colour;
}

vec3 lair_surface(vec2 uv, float lod, vec3 team, float brightness)
{
    bool boards = v_wall_layer == u_room_floor_layers.y;
    bool carpet = boards && (v_team_colour & 16)!=0;
    float layer = float(u_casino_layers.y + (boards ? (carpet ? 42 : 39) : 45));
    vec2 slab = uv;
    vec2 flip = vec2(1.);
    if (boards)
    {
        if ((v_team_colour & 32)!=0) flip.x = -1.;
        if ((v_team_colour & 64)!=0) flip.y = -1.;
        uv = .5 + flip*(uv-.5);
    }
    vec3 base = textureLod(u_wall_albedo,vec3(uv,layer),lod).rgb;
    vec3 n = textureLod(u_wall_albedo,vec3(uv,layer+1.),lod).rgb*2.-1.;
    vec3 orm = textureLod(u_wall_albedo,vec3(uv,layer+2.),lod).rgb;
    if (boards)
    {
        n.xy *= flip;
        float edge = 1.;
        if ((v_wall_edges & 1)!=0) edge=min(edge,slab.y);
        if ((v_wall_edges & 2)!=0) edge=min(edge,1.-slab.y);
        if ((v_wall_edges & 4)!=0) edge=min(edge,slab.x);
        if ((v_wall_edges & 8)!=0) edge=min(edge,1.-slab.x);
        vec3 lit = corridor_light(base,normalize(n),vec4(orm,0.),brightness,true);
        float rake = dot(normalize(n),normalize(vec3(-.45,.71,.33)));
        return (lit*(.88+.48*rake)+.113*base)*mix(.49,1.,smoothstep(.02,.34,edge));
    }
    int slot = int(uv.x*4.) + 4*int(uv.y*4.);
    if (slot == 14) return vec3(1.,.79,.36)+.18*base;
    if (slot == 10) base = team*(.86+.55*base.g);
    float facet = clamp(.145+1.03*v_shade,.32,1.);
    vec3 lit = corridor_light(base,normalize(n),vec4(orm,0.),brightness,false);
    vec3 colour = lit*facet+base*(slot==10 ? .34 : .128);
    if ((v_team_colour & 64)!=0)
    {
        vec2 delta = (fract(uv*4.)-vec2(.5,.60))*vec2(3.57,4.63);
        colour += (base+.098)*vec3(1.54,.701,.166)*exp(-1.9*dot(delta,delta));
    }
    return colour;
}

vec3 hatchery_surface(vec2 uv, float lod, vec3 team, float brightness)
{
    bool ground = v_wall_layer != u_heart_core_layer-1;
    vec2 slab = uv;
    vec2 signUV = vec2(1.);
    bool transposeUV = false;
    if (v_wall_layer == u_room_floor_layers.z)
    {
        if ((v_team_colour & 16)!=0) signUV.x = -1.;
        if ((v_team_colour & 32)!=0) signUV.y = -1.;
        transposeUV = (v_team_colour & 64)!=0;
        uv = .5 + signUV*((transposeUV ? slab.yx : slab)-.5);
    }
    float layer = float(u_casino_layers.y + (ground ? 33 : 36));
    vec3 base = textureLod(u_wall_albedo,vec3(uv,layer),lod).rgb;
    vec3 n = textureLod(u_wall_albedo,vec3(uv,layer+1.),lod).rgb*2.-1.;
    vec3 orm = textureLod(u_wall_albedo,vec3(uv,layer+2.),lod).rgb;
    if (ground)
    {
        n.xy *= signUV;
        if (transposeUV) n.xy = n.yx;
        uv = slab;
        vec3 lit = corridor_light(base,normalize(n),vec4(orm,0.),brightness,true);
        if (v_wall_layer == u_room_floor_layers.z+1)
            return lit*.57;
        float edge = 1.;
        if ((v_wall_edges & 1)!=0) edge=min(edge,uv.y);
        if ((v_wall_edges & 2)!=0) edge=min(edge,1.-uv.y);
        if ((v_wall_edges & 4)!=0) edge=min(edge,uv.x);
        if ((v_wall_edges & 8)!=0) edge=min(edge,1.-uv.x);
        if ((v_team_colour & 128)!=0)
        {
            vec2 d = abs(uv - .5 - signUV / 6.);
            lit *= mix(.45,1.,smoothstep(.15,.32,max(d.x,d.y)));
        }
        float rake = dot(normalize(n),normalize(vec3(-.72,.54,.34)));
        return (lit*(.88+.5*rake)+base*.08)*mix(.43,1.,smoothstep(.02,.37,edge));
    }
    int index = int(uv.x*4.) + 4*int(uv.y*4.);
    if (index == 14) return vec3(1.,.72,.27)+base*.24;
    if (index == 10) base = team*(.84+.52*base.g);
    vec3 lit = corridor_light(base,normalize(n),vec4(orm,0.),brightness,false);
    float facet = clamp(.13+1.01*v_shade,.32,1.);
    vec3 colour = lit*facet+base*(index==10 ? .32 : .113);
    if ((v_team_colour & 64)!=0)
    {
        // Local coordinates within each wall swatch, measured from the lantern.
        vec2 delta = (fract(uv*4.)-vec2(.5,.28))*vec2(3.57,4.63);
        colour += (base+.09)*vec3(1.38,.68,.16)*exp(-1.81*dot(delta,delta));
    }
    return colour;
}

vec3 vault_surface(vec2 uv, float lod, vec3 team, float brightness)
{
    bool floorTile = (v_team_colour & 32) != 0;
    float layer = float(u_casino_layers.y + (floorTile ? 27 : 30));
    ivec2 slot = ivec2(uv*4.);
    int index = slot.x + 4*slot.y;
    vec3 base = textureLod(u_wall_albedo,vec3(uv,layer),lod).rgb;
    vec3 n = textureLod(u_wall_albedo,vec3(uv,layer+1.),lod).rgb*2.-1.;
    vec3 orm = textureLod(u_wall_albedo,vec3(uv,layer+2.),lod).rgb;
    float facet = clamp(.06+1.08*v_shade,.28,1.);
    if (floorTile)
    {
        // Contact with masonry and real, visible deposits. Use slab space
        // to keep the penumbra attached while the camera pans and rotates.
        vec2 p = (uv-.5)*3.;
        float edge = 3.;
        if ((v_team_colour & 1)!=0) edge=min(edge,1.5+p.y);
        if ((v_team_colour & 2)!=0) edge=min(edge,1.5-p.y);
        if ((v_team_colour & 4)!=0) edge=min(edge,1.5+p.x);
        if ((v_team_colour & 8)!=0) edge=min(edge,1.5-p.x);
        float visibility = mix(.39,1.,smoothstep(.43,1.26,edge));
        if ((v_team_colour & 64)!=0)
        {
            float radius = length(p);
            visibility *= mix(.65,1.,smoothstep(.88,1.06,radius));
            visibility *= mix(.70,1.,smoothstep(.74,1.11,length(p-vec2(.14,.14))));
        }
        vec3 lit = corridor_light(base,normalize(n),vec4(orm,0.),brightness,true);
        // Raking light from one side catches the chipped stone bevels.
        float rake = dot(normalize(n),normalize(vec3(-.77,.58,.26)));
        return (lit*(.68+.31*facet+.54*rake)+.038*base)*visibility;
    }
    if (index == 10) base = team*(.67+.62*base.g);
    vec3 lit = corridor_light(base,normalize(n),vec4(orm,0.),brightness,false);
    if (index == 8 || index == 9)
        return lit*facet*facet*vec3(.96,.89,.79) + base*vec3(.29,.16,.065)*facet;
    if (index == 11)
        return lit*facet + base*.26;
    return lit*facet+base*(index == 10 ? .23 : .094);
}

// The Heart follows the corridor triplets. The 4x4 sheet
// shares one UV layout for the animated gem, its plinth and the wall fittings.
// Location within a material swatch doubles as a local coordinate for the
// emissive details. Apply falloff on the receiving mesh, independent of zoom.
vec3 heart_surface(vec2 uv, float lod, vec3 team, float brightness)
{
    float layer = float(u_casino_layers.y + 21);
    ivec2 slot = ivec2(uv*4.0);
    int index = slot.x + 4*slot.y;
    bool core = v_wall_layer == u_heart_core_layer;
    bool pavement = v_wall_layer == u_heart_core_layer-2;
    vec2 q = fract(uv*4.0);
    bool wall = !core && !pavement && q.x < .5;
    if (!core && !pavement && index == 15)
    {
        // Height gradient and rising streaks along the flame tongues.
        float h = clamp((.922-q.y)/.83,0.0,1.0);
        float tongue = floor(7.0*q.x);
        float edge = abs(fract(q.x*7.0)-.5);
        float wave = 6.5*h - u_kit_time*8.0 + tongue*3.9;
        float curl = sin(58.0*q.x + wave + 1.2*sin(wave*.7+q.x*12.0));
        float heat = clamp(1.04 - .84*h - .41*edge + .14*curl - .14*step(.5,tongue),0.0,1.0);
        vec3 flame = mix(vec3(.96,.115,.012),vec3(1.0,.65,.052),smoothstep(.0,.65,heat));
        return mix(flame,vec3(1.0,.975,.68),smoothstep(.5,1.0,heat));
    }
    vec2 p = vec2(0.0);
    float spill = 0.0;
    float shimmer = .94 + .06*sin(3.7*u_kit_time);
    if (pavement)
    {
        p = (q-.5)*10.0;
        vec2 quadrant = vec2(min(abs(p.x),abs(p.y)),max(abs(p.x),abs(p.y)));
        float ring = length(quadrant - vec2(0.0,3.11));
        float edge = length(max(abs(p)-3.56,vec2(0.0))) - .58;
        spill = .58*exp(-abs(ring-.43)*7.4) + .14*exp(-abs(edge)*9.0);
        if (index == 14)
            return vec3(1.0,.09,.018) + vec3(.0,.42,.15)*exp(-abs(ring-.42)*64.0)*shimmer;
        if (index == 13)
        {
            float flow = sin(14.0*length(p) - u_kit_time*3.4);
            return vec3(.56 + .065*flow,.014,.037) + vec3(.33,.042,.009)*exp(-abs(edge+.05)*28.0);
        }
    }
    else if (wall)
    {
        p = vec2((q.x-.25)/.15,(.94-q.y)/.22);
        float distanceToCrystal = length(vec2(p.x,max(abs(p.y-2.38)-1.18,0.0)));
        float side = abs(abs(p.x)-1.212);
        float shaft = smoothstep(.45,.9,p.y)*(1.0-smoothstep(3.10,3.54,p.y));
        spill = .52*exp(-distanceToCrystal*5.75) + .22*exp(-side*15.0)*shaft;
        if (index == 14)
        {
            float seam = abs(p.x)<.5 ? abs(p.x) : side*3.0;
            float fire = .55 + .13*sin(5.1*p.y+sin(12.0*p.y)) + .32*exp(-abs(p.y-2.38)*3.2);
            float glow = exp(-seam*21.0)*fire*shimmer;
            return vec3(.65,.007,.038) + vec3(.91,.35,.055)*glow;
        }
    }
    // Retile the PBR stone inside its swatch after decoding local coordinates.
    if (pavement || wall)
        uv = (vec2(slot) + .08 + .84*fract(p*vec2(.91,-.93)+.5))*.25;
    else if (!core)
        uv = (vec2(slot) + vec2(q.x*2.0-1.0,q.y))*.25;
    vec3 base = textureLod(u_wall_albedo,vec3(uv,layer),lod).rgb;
    vec3 n = textureLod(u_wall_albedo,vec3(uv,layer+1.0),lod).rgb*2.0-1.0;
    vec4 orm = textureLod(u_wall_albedo,vec3(uv,layer+2.0),lod);
    if (index == 10 && v_team_colour != 0)
        base = team * (.55+.62*base.g);
    float pulse = clamp(v_shade,0.0,1.0);
    if (core && index == 13)
    {
        // Smooth vertex lighting packed inside the ruby swatch. Export flips V.
        vec2 light = (fract(uv * 4.0) - 0.5) / vec2(.41, -.41);
        float key = smoothstep(-.43, 1.0, light.x);
        float glint = pow(clamp(light.y, 0.0, 1.0), 36.0);
        vec3 ruby = mix(vec3(.15,.006,.037), vec3(.79,.036,.088), key);
        ruby *= (.67 + .37*base.r) * (.61 + .43*pulse);
        return ruby + vec3(.69,.35,.29)*glint;
    }
    vec3 lit = corridor_light(base,normalize(n),vec4(orm.rgb,0.0),brightness,
                              pavement);
    lit += vec3(1.0,.084,.024)*spill*shimmer;
    float facet = clamp(.12+v_shade*.87,.35,1.0);
    if (index == 10)
        return lit*.7 + base*.27;
    if (orm.b>.72)
        return lit*facet*(core ? .89 : .79) + (core ? base*vec3(.22,.105,.03) : vec3(0.0));
    if (index < 5)
        return lit*facet + base*(.055+.06*facet);
    // Keep the translucent red cuts distinct at the peak of the beat.
    vec3 ruby = lit * vec3(.63,.44,.65)*facet;
    ruby += vec3(1.0,.055,.019)*orm.a*(.245+.42*pulse);
    if (core)
        ruby += vec3(.126,.01,.026)*base.r;
    return ruby;
}

// The low nibble is a one-based keeper colour including the neutral slot.
// Entrance mist steps once per second. Blend the inlays and rift just
// before the next step, and stop blending as soon as ownership changes.
vec3 portal_colour(vec3 team)
{
    if ((v_team_colour & 32) != 0)
    {
        int next = (v_team_colour & 15) % 9;
        if (next == 5) next = 6;
        team = mix(team,u_team_colours[next],smoothstep(.54,1.0,fract(u_kit_time)));
    }
    return team;
}

float mist_hash(vec2 p)
{
    vec3 q = fract(p.xyx * vec3(.1031,.1030,.0973));
    q += dot(q,q.yzx+33.33);
    return fract((q.x+q.y)*q.z);
}

float mist_noise(vec2 p)
{
    vec2 cell = floor(p);
    vec2 w = fract(p);
    w = w*w*(3.0-2.0*w);
    return mix(mix(mist_hash(cell),mist_hash(cell+vec2(1,0)),w.x),
               mix(mist_hash(cell+vec2(0,1)),mist_hash(cell+vec2(1)),w.x),w.y);
}

vec4 research_spark(vec2 p, vec3 state)
{
    float seed = state.x, age = state.y;
    float r2 = dot(p,p);
    float fade = smoothstep(0.,.14,age)*(1.-smoothstep(.56,1.,age));
    vec3 tint = state.z < 3.5 ? vec3(1.,.55,.13) : vec3(.25,.55,1.);
    if (state.z > 4.5)
    {
        float haze = exp(-5.7*r2)*(1.-smoothstep(.65,1.,r2))*fade;
        return vec4(u_wall_colour_matrix*vec3(.22,.34,.75)*haze*.58,.08*haze);
    }
    float turn = .28*sin(seed+age*5.);
    vec2 q = abs(mat2(cos(turn),-sin(turn),sin(turn),cos(turn))*p);
    float aa = clamp(fwidth(p.x),.012,.36);
    float rays = min(q.x+.34*q.y*q.y,q.y+.59*q.x*q.x);
    float point = 1.-smoothstep(.018,.045+.62*aa,rays);
    float soft = exp(-5.6*r2)*(1.-smoothstep(.68,1.,r2));
    float core = exp(-38.*r2);
    float flicker = .82+.18*sin(seed+age*13.);
    vec3 light = tint*(.75*soft+.57*point)+vec3(1.,.98,.91)*(.97*core+.57*point);
    return vec4(u_wall_colour_matrix*light*fade*flicker,fade*(.36*core+.18*soft));
}

// Turbulence moves with the particles. Every sprite fades before its
// centre wraps to the bottom of the spiral.
vec4 portal_mist(vec2 p, vec3 state)
{
    float r2 = dot(p,p);
    if (r2>=1.0) discard;
    float seed=state.x, age=state.y;
    float time=u_kit_time;
    float turn = seed + 1.74*age + .3*sin(time+seed);
    vec2 pos = mat2(cos(turn),-sin(turn),sin(turn),cos(turn))*p;
    vec2 drift = vec2(seed,age*2.6);
    mat2 twist = mat2(1.64,1.37,-1.37,1.64);
    vec2 q = pos*2.1+drift;
    float w = mist_noise(q);
    q = twist*q + vec2(w*1.78,age);
    float eddy = mist_noise(q);
    q = twist*q + eddy;
    float n = .45*w+.29*eddy+.17*mist_noise(q)+.09*mist_noise(twist*q);
    float cloud = smoothstep(.13,.88,n+.28-.77*r2);
    float fade = smoothstep(.0,.16,age)*(1.0-smoothstep(.69,1.0,age));
    float core = state.z>1.5 ? 1.0 : .0;
    vec3 team = portal_colour(u_team_colours[clamp((v_team_colour&15)-1,0,8)]);
    float lit = 1.0-step(.5,state.z);
    vec3 scattered = team*(.23+1.02*n+.17*lit)+vec3(.075,.065,.083);
    float heat = smoothstep(.45,.87,n+.16*core+.125*lit-.33*r2);
    vec3 colour = scattered + mix(team,vec3(1.0),.78)*heat*(.51+.36*core);
    float alpha = fade*cloud*(.48+.08*core)*(1.0-smoothstep(.51,1.0,r2));
    return vec4(clamp(u_wall_colour_matrix*colour+u_wall_colour_offset,0.,1.)*alpha,alpha);
}

vec3 portal_surface(vec2 uv, float lod, float brightness, vec3 team)
{
    team = portal_colour(team);
    ivec2 slot = ivec2(uv*4.0);
    int index = slot.x + slot.y*4;
    vec2 q = fract(uv*4.0);
    float t = u_kit_time;
    if (index == 10)
    {
        // Individual cuts alternate dark reflected colour and sharp glints.
        float key = (q.x-.5)/.43;
        float up = (.5-q.y)/.43;
        float glint = smoothstep(.76,.97,key);
        return team*(.27+.56*smoothstep(-.28,.87,key)+.29*max(up,0.0))
              + vec3(.86,.95,1.0)*(.05+.55*glint+.13*smoothstep(.85,1.0,up));
    }
    if (index >= 14)
    {
        float pulse = .89+.08*sin(4.6*t+q.y*4.0);
        return index == 15 ? mix(team,vec3(1.0),.28)*pulse*(.71+.51*v_shade)
                           : team*(1.06*pulse)+vec3(.045);
    }
    float glow = 0.0;
    float spiral = 0.0;
    float relief = 1.0;
    if (v_wall_layer == u_gateway_stone_layer-1)
    {
        vec2 p = (q-.5)*10.0;
        float edge = length(max(abs(p)-2.42,vec2(0.0)))-1.45;
        float inset = length(max(abs(p)-.664,vec2(0.0)))-1.061;
        glow = .24*exp(-abs(edge)*7.0) + .31*exp(-abs(inset)*10.0);
        if (index == 12)
        {
            // Two recessed spiral channels with an inner bevel and a stone lip.
            float r = length(p);
            float angle = atan(p.y,p.x+.00001);
            float a = 2.0*angle-8.3*r;
            float cut = .5+.5*cos(a);
            float centre = 1.0-smoothstep(.02,.32,r);
            float mask = 1.0-smoothstep(1.14,1.36,r);
            spiral = max(centre,smoothstep(.86,.99,cut)*mask);
            glow = .34*cut*cut*mask;
            relief = .65+.32*sin(a) + 1.16*smoothstep(.41,.65,cut)*(1.0-smoothstep(.69,.79,cut));
            slot = ivec2(2,0);
        }
        uv = (vec2(slot)+.08+.84*fract(p*.69+.5))*.25;
    }
    float layer = float(u_casino_layers.y + 24);
    vec3 base = textureLod(u_wall_albedo,vec3(uv,layer),lod).rgb;
    vec3 n = textureLod(u_wall_albedo,vec3(uv,layer+1.0),lod).rgb*2.0-1.0;
    vec4 orm = textureLod(u_wall_albedo,vec3(uv,layer+2.0),lod);
    vec3 lit = corridor_light(base,normalize(n),vec4(orm.rgb,0),brightness,v_wall_layer == u_gateway_stone_layer-1);
    vec3 stone = (lit*(.27+.67*clamp(v_shade,0.,1.))+base*.058)*relief;
    return stone+team*(glow+.024)+spiral*mix(team,vec3(1.0),.13)*.83;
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
    if (v_wall_layer == -1)
    {
        if (vWorldPos.z >= 6.5)
        {
            float age=vWorldPos.y;
            float fade=smoothstep(.0,.19,age)*(1.-smoothstep(.48,1.,age));
            vec2 p=v_uv*vec2(1.35,.85);
            float r2=dot(p,p);
            float plume=exp(-3.8*r2)*(.44+.65*mist_noise(2.*p+vec2(vWorldPos.x,3.*age)));
            vec3 light=vec3(.14,.77,.58)*plume+.48*vec3(.59,.97,.82)*exp(-31.*r2);
            fragColor=vec4(u_wall_colour_matrix*light*fade,.26*plume*fade);
        }
        else if (vWorldPos.z >= 5.5)
        {
            float age=vWorldPos.y;
            float whorl=mist_noise(v_uv*2.4+vec2(vWorldPos.x,age*3.));
            float density=exp(-3.7*dot(v_uv,v_uv))*smoothstep(.1,.9,whorl);
            float alpha=.42*density*smoothstep(.0,.14,age)*(1.-smoothstep(.41,1.,age));
            fragColor=vec4((u_wall_colour_matrix*vec3(.72,.81,.76)+u_wall_colour_offset)*alpha,alpha);
        }
        else if (vWorldPos.z >= 3.)
            fragColor = research_spark(v_uv,vWorldPos);
        else
            fragColor = portal_mist(v_uv,vWorldPos);
        return;
    }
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
        else if (v_wall_layer > u_model_hd_base)
        {
            if (!u_model_hd_available)
                discard;
            surface = texture(u_model_hd, vec3(v_wall_uv, float(v_wall_layer - u_model_hd_base - 1)));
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
        bool portal = (v_wall_layer == u_gateway_stone_layer || v_wall_layer == u_gateway_stone_layer-1)
            && (v_team_colour & 16) != 0;
        bool vault = v_wall_layer == u_heart_core_layer-1 && (v_team_colour & 16) != 0;
        bool hatchery = textureSize(u_wall_albedo,0).z >= u_casino_layers.y + 39
            && (v_wall_layer == u_room_floor_layers.z || v_wall_layer == u_room_floor_layers.z+1
                || (v_wall_layer == u_heart_core_layer-1 && (v_team_colour & 128)!=0));
        bool lair = textureSize(u_wall_albedo,0).z >= u_casino_layers.y + 48
            && (v_wall_layer == u_room_floor_layers.y
                || (v_wall_layer == u_heart_core_layer-1 && (v_team_colour & (128|32|16))==32));
        bool library = textureSize(u_wall_albedo,0).z >= u_casino_layers.y + 60
            && (v_team_colour & 128)!=0 && (v_wall_layer == u_work_room_floors.y || v_wall_layer == u_library_shelf);
        bool training = textureSize(u_wall_albedo,0).z >= u_casino_layers.y + 72
            && (v_team_colour & 128)!=0 && (v_wall_layer == u_work_room_floors.x || v_wall_layer == u_training_gear);
        bool prison = textureSize(u_wall_albedo,0).z >= u_casino_layers.y + 84
            && (v_team_colour & 128)!=0 && (v_wall_layer == u_extra_room_floors.x || v_wall_layer == u_prison_gear);
        bool chamber = textureSize(u_wall_albedo,0).z >= u_casino_layers.y + 96
            && (v_team_colour & 128)!=0 && any(equal(ivec2(v_wall_layer),u_chamber_layers));
        bool workshop = textureSize(u_wall_albedo,0).z >= u_casino_layers.y + 108
            && (v_team_colour & 128)!=0 && (v_wall_layer == u_work_room_floors.z || v_wall_layer == u_workshop_gear);
        bool scavenger = textureSize(u_wall_albedo,0).z >= u_casino_layers.y + 120
            && (v_team_colour & 128)!=0 && any(equal(ivec2(v_wall_layer),u_scavenger_layers));
        bool temple = textureSize(u_wall_albedo,0).z >= u_casino_layers.y + 132
            && (v_team_colour & 128)!=0 && any(equal(ivec2(v_wall_layer),u_temple_layers));
        bool graveyard = textureSize(u_wall_albedo,0).z >= u_casino_layers.y + 144
            && (v_team_colour & 128)!=0 && any(equal(ivec2(v_wall_layer),u_graveyard_layers));
        bool barracks = textureSize(u_wall_albedo,0).z >= u_casino_layers.y + 156
            && (v_team_colour & 128)!=0 && any(equal(ivec2(v_wall_layer),u_barracks_layers));
        bool bridge = textureSize(u_wall_albedo,0).z >= u_casino_layers.y + 177
            && (v_team_colour & 128)!=0 && any(equal(ivec2(v_wall_layer),u_bridge_layers));
        bool alchemy = textureSize(u_wall_albedo,0).z >= u_casino_layers.y + 201
            && (v_team_colour & 128)!=0 && any(equal(ivec2(v_wall_layer),u_alchemy_layers));
        bool arena = textureSize(u_wall_albedo,0).z >= u_casino_layers.y + 216
            && (v_team_colour & 128)!=0 && any(equal(ivec2(v_wall_layer),u_arena_layers));
        bool den = textureSize(u_wall_albedo,0).z >= u_casino_layers.y + 228
            && (v_team_colour & 128)!=0 && any(equal(ivec2(v_wall_layer),u_den_layers));
        bool spirit = textureSize(u_wall_albedo,0).z >= u_casino_layers.y + 240
            && (v_team_colour & 128)!=0 && any(equal(ivec2(v_wall_layer),u_spirit_layers));
        bool tavern = textureSize(u_wall_albedo,0).z >= u_casino_layers.y + 252
            && (v_team_colour & 128)!=0 && any(equal(ivec2(v_wall_layer),u_tavern_layers));
        bool casino = textureSize(u_wall_albedo,0).z >= u_casino_layers.y + 264
            && (v_team_colour & 128)!=0 && any(equal(ivec2(v_wall_layer),u_casino_kit_layers));
        int colourIndex = (casino || tavern || spirit || den || arena || alchemy || bridge || barracks || graveyard || temple || scavenger || workshop || portal || vault || hatchery || lair || library || training || prison || chamber) ? (v_team_colour & 15) : v_team_colour;
        vec3 team = u_team_colours[clamp(colourIndex - 1, 0, 8)];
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
        else if (corridor_pbr() && any(equal(ivec2(v_wall_layer), u_standard_floor_layers)))
            albedo = vec3(0.0); // The channel layout and shading are resolved below.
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
        // Derive the footprint before the UV seams at edge and corner joins.
        float footprint = max(length(dFdx(v_wall_uv)), length(dFdy(v_wall_uv)));
        if (corridor_pbr())
        {
            float lod = clamp(log2(max(1.0, footprint * 512.0)), 0.0, 3.0);
            if (any(equal(ivec2(v_wall_layer),u_standard_floor_layers)))
            {
                vec2 uv = v_wall_uv;
                mat2 basis;
                int tile = corridor_tile(uv,basis);
                colour = corridor_surface(tile,uv,basis,brightness,vec3(1.0),lod);
                if ((v_team_colour & 16) != 0)
                    colour = corridor_seal(colour,v_wall_uv,u_team_colours[clamp((v_team_colour&15)-1,0,8)],brightness,footprint);
            }
            else if (v_wall_layer == u_wall_panel_layers.x || any(equal(ivec2(v_wall_layer),u_corridor_mesh)))
            {
                vec3 tint = vec3(1.0);
                if (v_wall_layer == u_wall_panel_layers.x && v_team_colour != 0)
                {
                    float z = (vWorldPos.z - 256.0)/1024.0;
                    float band = smoothstep(.74,.752,z)*(1.0-smoothstep(.804,.818,z));
                    tint = mix(tint,team*1.28,band*.74);
                }
                colour = corridor_surface(5,v_wall_uv,mat2(1.0),brightness,tint,lod);
            }
            else if (v_wall_layer == u_standard_wall_layers.z)
            {
                vec2 uv = (v_wall_uv - 0.5)/0.24 + 0.5;
                if (all(greaterThanEqual(uv,vec2(.03))) && all(lessThanEqual(uv,vec2(.97))))
                    colour = corridor_surface(6,uv,mat2(1.0),brightness,v_team_colour != 0 ? team : vec3(1.0),min(4.0,lod+2.0));
            }
        }
        if (v_wall_layer == u_lava_layer)
            colour += albedo * lava_heat;
        if (v_wall_layer == u_foundry_cutouts.y)
            colour += 0.65 * albedo;
        if (casino)
            colour = casino_surface(v_wall_uv,clamp(log2(max(1.,footprint*512.)),0.,3.),team,brightness);
        else if (tavern)
            colour = tavern_surface(v_wall_uv,clamp(log2(max(1.,footprint*512.)),0.,3.),team,brightness);
        else if (spirit)
            colour = spirit_surface(v_wall_uv,clamp(log2(max(1.,footprint*512.)),0.,3.),team,brightness);
        else if (den)
            colour = den_surface(v_wall_uv,clamp(log2(max(1.,footprint*512.)),0.,3.),team,brightness);
        else if (arena)
            colour = arena_surface(v_wall_uv,clamp(log2(max(1.,footprint*512.)),0.,3.),team,brightness);
        else if (alchemy)
            colour = alchemy_surface(v_wall_uv,clamp(log2(max(1.,footprint*512.)),0.,3.),team,brightness);
        else if (bridge)
            colour = bridge_surface(v_wall_uv,clamp(log2(max(1.,footprint*512.)),0.,3.),team,brightness);
        else if (barracks && (v_team_colour & 64)!=0 && textureSize(u_wall_albedo,0).z >= u_casino_layers.y + 189)
            colour = guardpost_surface(v_wall_uv,clamp(log2(max(1.,footprint*512.)),0.,3.),team,brightness);
        else if (barracks)
            colour = barracks_surface(v_wall_uv,clamp(log2(max(1.,footprint*512.)),0.,3.),team,brightness);
        else if (graveyard)
            colour = graveyard_surface(v_wall_uv,clamp(log2(max(1.,footprint*512.)),0.,3.),team,brightness);
        else if (temple)
            colour = temple_surface(v_wall_uv,clamp(log2(max(1.,footprint*512.)),0.,3.),team,brightness);
        else if (scavenger)
            colour = scavenger_surface(v_wall_uv,clamp(log2(max(1.,footprint*512.)),0.,3.),team,brightness);
        else if (workshop)
            colour = workshop_surface(v_wall_uv,clamp(log2(max(1.,footprint*512.)),0.,3.),team,brightness);
        else if (chamber)
            colour = chamber_surface(v_wall_uv,clamp(log2(max(1.,footprint*512.)),0.,3.),team,brightness);
        else if (prison)
            colour = prison_surface(v_wall_uv,clamp(log2(max(1.,footprint*512.)),0.,3.),team,brightness);
        else if (training)
            colour = training_surface(v_wall_uv,clamp(log2(max(1.,footprint*512.)),0.,3.),team,brightness);
        else if (library)
            colour = library_surface(v_wall_uv,clamp(log2(max(1.,footprint*512.)),0.,3.),team,brightness);
        else if (lair)
            colour = lair_surface(v_wall_uv,clamp(log2(max(1.,footprint*512.)),0.,3.),team,brightness);
        else if (hatchery)
            colour = hatchery_surface(v_wall_uv,clamp(log2(max(1.,footprint*512.)),0.,3.),team,brightness);
        else if (textureSize(u_wall_albedo,0).z >= u_casino_layers.y + 24
            && v_wall_layer >= u_heart_core_layer - 2 && v_wall_layer <= u_heart_core_layer)
        {
            float lod = clamp(log2(max(1.0, footprint * 512.0)), 0.0, 3.0);
            if (vault && textureSize(u_wall_albedo,0).z >= u_casino_layers.y + 33)
                colour = vault_surface(v_wall_uv,lod,team,brightness);
            else
                colour = heart_surface(v_wall_uv,lod,team,brightness);
        }
        else if (v_wall_layer == u_heart_core_layer)
        {
            // The supplied core's emissive map follows the heartbeat.
            float emission = texture(u_wall_albedo, vec3(v_wall_uv, float(v_wall_layer - 1))).a;
            vec3 glow = v_team_colour != 0 ? mix(team, vec3(1.0), 0.12) : vec3(1.0, 0.67, 0.30);
            if (v_team_colour != 0)
                emission = min(emission * 2.0, 1.0);
            colour += glow * emission * (0.25 + 0.75 * clamp(v_shade, 0.0, 1.0));
        }
        else if (portal && textureSize(u_wall_albedo,0).z >= u_casino_layers.y + 27)
        {
            float lod = clamp(log2(max(1.0,footprint*512.0)),0.0,3.0);
            colour = portal_surface(v_wall_uv,lod,brightness,team);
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
