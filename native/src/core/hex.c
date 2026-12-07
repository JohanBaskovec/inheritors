#include "hex.h"

#include <math.h>
#include <stdlib.h>

static const int ODD_R[2][6][2] = {
    {{1, 0}, {0, -1}, {-1, -1}, {-1, 0}, {-1, 1}, {0, 1}},
    {{1, 0}, {1, -1}, {0, -1}, {-1, 0}, {0, 1}, {1, 1}},
};

int hex_neighbors(int index, int width, int height, int out[6]) {
    Coord c = hex_coord(index, width);
    int n = 0;
    for (int k = 0; k < 6; k++) {
        int col = c.col + ODD_R[c.row & 1][k][0];
        int row = c.row + ODD_R[c.row & 1][k][1];
        if (col >= 0 && row >= 0 && col < width && row < height) out[n++] = row * width + col;
    }
    return n;
}

static void to_cube(Coord c, int *x, int *y, int *z) {
    *x = c.col - (c.row - (c.row & 1)) / 2;
    *z = c.row;
    *y = -*x - *z;
}

int hex_distance(Coord a, Coord b) {
    int ax, ay, az, bx, by, bz;
    to_cube(a, &ax, &ay, &az);
    to_cube(b, &bx, &by, &bz);
    int dx = abs(ax - bx), dy = abs(ay - by), dz = abs(az - bz);
    int m = dx > dy ? dx : dy;
    return m > dz ? m : dz;
}

void hex_center(Coord c, double radius, double *x, double *y) {
    *x = radius * sqrt(3.0) * (c.col + 0.5 * (c.row & 1));
    *y = radius * 1.5 * c.row;
}

Coord hex_at(double x, double y, double radius) {
    double q = ((sqrt(3.0) / 3.0) * x - (1.0 / 3.0) * y) / radius;
    double r = ((2.0 / 3.0) * y) / radius;
    double s = -q - r;
    int cx = (int)lround(q), cz = (int)lround(r), cy = (int)lround(s);
    double dx = fabs(cx - q), dy = fabs(cy - s), dz = fabs(cz - r);
    if (dx > dy && dx > dz) cx = -cy - cz;
    else if (dy <= dz) cz = -cx - cy;
    Coord out = {cx + (cz - (cz & 1)) / 2, cz};
    return out;
}
