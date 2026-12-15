/* GPS-vaadete (KIIRENDUS, RING) liides demo/simulaatori jaoks. */
#pragma once
#include <stdbool.h>

/* RING: määra start/finiš joon (asukoht, sõidusuund kraadides).
 * start_now = ring algab kohe; muidu esimesel joone ületamisel. */
void lap_set_line(double lat, double lon, float course_deg, bool start_now);
/* RING: lisa varasemad ringiajad (s), uuem enne; ainult kui ajalugu on tühi */
void lap_seed_history(const float *laps, int n);
/* 0–100: lisa varasemad tulemused (s), uuem enne, ja 0–60 vaheaeg; ainult kui ajalugu on tühi */
void accel_seed_history(const float *times, int n, float split);
/* 400 m: läbitud distants (m) kasvab lõigul kiiruselt v0 → v1 (km/h) aja dt (s) jooksul (trapets).
 * Kui siht ületati, tagastab osa lõigust (0..1), kus see juhtus; muidu -1. */
float accel_dist_step(float *dist, float v0, float v1, float dt, float target);
