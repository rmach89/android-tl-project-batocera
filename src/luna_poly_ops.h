/*
 * Copyright © 2026 Yuichiro Nakada / Project Lunaria
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

/* luna_poly_ops: boolean operations on two polygon sets (android.graphics
 * Path.op).  Single header: define LUNA_POLY_OPS_IMPLEMENTATION in one file.
 *
 * Reconstructed: upstream's Makefile and dvm_path.c reference this header but
 * it was never committed.  The method is the plain, robust one:
 *   1. split every edge at every crossing with every other edge (shared
 *      crossing points are computed once, so the pieces meet exactly);
 *   2. keep a piece when the result is inside on exactly one side of it,
 *      testing a point just to its left and right against both inputs with
 *      their own fill rules;
 *   3. orient each kept piece with the inside on its left, drop duplicates
 *      from overlapping input edges, and chain the pieces into contours.
 * It is O(n²) in edges, which is fine for UI shapes.
 *
 * Operations follow Path.Op: 0 DIFFERENCE (A−B), 1 INTERSECT, 2 UNION,
 * 3 XOR, 4 REVERSE_DIFFERENCE (B−A).  Fill values are Lunaria's: bit 0 is
 * even-odd, bit 1 is inverse.  The result is reported as even-odd, inverse
 * when the result covers the plane at infinity. */

#ifndef LUNA_POLY_OPS_H
#define LUNA_POLY_OPS_H

#include <stdbool.h>
#include <stddef.h>

typedef struct luna_poly_edge {
  double x0, y0, x1, y1;
  unsigned operand;
} luna_poly_edge;

typedef struct luna_poly_ops {
  luna_poly_edge *edges;
  size_t count, cap;
  unsigned result_fill;
} luna_poly_ops;

/* action: 0 move-to, 1 line-to, 2 close. */
typedef bool (*luna_poly_emit_fn)(void *user, int action, float x, float y);

/* One closed contour of `count` points; point i is the two floats at
 * (const char *)xy + i * stride. */
bool luna_poly_add(luna_poly_ops *ops, unsigned operand, const float *xy,
                   size_t count, size_t stride);
bool luna_poly_compute(luna_poly_ops *ops, unsigned fill_a, unsigned fill_b,
                       int operation, luna_poly_emit_fn emit, void *user);
void luna_poly_free(luna_poly_ops *ops);

#endif

#ifdef LUNA_POLY_OPS_IMPLEMENTATION
#ifndef LUNA_POLY_OPS_IMPLEMENTED
#define LUNA_POLY_OPS_IMPLEMENTED

#include <math.h>
#include <stdlib.h>
#include <string.h>

static bool lpo_push_edge(luna_poly_ops *ops, luna_poly_edge e)
{
  if (e.x0 == e.x1 && e.y0 == e.y1) return true;
  if (ops->count == ops->cap) {
    size_t cap = ops->cap ? ops->cap * 2 : 64;
    luna_poly_edge *p = realloc(ops->edges, cap * sizeof *p);
    if (!p) return false;
    ops->edges = p;
    ops->cap = cap;
  }
  ops->edges[ops->count++] = e;
  return true;
}

bool luna_poly_add(luna_poly_ops *ops, unsigned operand, const float *xy,
                   size_t count, size_t stride)
{
  if (!ops || !xy || count < 2) return true;
  const char *base = (const char *)xy;
#define LPO_PT(i, c) ((double)((const float *)(base + (i) * stride))[c])
  for (size_t i = 0; i < count; ++i) {
    size_t j = i + 1 == count ? 0 : i + 1;
    luna_poly_edge e = { LPO_PT(i, 0), LPO_PT(i, 1), LPO_PT(j, 0), LPO_PT(j, 1), operand ? 1u : 0u };
    if (!isfinite(e.x0) || !isfinite(e.y0) || !isfinite(e.x1) || !isfinite(e.y1)) return false;
    if (!lpo_push_edge(ops, e)) return false;
  }
#undef LPO_PT
  return true;
}

void luna_poly_free(luna_poly_ops *ops)
{
  if (!ops) return;
  free(ops->edges);
  ops->edges = NULL;
  ops->count = ops->cap = 0;
}

/* A split point on an edge: parameter and the exact coordinates shared with
 * the other edge of the crossing. */
typedef struct { double t, x, y; } lpo_cut;
typedef struct { lpo_cut *v; size_t n, cap; } lpo_cuts;

static bool lpo_cut_add(lpo_cuts *c, double t, double x, double y)
{
  if (t <= 0 || t >= 1) return true;
  if (c->n == c->cap) {
    size_t cap = c->cap ? c->cap * 2 : 4;
    lpo_cut *p = realloc(c->v, cap * sizeof *p);
    if (!p) return false;
    c->v = p;
    c->cap = cap;
  }
  c->v[c->n++] = (lpo_cut) { t, x, y };
  return true;
}

static int lpo_cut_cmp(const void *a, const void *b)
{
  double d = ((const lpo_cut *)a)->t - ((const lpo_cut *)b)->t;
  return d < 0 ? -1 : d > 0;
}

/* Parameter of p projected on edge e, and whether p lies on it. */
static bool lpo_on_edge(const luna_poly_edge *e, double px, double py, double tol, double *t)
{
  double dx = e->x1 - e->x0, dy = e->y1 - e->y0, l2 = dx * dx + dy * dy;
  if (l2 <= 0) return false;
  double s = ((px - e->x0) * dx + (py - e->y0) * dy) / l2;
  double cx = e->x0 + s * dx - px, cy = e->y0 + s * dy - py;
  *t = s;
  return cx * cx + cy * cy <= tol * tol && s > 0 && s < 1;
}

static bool lpo_split_pair(const luna_poly_edge *a, const luna_poly_edge *b,
                           lpo_cuts *ca, lpo_cuts *cb, double tol)
{
  double rx = a->x1 - a->x0, ry = a->y1 - a->y0;
  double sx = b->x1 - b->x0, sy = b->y1 - b->y0;
  double den = rx * sy - ry * sx;
  double qx = b->x0 - a->x0, qy = b->y0 - a->y0;
  double la = sqrt(rx * rx + ry * ry), lb = sqrt(sx * sx + sy * sy);
  if (fabs(den) > 1e-12 * la * lb) {
    double t = (qx * sy - qy * sx) / den, u = (qx * ry - qy * rx) / den;
    double et = tol / la, eu = tol / lb;
    if (t < -et || t > 1 + et || u < -eu || u > 1 + eu) return true;
    /* Snap to an existing endpoint so the pieces share exact coordinates. */
    double x, y;
    if (t <= et) { x = a->x0; y = a->y0; }
    else if (t >= 1 - et) { x = a->x1; y = a->y1; }
    else if (u <= eu) { x = b->x0; y = b->y0; }
    else if (u >= 1 - eu) { x = b->x1; y = b->y1; }
    else { x = a->x0 + t * rx; y = a->y0 + t * ry; }
    double ta, tb;
    if (t > et && t < 1 - et) {
      if (!lpo_on_edge(a, x, y, tol * 4, &ta)) ta = t;
      if (!lpo_cut_add(ca, ta, x, y)) return false;
    }
    if (u > eu && u < 1 - eu) {
      if (!lpo_on_edge(b, x, y, tol * 4, &tb)) tb = u;
      if (!lpo_cut_add(cb, tb, x, y)) return false;
    }
    return true;
  }
  /* Parallel: when collinear, each edge is cut at the other's endpoints. */
  double t;
  if (lpo_on_edge(a, b->x0, b->y0, tol, &t) && !lpo_cut_add(ca, t, b->x0, b->y0)) return false;
  if (lpo_on_edge(a, b->x1, b->y1, tol, &t) && !lpo_cut_add(ca, t, b->x1, b->y1)) return false;
  if (lpo_on_edge(b, a->x0, a->y0, tol, &t) && !lpo_cut_add(cb, t, a->x0, a->y0)) return false;
  if (lpo_on_edge(b, a->x1, a->y1, tol, &t) && !lpo_cut_add(cb, t, a->x1, a->y1)) return false;
  return true;
}

/* Is (px, py) inside operand `which` under its fill rule? */
static bool lpo_inside(const luna_poly_ops *ops, unsigned which, unsigned fill,
                       double px, double py)
{
  int wind = 0;
  for (size_t i = 0; i < ops->count; ++i) {
    const luna_poly_edge *e = &ops->edges[i];
    if (e->operand != which) continue;
    if (e->y0 <= py) {
      if (e->y1 > py && (e->x1 - e->x0) * (py - e->y0) - (px - e->x0) * (e->y1 - e->y0) > 0) ++wind;
    } else if (e->y1 <= py &&
               (e->x1 - e->x0) * (py - e->y0) - (px - e->x0) * (e->y1 - e->y0) < 0) {
      --wind;
    }
  }
  bool in = (fill & 1) ? (wind & 1) != 0 : wind != 0;
  return (fill & 2) ? !in : in;
}

static bool lpo_apply(int op, bool a, bool b)
{
  switch (op) {
  case 0: return a && !b;
  case 1: return a && b;
  case 2: return a || b;
  case 3: return a != b;
  default: return b && !a;
  }
}

typedef struct { double x0, y0, x1, y1; bool used; } lpo_piece;

static int lpo_piece_cmp(const void *pa, const void *pb)
{
  const lpo_piece *a = pa, *b = pb;
  if (a->x0 != b->x0) return a->x0 < b->x0 ? -1 : 1;
  if (a->y0 != b->y0) return a->y0 < b->y0 ? -1 : 1;
  if (a->x1 != b->x1) return a->x1 < b->x1 ? -1 : 1;
  if (a->y1 != b->y1) return a->y1 < b->y1 ? -1 : 1;
  return 0;
}

/* First unused piece starting at (x, y), by binary search on the sorted set. */
static lpo_piece *lpo_find_from(lpo_piece *p, size_t n, double x, double y)
{
  size_t lo = 0, hi = n;
  while (lo < hi) {
    size_t mid = lo + (hi - lo) / 2;
    if (p[mid].x0 < x || (p[mid].x0 == x && p[mid].y0 < y)) lo = mid + 1;
    else hi = mid;
  }
  for (; lo < n && p[lo].x0 == x && p[lo].y0 == y; ++lo)
    if (!p[lo].used) return &p[lo];
  return NULL;
}

bool luna_poly_compute(luna_poly_ops *ops, unsigned fill_a, unsigned fill_b,
                       int operation, luna_poly_emit_fn emit, void *user)
{
  if (!ops || !emit || operation < 0 || operation > 4) return false;
  const bool at_infinity = lpo_apply(operation, (fill_a & 2) != 0, (fill_b & 2) != 0);
  ops->result_fill = 1u | (at_infinity ? 2u : 0u);
  const size_t n = ops->count;
  if (!n) return true;

  double scale = 1;
  for (size_t i = 0; i < n; ++i) {
    const luna_poly_edge *e = &ops->edges[i];
    scale = fmax(scale, fmax(fmax(fabs(e->x0), fabs(e->y0)), fmax(fabs(e->x1), fabs(e->y1))));
  }
  const double tol = scale * 1e-9;

  bool good = false;
  lpo_piece *pieces = NULL;
  size_t np = 0, pcap = 0;
  lpo_cuts *cuts = calloc(n, sizeof *cuts);
  if (!cuts) return false;

  for (size_t i = 0; i < n; ++i)
    for (size_t j = i + 1; j < n; ++j)
      if (!lpo_split_pair(&ops->edges[i], &ops->edges[j], &cuts[i], &cuts[j], tol)) goto done;

  for (size_t i = 0; i < n; ++i) {
    const luna_poly_edge *e = &ops->edges[i];
    lpo_cuts *c = &cuts[i];
    if (c->n > 1) qsort(c->v, c->n, sizeof *c->v, lpo_cut_cmp);
    double px = e->x0, py = e->y0;
    for (size_t k = 0; k <= c->n; ++k) {
      double qx = k < c->n ? c->v[k].x : e->x1, qy = k < c->n ? c->v[k].y : e->y1;
      double dx = qx - px, dy = qy - py, len = sqrt(dx * dx + dy * dy);
      if (len > tol) {
        double mx = (px + qx) / 2, my = (py + qy) / 2;
        double off = fmax(len * 1e-4, tol * 16);
        double nx = -dy / len * off, ny = dx / len * off;
        bool left = lpo_apply(operation, lpo_inside(ops, 0, fill_a, mx + nx, my + ny),
                              lpo_inside(ops, 1, fill_b, mx + nx, my + ny));
        bool right = lpo_apply(operation, lpo_inside(ops, 0, fill_a, mx - nx, my - ny),
                               lpo_inside(ops, 1, fill_b, mx - nx, my - ny));
        if (left != right) {
          if (np == pcap) {
            size_t cap = pcap ? pcap * 2 : 64;
            lpo_piece *p = realloc(pieces, cap * sizeof *p);
            if (!p) goto done;
            pieces = p;
            pcap = cap;
          }
          /* Inside on the left; flipped for an inverse result so the
           * contours wind around what is actually filled. */
          bool forward = left != at_infinity;
          pieces[np++] = forward ? (lpo_piece) { px, py, qx, qy, false }
                                 : (lpo_piece) { qx, qy, px, py, false };
        }
        px = qx;
        py = qy;
      }
    }
  }

  if (np > 1) qsort(pieces, np, sizeof *pieces, lpo_piece_cmp);
  /* Overlapping input edges leave the same piece twice. */
  size_t w = 0;
  for (size_t i = 0; i < np; ++i)
    if (!w || lpo_piece_cmp(&pieces[w - 1], &pieces[i])) pieces[w++] = pieces[i];
  np = w;

  for (size_t i = 0; i < np; ++i) {
    if (pieces[i].used) continue;
    lpo_piece *p = &pieces[i];
    const double sx = p->x0, sy = p->y0;
    if (!emit(user, 0, (float)sx, (float)sy)) goto done;
    for (size_t guard = 0; p && guard <= np; ++guard) {
      p->used = true;
      if (!emit(user, 1, (float)p->x1, (float)p->y1)) goto done;
      if (p->x1 == sx && p->y1 == sy) break;
      p = lpo_find_from(pieces, np, p->x1, p->y1);
    }
    if (!emit(user, 2, (float)sx, (float)sy)) goto done;
  }
  good = true;

done:
  for (size_t i = 0; i < n; ++i) free(cuts[i].v);
  free(cuts);
  free(pieces);
  return good;
}

#endif
#endif
