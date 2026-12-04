/******************************************************************************/
/** Permafrost and Brimstone terrain from War for the Overworld. */
#include "pre_inc.h"
#include "terrain_wfto.h"

#include <string.h>
#include "globals.h"
#include "config_magic.h"
#include "config_terrain.h"
#include "game_legacy.h"
#include "map_blocks.h"
#include "map_data.h"
#include "slab_data.h"
#include "thing_effects.h"
#include "post_inc.h"

enum { SlabLimit = 256 * 256 };

TbBool slab_kind_is_permafrost(SlabKind kind)
{
    return kind == SlbT_PERMAFROST;
}

TbBool slab_kind_is_brimstone(SlabKind kind)
{
    return kind == SlbT_BRIMSTONE;
}

static TbBool slab_valid(MapSlabCoord slb_x, MapSlabCoord slb_y)
{
    return slb_x >= 0 && slb_y >= 0 && slb_x < game.map_tiles_x && slb_y < game.map_tiles_y;
}

TbBool thaw_permafrost_slab(MapSlabCoord slb_x, MapSlabCoord slb_y)
{
    if (!slab_valid(slb_x, slb_y) || !slab_kind_is_permafrost(get_slabmap_block(slb_x, slb_y)->kind))
        return false;
    place_slab_type_on_map(SlbT_EARTH, slab_subtile_center(slb_x), slab_subtile_center(slb_y), game.neutral_player_num, 0);
    do_slab_efficiency_alteration(slb_x, slb_y);
    return true;
}

void thaw_permafrost_around_slab(MapSlabCoord slb_x, MapSlabCoord slb_y)
{
    for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++)
            if (dx != 0 || dy != 0)
                thaw_permafrost_slab(slb_x + dx, slb_y + dy);
}

static void blast_slab(MapSlabCoord slb_x, MapSlabCoord slb_y, PlayerNumber plyr_idx)
{
    dig_out_block(slab_subtile_center(slb_x), slab_subtile_center(slb_y), plyr_idx);
    if (subtile_revealed(slab_subtile_center(slb_x), slab_subtile_center(slb_y), plyr_idx))
        set_slab_explored(plyr_idx, slb_x, slb_y);
    clear_slab_dig(slb_x, slb_y, plyr_idx);
}

int detonate_brimstone_slab(MapSlabCoord slb_x, MapSlabCoord slb_y, PlayerNumber plyr_idx)
{
    if (!slab_valid(slb_x, slb_y) || !slab_kind_is_brimstone(get_slabmap_block(slb_x, slb_y)->kind))
        return 0;
    static unsigned char queued[SlabLimit];
    static SlabCodedCoords queue[SlabLimit];
    memset(queued, 0, sizeof(queued));
    int head = 0, tail = 0, count = 0;
    queue[tail++] = get_slab_number(slb_x, slb_y);
    queued[get_slab_number(slb_x, slb_y)] = 1;
    // Each ignited slab destroys the soft ground around it and passes the
    // fire to the Brimstone it touches, so a whole seam goes up together.
    while (head < tail)
    {
        const SlabCodedCoords slb_num = queue[head++];
        const MapSlabCoord x = slb_num_decode_x(slb_num), y = slb_num_decode_y(slb_num);
        for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++)
        {
            const MapSlabCoord nx = x + dx, ny = y + dy;
            if (!slab_valid(nx, ny))
                continue;
            const SlabKind kind = get_slabmap_block(nx, ny)->kind;
            const SlabCodedCoords next = get_slab_number(nx, ny);
            if (slab_kind_is_brimstone(kind))
            {
                if (!queued[next] && tail < SlabLimit)
                {
                    queued[next] = 1;
                    queue[tail++] = next;
                }
            }
            else if (slab_kind_is_permafrost(kind))
                thaw_permafrost_slab(nx, ny);
            else if (slab_kind_is_friable_dirt(kind))
                blast_slab(nx, ny, plyr_idx);
        }
        blast_slab(x, y, plyr_idx);
        struct Coord3d pos = {0};
        pos.x.val = subtile_coord_center(slab_subtile_center(x));
        pos.y.val = subtile_coord_center(slab_subtile_center(y));
        pos.z.val = get_floor_height_at(&pos);
        create_effect(&pos, TngEff_Explosion5, plyr_idx);
        count++;
    }
    return count;
}

void wfto_terrain_explosion(const struct Coord3d *pos, MapCoordDelta max_dist, PlayerNumber plyr_idx)
{
    const MapSlabCoord cx = subtile_slab(pos->x.stl.num), cy = subtile_slab(pos->y.stl.num);
    const int reach = max(1, (int)((max_dist + COORD_PER_STL * STL_PER_SLB - 1) / (COORD_PER_STL * STL_PER_SLB)));
    for (int dy = -reach; dy <= reach; dy++)
    for (int dx = -reach; dx <= reach; dx++)
    {
        const MapSlabCoord x = cx + dx, y = cy + dy;
        if (!slab_valid(x, y))
            continue;
        const SlabKind kind = get_slabmap_block(x, y)->kind;
        if (slab_kind_is_brimstone(kind))
            detonate_brimstone_slab(x, y, plyr_idx);
        else if (slab_kind_is_permafrost(kind))
            thaw_permafrost_slab(x, y);
    }
}

void wfto_terrain_shot_hit(const struct Thing *shotng, MapSubtlCoord stl_x, MapSubtlCoord stl_y)
{
    const MapSlabCoord slb_x = subtile_slab(stl_x), slb_y = subtile_slab(stl_y);
    if (!slab_valid(slb_x, slb_y) || !slab_kind_is_permafrost(get_slabmap_block(slb_x, slb_y)->kind))
        return;
    const char *name = shot_code_name(shotng->model);
    if (name != NULL && (strstr(name, "FIRE") || strstr(name, "FLAME") || strstr(name, "METEOR") || strstr(name, "LAVA")))
        thaw_permafrost_slab(slb_x, slb_y);
}
