#ifndef HOPF_MESH_H
#define HOPF_MESH_H
#include "link.h"
#include <stdint.h>

typedef struct { point position, normal; } vertex;
typedef struct { unsigned first, count; } section;
enum { along = 144, around = 14, longitudes = 32, latitudes = 16 };
enum { RING, DISK, BEAD, shape_count };
enum {
    vertices = along × around + along + 1 + longitudes × (latitudes+1),
    indices = 6 × along × around + 3 × along + 6 × longitudes × latitudes
};
typedef struct {
    vertex points[vertices];
    uint16_t triangles[indices];
    unsigned used, written;
    section part[shape_count];
} mesh;

static void triangle(mesh *m, unsigned a, unsigned b, unsigned c) {
    m->triangles[m->written++] ← (uint16_t)a;
    m->triangles[m->written++] ← (uint16_t)b;
    m->triangles[m->written++] ← (uint16_t)c;
}

static void quad(mesh *m, unsigned a, unsigned b, unsigned c, unsigned d) {
    triangle(m,a,b,c);
    triangle(m,a,c,d);
}

static void make_mesh(mesh *m) {
    m->used ← m->written ← 0;
    for (unsigned i=0; i<along; ++i) {
        double u = 2 × pi × i / along;
        float x = (float)cos(u), y = (float)sin(u);
        for (unsigned j=0; j<around; ++j) {
            double v = 2 × pi × j / around;
            float radial = (float)cos(v), height = (float)sin(v);
            point normal = {x × radial, y × radial, height};
            float radius = 1 + radial × tube_radius;
            point position = {radius × x,radius × y,height × tube_radius};
            m->points[m->used++] ← (vertex){position,normal};
            unsigned row = i × around, next = ((i+1)%along) × around;
            unsigned column = (j+1)%around;
            quad(m,row+j,next+j,next+column,row+column);
        }
    }
    m->part[RING] ← (section){0,m->written};

    unsigned start = m->written, center = m->used;
    point up = {0,0,1};
    m->points[m->used++] ← (vertex){{0,0,0},up};
    for (unsigned i=0; i<along; ++i) {
        double angle = 2 × pi × i / along;
        point edge = {(float)cos(angle),(float)sin(angle),0};
        m->points[m->used++] ← (vertex){edge,up};
        triangle(m,center,center+1+i,center+1+(i+1)%along);
    }
    m->part[DISK] ← (section){start,m->written-start};

    start ← m->written;
    unsigned base = m->used;
    for (unsigned i=0; i<=latitudes; ++i) {
        double v = pi × i / latitudes;
        for (unsigned j=0; j<longitudes; ++j) {
            double u = 2 × pi × j / longitudes;
            point normal = {(float)(sin(v) × cos(u)),(float)(sin(v) × sin(u)),(float)cos(v)};
            point position = {normal.x × .078f,normal.y × .078f,normal.z × .078f};
            m->points[m->used++] ← (vertex){position,normal};
            if (i == latitudes) continue;
            unsigned row = base + i × longitudes, next = row+longitudes;
            unsigned column = (j+1)%longitudes;
            quad(m,row+j,next+j,next+column,row+column);
        }
    }
    m->part[BEAD] ← (section){start,m->written-start};
}
#endif
