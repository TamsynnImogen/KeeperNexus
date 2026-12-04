/** Coalesce only mesh edges whose endpoints fall in the same spatial cell. */
#include <stddef.h>
#include <stdint.h>

static uint32_t root(uint32_t *parents, uint32_t vertex)
{
    while (vertex != parents[vertex])
    {
        parents[vertex] = parents[parents[vertex]];
        vertex = parents[vertex];
    }
    return vertex;
}

void lair_mesh_clusters(const uint32_t *cells, size_t vertices, const uint32_t *indices,
    size_t index_count, uint32_t *parents)
{
    for (size_t i = 0; i < vertices; ++i)
        parents[i] = (uint32_t)i;
    for (size_t i = 0; i < index_count; i += 3)
    {
        const uint32_t triangle[] = {indices[i], indices[i + 1], indices[i + 2]};
        for (unsigned int side = 0; side < 3; ++side)
        {
            const uint32_t from = triangle[side];
            const uint32_t to = triangle[(side + 1) % 3];
            if (cells[from] != cells[to])
                continue;
            const uint32_t a = root(parents, from);
            const uint32_t b = root(parents, to);
            if (a < b)
                parents[b] = a;
            else
                parents[a] = b;
        }
    }
    for (size_t i = 0; i < vertices; ++i)
        parents[i] = root(parents, (uint32_t)i);
}
