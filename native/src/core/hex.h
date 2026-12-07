#ifndef INH_HEX_H
#define INH_HEX_H

/* Pointy-top hexes in "odd-r" offset coordinates: odd rows are shifted right.
 * A tile is addressed by its index, row * width + col. */

typedef struct {
    int col, row;
} Coord;

static inline int hex_index(Coord c, int width) { return c.row * width + c.col; }
static inline Coord hex_coord(int index, int width) {
    Coord c = {index % width, index / width};
    return c;
}

/* Writes up to 6 neighbour indices into out; returns how many. */
int hex_neighbors(int index, int width, int height, int out[6]);
int hex_distance(Coord a, Coord b);
static inline int hex_distance_i(int a, int b, int width) {
    return hex_distance(hex_coord(a, width), hex_coord(b, width));
}

/* Centre of a hex in world units, for hexes of the given radius. */
void hex_center(Coord c, double radius, double *x, double *y);
/* The hex containing a world point (may lie outside the map). */
Coord hex_at(double x, double y, double radius);

#endif
