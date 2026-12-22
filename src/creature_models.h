/******************************************************************************/
/** @file creature_models.h
 *     Optional skinned 3D models that replace creature sprites.
 * @par Purpose:
 *     Loads fxdata/models/<creature>.knm, picks the clip matching the
 *     creature's current sprite animation and poses the mesh.
 * @par Comment:
 *     A creature without a model file, or a renderer without model
 *     textures, keeps drawing its sprites.
 */
/******************************************************************************/
#ifndef DK_CREATURE_MODELS_H
#define DK_CREATURE_MODELS_H

#include "globals.h"
#include "bflib_basics.h"

#ifdef __cplusplus
extern "C" {
#endif

enum { CreatureMeshMaxVertices = 65535, CreatureMeshMaxFaces = 131072, CreatureMeshMaxBones = 256, CreatureMeshMaxClips = 32 };

struct CreatureMeshClip {
    char name[16];
    unsigned short frames;
    unsigned char fps;
    TbBool loop;
    const float *poses; // frames * bones * 12 floats, row-major 3x4 skinning matrices in map units
    const unsigned char *vertex_frames; // frames * vertices * (int16 x, y, z), little endian
};

struct CreatureMesh {
    unsigned int vertices, faces, bones, clips;
    char texture[32];
    const unsigned char *vertex_data; // MeshVertexBytes each: int16 x,y,z rest position, uint16 u,v
    const unsigned char *skin_data;   // 4 bone indices then 4 weights (sum 255) per vertex
    const unsigned char *face_data;   // 3 uint16 vertex indices per face
    struct CreatureMeshClip clip[CreatureMeshMaxClips];
    unsigned int height; // map units, zero for legacy models
    float unit; // map units per stored coordinate
    unsigned int lod_count; // additional levels, sharing the clip data
    const struct CreatureMesh *lods;
    const void *cloth;
};

struct CreatureMeshBindTransform {
    float scale;
    float translation[3];
};

struct Thing;

/** The model for a creature kind, loaded on first use, or NULL when it has none. */
const struct CreatureMesh *creature_mesh_for_model(ThingModel crmodel);
/** Preserve a requested graphics slot when several slots share a sprite. */
void creature_mesh_note_slot(const struct Thing *thing, int slot);
/** Clip that matches the creature's current sprite animation, or -1. */
int creature_mesh_clip_for_thing(const struct CreatureMesh *mesh, const struct Thing *thing, float *progress);
/** Use the authored sleep clip, or a quiet pose when the model has no sleep clip. */
int creature_mesh_sleep_clip(const struct CreatureMesh *mesh);
/** Pose all vertices for a clip at progress 0..1 into map-space offsets (x, y, z). */
/** A model that is not a creature (e.g. the Keeper's hand), loaded from fxdata/models/<name>.knm once. */
const struct CreatureMesh *creature_mesh_named(const char *name);
/** Clip index by name (case insensitive), or -1. */
int creature_mesh_find_clip(const struct CreatureMesh *mesh, const char *name);
/** Looping progress 0..1 from wall-clock time at the clip's own frame rate. */
float creature_mesh_time_progress(const struct CreatureMesh *mesh, int clip, unsigned int seed);
void creature_mesh_pose(const struct CreatureMesh *mesh, int clip, float progress, float (*out)[3]);
/** Apply a model-space scale and translation before skeletal animation. */
void creature_mesh_pose_with_bind_transform(const struct CreatureMesh *mesh, int clip, float progress,
    const struct CreatureMeshBindTransform *transform, float (*out)[3]);
void creature_meshes_reset(void);

#ifdef __cplusplus
}
#endif
#endif
