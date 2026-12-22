/******************************************************************************/
/** @file creature_models.c
 *     Optional skinned 3D models that replace creature sprites.
 * @par Purpose:
 *     Loads fxdata/models/<creature>.knm files written by
 *     tools/export_creature_model.py and poses them for the renderer.
 * @par Comment:
 *     File layout, little endian:
 *       "KNCRMD01", u16 vertices, u16 faces, u16 bones, u16 clips, char texture[32]
 *       vertices * (int16 x, y, z, uint16 u, v)   rest pose in map units, facing north
 *       vertices * (u8 bone[4], u8 weight[4])     weights sum to 255
 *       faces * (u16 a, b, c)
 *       clips * (char name[16], u16 frames, u8 fps, u8 flags)   flags bit 0 = looping
 *       per clip, frames * bones * 12 float32    row-major 3x4 skinning matrices
 *     KNCRMD03 adds shared-animation LODs and cloth. See docs/creature-models.md.
 *     KNCRMD02 omits the bone weights and stores frames * vertices map-space triplets.
 */
/******************************************************************************/
#include "pre_inc.h"
#include "creature_models.h"

#include <ctype.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

#include "bflib_datetm.h"
#include "bflib_fileio.h"
#include "config.h"
#include "config_creature.h"
#include "config_mods.h"
#include "creature_graphics.h"
#include "game_legacy.h"
#include "creature_states.h"
#include "creature_control.h"
#include "creature_states_mood.h"
#include "creature_states_tortr.h"
#include "thing_corpses.h"
#include "thing_data.h"
#include "kfx/rust_bridge.h"
#include "post_inc.h"

enum { VertexBytes = 10, SkinBytes = 8, FrameVertexBytes = 6 };

struct LoadedCreatureMesh {
    TbBool checked;
    unsigned char *data;
    const struct CreatureMesh *mesh;
};

static struct LoadedCreatureMesh loaded_meshes[CREATURE_TYPES_MAX];

static const char *find_creature_model_path(const char *filename)
{
    static char selected[1024];
    snprintf(selected, sizeof(selected), "%s", get_game_file_path(FGrp_FxData, filename));
    const struct ModConfigItem *mod;
    for (int i = 0; (mod = get_loaded_mod_at(i)) != NULL; ++i)
    {
        if (!mod->state.fx_data)
            continue;
        char directory[128];
        snprintf(directory, sizeof(directory), MODS_DIR_NAME "/%s", mod->name);
        const char *path = get_mod_file_path(directory, FGrp_FxData, filename);
        if (LbFileExists(path))
            snprintf(selected, sizeof(selected), "%s", path);
    }
    return selected;
}

static unsigned short read_word(const unsigned char *bytes)
{
    return bytes[0] | (bytes[1] << 8);
}

static TbBool load_mesh(struct LoadedCreatureMesh *loaded, const char *path)
{
    TbFileHandle file = LbFileOpen(path, Lb_FILE_MODE_READ_ONLY);
    if (file == NULL)
        return false;
    const long length = LbFileLengthHandle(file);
    if (length > 0 && length <= INT_MAX)
    {
        loaded->data = malloc(length);
        if (loaded->data != NULL && LbFileRead(file, loaded->data, length) == length)
            loaded->mesh = kfx_knm_parse(loaded->data, length);
    }
    LbFileClose(file);
    if (loaded->mesh != NULL)
        return true;
    WARNLOG("Invalid model, keeping sprites: %s", path);
    free(loaded->data);
    loaded->data = NULL;
    return false;
}

const struct CreatureMesh *creature_mesh_for_model(ThingModel crmodel)
{
    if (crmodel <= 0 || crmodel >= CREATURE_TYPES_MAX || crmodel >= game.conf.crtr_conf.model_count)
        return NULL;
    struct LoadedCreatureMesh *loaded = &loaded_meshes[crmodel];
    if (loaded->checked)
        return loaded->mesh;
    loaded->checked = true;
    char name[64];
    snprintf(name, sizeof(name), "models/%s.knm", creature_code_name(crmodel));
    for (char *c = name; *c != '\0'; ++c)
        *c = (char)tolower((unsigned char)*c);
    const char *path = find_creature_model_path(name);
    if (!load_mesh(loaded, path))
        return NULL;
    SYNCLOG("Loaded creature model %s with %u triangles, %u bones and %u clips", name,
        loaded->mesh->faces, loaded->mesh->bones, loaded->mesh->clips);
    return loaded->mesh;
}

const struct CreatureMesh *creature_mesh_named(const char *name)
{
    static struct { char name[32]; struct LoadedCreatureMesh mesh; } named[16];
    for (unsigned int i = 0; i < sizeof(named)/sizeof(named[0]); ++i)
    {
        if (named[i].mesh.checked && strcmp(named[i].name, name) == 0)
            return named[i].mesh.mesh;
        if (named[i].mesh.checked)
            continue;
        struct LoadedCreatureMesh *loaded = &named[i].mesh;
        snprintf(named[i].name, sizeof(named[i].name), "%s", name);
        loaded->checked = true;
        char file[64];
        snprintf(file, sizeof(file), "models/%s.knm", name);
        const char *path = prepare_file_path(FGrp_FxData, file);
        if (!load_mesh(loaded, path))
            return NULL;
        SYNCLOG("Loaded model %s with %u triangles and %u clips", file, loaded->mesh->faces, loaded->mesh->clips);
        return loaded->mesh;
    }
    return NULL;
}

// Rendering-only hints. Keep them out of saves and multiplayer checksums.
static struct RequestedSlot {
    GameTurn creation_turn;
    ThingModel model;
    int slot;
} requested_slots[THINGS_COUNT];

void creature_mesh_note_slot(const struct Thing *thing, int slot)
{
    if (thing->index > 0 && thing->index < THINGS_COUNT)
        requested_slots[thing->index] = (struct RequestedSlot){thing->creation_turn, thing->model, slot};
}

void creature_meshes_reset(void)
{
    kfx_cloth_reset();
    memset(requested_slots, 0, sizeof(requested_slots));
    for (int i = 0; i < CREATURE_TYPES_MAX; ++i)
    {
        struct LoadedCreatureMesh *loaded = &loaded_meshes[i];
        kfx_knm_free(loaded->mesh);
        free(loaded->data);
        memset(loaded, 0, sizeof(*loaded));
    }
}

/** Clip names tried for each sprite slot, best first. */
static const char *const slot_clips[][4] = {
    [CGI_Stand] = {"Stand", "Idle"},
    [CGI_Ambulate] = {"Ambulate", "Walk"},
    [CGI_Drag] = {"Drag", "Walk"},
    [CGI_Attack] = {"Melee", "Attack"},
    [CGI_Dig] = {"Dig", "Attack"},
    [CGI_Smoke] = {"Smoke", "Relax", "Idle"},
    [CGI_Relax] = {"Relax", "Idle"},
    [CGI_PrettyDance] = {"PrettyDance", "Dig", "Attack"},
    [CGI_GotHit] = {"GotHit", "Hit"},
    [CGI_PowerGrab] = {"PowerGrab", "Grab", "Hit"},
    [CGI_GotSlapped] = {"GotSlapped", "Hit"},
    [CGI_Celebrate] = {"Celebrate"},
    [CGI_Sleep] = {"Sleep", "Idle"},
    [CGI_EatChicken] = {"EatChicken", "Eat", "Attack"},
    [CGI_Torture] = {"Torture", "Hit"},
    [CGI_Scream] = {"Scream", "Hit"},
    [CGI_DropDead] = {"DropDead", "Die"},
    [CGI_DeadSplat] = {"Corpse", "Die"},
    [CGI_Roar] = {"Roar", "Celebrate"},
    [CGI_Piss] = {"Piss", "Idle"},
    [CGI_CastSpell] = {"CastSpell", "Attack"},
    [CGI_RangedAttack] = {"RangedAttack", "Attack"},
    [CGI_Custom] = {"Custom", "Attack"},
};

/** Slots that share a sprite resolve to the first one listed here. */
static const unsigned char slot_order[] = {
    CGI_Ambulate, CGI_Stand, CGI_Attack, CGI_GotHit, CGI_DropDead, CGI_Celebrate, CGI_Dig, CGI_Drag,
    CGI_PrettyDance, CGI_RangedAttack, CGI_CastSpell, CGI_GotSlapped, CGI_PowerGrab, CGI_Sleep,
    CGI_EatChicken, CGI_Relax, CGI_Smoke, CGI_Scream, CGI_Torture, CGI_Roar, CGI_Piss, CGI_Custom, CGI_DeadSplat,
};

int creature_mesh_find_clip(const struct CreatureMesh *mesh, const char *name)
{
    for (unsigned int c = 0; c < mesh->clips; ++c)
        if (strcasecmp(mesh->clip[c].name, name) == 0)
            return c;
    return -1;
}

int creature_mesh_sleep_clip(const struct CreatureMesh *mesh)
{
    const int clip = creature_mesh_find_clip(mesh, "Sleep");
    if (clip >= 0)
        return clip;
    const int idle = creature_mesh_find_clip(mesh, "Idle");
    return idle >= 0 ? idle : creature_mesh_find_clip(mesh, "Stand");
}

/** Corpses follow their own state rather than their sprite: bleeding out, falling, then lying still. */
static int corpse_clip(const struct CreatureMesh *mesh, const struct Thing *thing, float *progress)
{
    static TbClockMSec fall_start[THINGS_COUNT];
    static GameTurn fall_owner[THINGS_COUNT];
    const ThingIndex index = thing->index;
    if (thing->active_state == DCrSt_Dying)
    {
        fall_owner[index] = 0;
        const int clip = creature_mesh_find_clip(mesh, "Dying");
        if (clip >= 0)
            *progress = creature_mesh_time_progress(mesh, clip, index);
        return clip;
    }
    const int die = creature_mesh_find_clip(mesh, "Die");
    const TbBool falling = thing->anim_sprite == get_creature_anim((struct Thing *)thing, CGI_DropDead);
    if (die >= 0 && falling)
    {
        // Play the authored fall at its own pace from the moment this body starts falling.
        const GameTurn tag = thing->creation_turn + 1;
        const float sprite_done = thing->max_frames > 0 ? (thing->anim_time / 256.f) / thing->max_frames : 1.f;
        if (fall_owner[index] != tag)
        {
            fall_owner[index] = tag;
            const struct CreatureMeshClip *c = &mesh->clip[die];
            const TbClockMSec length = c->frames * 1000u / max(c->fps, 1);
            // A body seen for the first time after its fall finished (e.g. after loading) starts at rest.
            fall_start[index] = LbTimerClock() - (sprite_done >= 0.99f ? length : 0);
        }
        const struct CreatureMeshClip *c = &mesh->clip[die];
        const float length = c->frames * 1000.f / max(c->fps, 1);
        *progress = min((LbTimerClock() - fall_start[index]) / length, 1.f);
        return die;
    }
    int clip = creature_mesh_find_clip(mesh, "Corpse");
    if (clip < 0)
        clip = die;
    *progress = 1.f;
    return clip;
}

/** Many sprite slots share one sprite (an Imp sleeps with its standing sprite), so pick the
 *  clip for what the creature is doing when its sprite alone is ambiguous. */
static const char *state_clip(const struct Thing *thing, int slot)
{
    const TbBool moving = slot == CGI_Ambulate || slot == CGI_Drag;
    if (moving)
        return creature_is_dragging_something((struct Thing *)thing) ? "Drag" : NULL;
    if (creature_is_being_tortured_including_kinky((struct Thing *)thing))
    {
        // On a device the model lies in the device's own frame; see torture_device_for().
        const struct CreatureControl *cctrl = creature_control_get_from_thing(thing);
        const TbBool painful = creature_is_being_tortured((struct Thing *)thing);
        if (!creature_control_invalid(cctrl) && cctrl->tortured.visual_state == CTVS_TortureInDevice)
            return painful ? "TortureDevice" : "KinkyDevice";
        if (painful)
            return "Torture";
    }
    switch (get_creature_state_besides_interruptions(thing))
    {
    case CrSt_CreatureEat: return "Eat";
    case CrSt_Manufacturing: return slot == CGI_Attack ? "Manufacture" : NULL;
    case CrSt_ImpDigsDirt: case CrSt_ImpMinesGold: case CrSt_ImpReinforces: return "Dig";
    case CrSt_ImpImprovesDungeon: case CrSt_ImpConvertsDungeon: return "PrettyDance";
    case CrSt_ImpToking: return slot == CGI_Smoke ? "Smoke" : "Relax";
    case CrSt_CreatureInPrison: return slot == CGI_Stand || slot == CGI_Scream ? "Scream" : NULL;
    case CrSt_CreatureRoar: return "Roar";
    default: return NULL;
    }
}

int creature_mesh_clip_for_thing(const struct CreatureMesh *mesh, const struct Thing *thing, float *progress)
{
    if (thing->class_id == TCls_DeadCreature)
        return corpse_clip(mesh, thing, progress);
    // The sleep sprite can share another slot, or can still be in transition.
    // Resolve sleep from the creature state before attempting any sprite match.
    if (thing->active_state == CrSt_CreatureSleep)
    {
        const int sleep = creature_mesh_sleep_clip(mesh);
        *progress = sleep >= 0 && strcasecmp(mesh->clip[sleep].name, "Sleep") == 0 && mesh->clip[sleep].loop
            ? creature_mesh_time_progress(mesh, sleep, thing->index) : 0.f;
        return sleep;
    }
    int clip = -1, matched = -1;
    const struct RequestedSlot *hint = &requested_slots[thing->index];
    const int preferred = hint->model == thing->model && hint->creation_turn == thing->creation_turn
        ? hint->slot : -1;
    // Try the precise action first, then use the old priority for restored games.
    for (size_t i = 0; i <= sizeof(slot_order) && clip < 0; ++i)
    {
        const int slot = i == 0 ? preferred : slot_order[i - 1];
        if (slot < 0 || slot >= CREATURE_GRAPHICS_INSTANCES || !slot_clips[slot][0])
            continue;
        matched = slot;
        if (get_creature_anim((struct Thing *)thing, slot) != thing->anim_sprite)
            continue;
        for (int n = 0; n < 4 && slot_clips[slot][n] != NULL && clip < 0; ++n)
            clip = creature_mesh_find_clip(mesh, slot_clips[slot][n]);
        if (clip < 0)
            return -1; // A recognised action the model has no clip for: keep the sprite
    }
    if (clip < 0)
        return -1;
    const char *action = state_clip(thing, matched);
    if (!action && matched == CGI_Stand && anger_is_creature_angry(thing))
        action = "Angry";
    if (!action && matched == CGI_Ambulate)
    {
        const struct CreatureControl *ctrl = creature_control_get_from_thing(thing);
        const int speed = creature_stats_get_from_thing(thing)->base_speed;
        if (!creature_control_invalid(ctrl) && speed > 0 && ctrl->distance_to_destination > speed * 5 / 4)
        {
            const int run = creature_mesh_find_clip(mesh, "Run");
            if (run >= 0)
                clip = run;
        }
    }
    if (action != NULL)
    {
        int acted = creature_mesh_find_clip(mesh, action);
        if (acted < 0 && strcmp(action, "TortureDevice") == 0)
            acted = creature_mesh_find_clip(mesh, "Torture");
        if (acted >= 0)
        {
            clip = acted;
            if (strcmp(action, "Manufacture") != 0)
            {
                *progress = creature_mesh_time_progress(mesh, clip, thing->index);
                return clip;
            }
            // A hammer swing follows the workshop sprite phase.
        }
    }
    // A body laid out from the start (no fall) holds the last frame of the fall.
    if (matched == CGI_DeadSplat && strcasecmp(mesh->clip[clip].name, "Die") == 0)
    {
        *progress = 1.f;
        return clip;
    }
    // Looping clips other than walking keep their own pace; sprite cycles are often
    // a single frame (standing) or much shorter than the authored clip.
    if (mesh->clip[clip].loop && matched != CGI_Ambulate && matched != CGI_Drag)
    {
        *progress = creature_mesh_time_progress(mesh, clip, thing->index);
        return clip;
    }
    const int frames = max(thing->max_frames, 1);
    float t = (thing->anim_time / 256.f) / frames;
    if (t < 0.f)
        t = 0.f;
    if (t > 1.f)
        t = 1.f;
    // The archer's ranged take releases at its midpoint. Align it to the
    // instance action turn even for haste, possession and homing projectiles.
    if (matched == CGI_RangedAttack && strcasecmp(mesh->clip[clip].name, "RangedAttack") == 0
        && strcasecmp(creature_code_name(thing->model), "ARCHER") == 0)
    {
        const struct CreatureControl *ctrl = creature_control_get_from_thing(thing);
        if (!creature_control_invalid(ctrl) && ctrl->instance_id && ctrl->inst_action_turns > 0
            && ctrl->inst_action_turns < ctrl->inst_total_turns)
        {
            const float fire = ctrl->inst_action_turns;
            const float turn = min(ctrl->inst_turn, ctrl->inst_total_turns);
            t = turn <= fire ? .5f * turn / fire : .5f + .5f * (turn - fire) / (ctrl->inst_total_turns - fire);
        }
    }
    *progress = t;
    return clip;
}

float creature_mesh_time_progress(const struct CreatureMesh *mesh, int clip, unsigned int seed)
{
    const struct CreatureMeshClip *c = &mesh->clip[clip];
    const unsigned int period = max(1, c->frames * 1000 / max(c->fps, 1));
    return ((LbTimerClock() + seed * 977u) % period) / (float)period;
}

void creature_mesh_pose_with_bind_transform(const struct CreatureMesh *mesh, int clip_index, float progress,
    const struct CreatureMeshBindTransform *transform, float (*out)[3])
{
    const struct CreatureMeshClip *clip = &mesh->clip[clip_index];
    float position;
    int a, b;
    if (clip->loop)
    {
        position = progress * clip->frames;
        a = (int)position % clip->frames;
        b = (a + 1) % clip->frames;
    }
    else
    {
        position = progress * (clip->frames - 1);
        a = min((int)position, clip->frames - 1);
        b = min(a + 1, clip->frames - 1);
    }
    const float blend = position - (int)position;
    if (clip->vertex_frames != NULL)
    {
        const size_t stride = mesh->vertices * FrameVertexBytes;
        const unsigned char *first = clip->vertex_frames + a * stride;
        const unsigned char *second = clip->vertex_frames + b * stride;
        for (unsigned int v = 0; v < mesh->vertices; ++v)
        for (int axis = 0; axis < 3; ++axis)
        {
            const size_t offset = v * FrameVertexBytes + 2 * axis;
            const float start = (int16_t)read_word(first + offset), finish = (int16_t)read_word(second + offset);
            const float value = start + (finish - start) * blend;
            out[v][axis] = transform == NULL ? value : value * transform->scale + transform->translation[axis];
        }
        return;
    }
    static float matrix[CreatureMeshMaxBones][12];
    const float *pa = clip->poses + (size_t)a * mesh->bones * 12, *pb = clip->poses + (size_t)b * mesh->bones * 12;
    for (unsigned int i = 0; i < mesh->bones * 12; ++i)
        matrix[i / 12][i % 12] = pa[i] + (pb[i] - pa[i]) * blend;
    if (transform != NULL)
    {
        // Compose with the interpolated skinning matrices once per bone.
        for (unsigned int bone = 0; bone < mesh->bones; ++bone)
            for (int row = 0; row < 3; ++row)
            {
                float *m = &matrix[bone][row * 4];
                m[3] += m[0] * transform->translation[0] + m[1] * transform->translation[1] + m[2] * transform->translation[2];
                m[0] *= transform->scale;
                m[1] *= transform->scale;
                m[2] *= transform->scale;
            }
    }
    for (unsigned int v = 0; v < mesh->vertices; ++v)
    {
        const unsigned char *vertex = mesh->vertex_data + v * VertexBytes;
        const unsigned char *skin = mesh->skin_data + v * SkinBytes;
        const float x = mesh->unit * (short)read_word(vertex);
        const float y = mesh->unit * (short)read_word(vertex + 2);
        const float z = mesh->unit * (short)read_word(vertex + 4);
        float px = 0.f, py = 0.f, pz = 0.f;
        for (int k = 0; k < 4; ++k)
        {
            if (skin[4 + k] == 0)
                continue;
            const float w = skin[4 + k] / 255.f, *m = matrix[skin[k]];
            px += w * (m[0] * x + m[1] * y + m[2] * z + m[3]);
            py += w * (m[4] * x + m[5] * y + m[6] * z + m[7]);
            pz += w * (m[8] * x + m[9] * y + m[10] * z + m[11]);
        }
        out[v][0] = px;
        out[v][1] = py;
        out[v][2] = pz;
    }
}

void creature_mesh_pose(const struct CreatureMesh *mesh, int clip_index, float progress, float (*out)[3])
{
    creature_mesh_pose_with_bind_transform(mesh, clip_index, progress, NULL, out);
}
