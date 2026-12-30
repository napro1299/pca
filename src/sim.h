#ifndef SIM_H
#define SIM_H

#include <stdint.h>

#define idx(arr, gridw, x, y) arr[(y) * (gridw) + (x)]
#define rgba(r, g, b, a) \
    (uint32_t)(((r) << 24) | ((g) << 16) | ((b) << 8) | (a))
#define rgb(r, g, b) rgba(r, g, b, 0xff)

typedef struct {
    uint32_t *pixels;
    uint32_t grid_w, grid_h;
    uint64_t tick_interval_ms;
    uint64_t curr_tick;
} SimulationState;

typedef struct {
    const char *name;
    SimulationState *(*create)(uint32_t w, uint32_t h);
    void (*update)(SimulationState *sim, uint64_t time);
    void (*render)(SimulationState *sim);
    void (*destroy)(SimulationState *sim);
} SimDef;

#endif