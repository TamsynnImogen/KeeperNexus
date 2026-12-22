// Exercise the real C pose code with meshes returned by the Rust loader.
// See docs/creature-models.md for the standalone build command.
#include "creature_models.h"
#include "kfx/rust_bridge.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static void check_level(const struct CreatureMesh *base, const struct CreatureMesh *mesh)
{
    assert(mesh->vertices > 0 && mesh->vertices <= CreatureMeshMaxVertices);
    assert(mesh->faces > 0 && mesh->faces <= CreatureMeshMaxFaces);
    assert(mesh->unit == (base->height ? 0.0625f : 1.f));
    assert(mesh->clips == base->clips && mesh->clips > 0);
    assert(mesh->clip[0].poses == base->clip[0].poses);
    float (*xyz)[3] = malloc(mesh->vertices * sizeof(*xyz));
    assert(xyz);
    for (unsigned int i = 0; i < mesh->clips; ++i)
    {
        creature_mesh_pose(mesh, i, .375f, xyz);
        for (unsigned int j = 0; j < mesh->vertices; ++j)
            for (int k = 0; k < 3; ++k)
                assert(isfinite(xyz[j][k]));
    }
    if (mesh->cloth)
    {
        kfx_cloth_reset();
        kfx_cloth_step(mesh->cloth, xyz, 1, 1, 0, 0, 0, 0, 2);
        float (*initial)[3] = malloc(mesh->vertices * sizeof(*initial));
        assert(initial);
        creature_mesh_pose(mesh, mesh->clips - 1, .375f, initial);
        kfx_cloth_step(mesh->cloth, xyz, 1, 1, 17000000, 10, 0, 0, 2);
        unsigned int moved = 0;
        for (unsigned int j = 0; j < mesh->vertices; ++j)
        {
            assert(isfinite(xyz[j][0]) && isfinite(xyz[j][1]) && isfinite(xyz[j][2]));
            if (xyz[j][0] != initial[j][0] || xyz[j][2] != initial[j][2])
                ++moved;
        }
        assert(moved && moved < mesh->vertices);
        free(initial);
        kfx_cloth_reset();
    }
    free(xyz);
}

int main(int argc, char **argv)
{
    assert(argc > 1);
    int levels = 0;
    for (int i = 1; i < argc; ++i)
    {
        FILE *file = fopen(argv[i], "rb");
        assert(file);
        fseek(file, 0, SEEK_END);
        long bytes = ftell(file);
        assert(bytes > 0);
        rewind(file);
        unsigned char *data = malloc(bytes);
        assert(data && fread(data, 1, bytes, file) == (size_t)bytes);
        fclose(file);
        const struct CreatureMesh *mesh = kfx_knm_parse(data, bytes);
        if (!mesh)
            fprintf(stderr, "Rejected %s\n", argv[i]);
        assert(mesh && mesh->lod_count <= 2);
        check_level(mesh, mesh);
        for (unsigned int j = 0; j < mesh->lod_count; ++j)
            check_level(mesh, &mesh->lods[j]);
        levels += 1 + mesh->lod_count;
        kfx_knm_free(mesh);
        free(data);
    }
    printf("Posed %d models across %d levels\n", argc - 1, levels);
    return 0;
}
