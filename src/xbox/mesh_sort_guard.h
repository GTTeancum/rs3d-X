#pragma once
/* HalMesh and HALPOLY_SKIP come from hal/hal.h. Capacity is independently
 * checked against the declared owner array in hal_frame.c (native title). */
#define XBOX_MESH_SORT_NODES 3000u
enum { XBOX_MESH_SORT_OK, XBOX_MESH_SORT_FULL, XBOX_MESH_SORT_RECORD };
typedef struct XboxMeshSortGuard { unsigned mesh, row, occupied; } XboxMeshSortGuard;
static inline unsigned xbox_MeshSortCheck(const HalMesh *first, XboxMeshSortGuard *why)
{
    unsigned remaining=XBOX_MESH_SORT_NODES;
    const HalMesh *m;
    /* Cheap common case: sum the mesh headers without overflow. No extra
     * polygon/vertex/texture reads when the whole chain is within capacity. */
    for(m=first;m;m=m->next){
        if(m->numPolys>remaining)break;
        remaining-=m->numPolys;
    }
    if(!m)return XBOX_MESH_SORT_OK;
    /* A large raw chain can still fit: original skip records consume no node.
     * Report the first record that cannot be represented, before any stamps,
     * callbacks, bucket-head writes, cached-DL writes or allocation. */
    unsigned used=0, part=0;
    for(m=first;m;m=m->next,++part){
        const u32 *p=m->polys;
        for(unsigned i=0;i<m->numPolys;++i){
            if(!p){*why=(XboxMeshSortGuard){part,i,used};return XBOX_MESH_SORT_RECORD;}
            const unsigned stride=(p[1]>>24)&63u;
            if(stride<2 || (!(p[0]&HALPOLY_SKIP) && stride<3)){
                *why=(XboxMeshSortGuard){part,i,used};return XBOX_MESH_SORT_RECORD;
            }
            if(!(p[0]&HALPOLY_SKIP)){
                if(used==XBOX_MESH_SORT_NODES){*why=(XboxMeshSortGuard){part,i,used};return XBOX_MESH_SORT_FULL;}
                ++used;
            }
            p+=stride;
        }
    }
    return XBOX_MESH_SORT_OK;
}
